// DS3231 real-time clock on I2C (SDA = GPIO4, SCL = GPIO5 shared with the shutter).
//
// The system clock holds local wall-clock time as epoch seconds with TZ left at
// UTC (same convention as the portal's /api/time), and the DS3231 stores that
// same wall-clock time. So no timezone math anywhere: gmtime_r() gives the date
// the user set.
//
// The SCL pin is the shutter button. The bus is only opened for a few ms (at boot
// and when the clock is set) and released right after, so the pin goes back to
// INPUT_PULLUP for the shutter. While it is open rtcBusActive is set and taskInput
// ignores the shutter, which would otherwise read the I2C clock as presses.
#include "shared.h"
#include <Wire.h>
#include <sys/time.h>

std::atomic<bool> rtcBusActive{false};

static constexpr uint8_t DS3231_ADDR = 0x68;
static constexpr uint8_t REG_TIME    = 0x00;   // 7 BCD registers: s m h dow date month year
static constexpr uint8_t REG_CONTROL = 0x0E;
static constexpr uint8_t REG_STATUS  = 0x0F;
static constexpr uint8_t STATUS_OSF  = 0x80;   // oscillator stopped: the time is not valid
static constexpr uint32_t I2C_HZ     = 100000;

// 2024-01-01T00:00:00Z: anything earlier means the clock was never set (same
// threshold as the EXIF writer).
static constexpr time_t CLOCK_MIN_VALID = 1704067200;

static bool rtcFound = false;
// The portal (async_tcp task) and the Settings editor (taskInput) can both set the clock.
static SemaphoreHandle_t rtcMutex = nullptr;

static uint8_t bcd2bin(uint8_t v) { return (v >> 4) * 10 + (v & 0x0F); }
static uint8_t bin2bcd(uint8_t v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }

// Days since 1970-01-01 for a civil date (Howard Hinnant's algorithm). Avoids
// mktime(), which depends on the TZ setting.
static int64_t daysFromCivil(int y, unsigned m, unsigned d) {
  y -= m <= 2;
  const int64_t era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned)(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + (int64_t)doe - 719468;
}

static time_t tmToEpoch(const struct tm &t) {
  return (time_t)(daysFromCivil(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday) * 86400LL +
                  t.tm_hour * 3600 + t.tm_min * 60 + t.tm_sec);
}

// Opens the bus. The pins are taken from the shutter until busEnd().
static bool busBegin() {
  rtcBusActive = true;
  // taskInput checks the flag and then reads the pin right away: a short wait
  // lets a read that already passed the check finish before SCL starts toggling.
  delay(2);
  if (!Wire.begin(RTC_SDA_PIN, RTC_SCL_PIN, I2C_HZ)) {
    rtcBusActive = false;
    return false;
  }
  Wire.setTimeOut(20);
  return true;
}

// Releases the bus and gives the SCL pin back to the shutter button.
static void busEnd() {
  Wire.end();
  pinMode(RTC_SCL_PIN, INPUT_PULLUP);
  pinMode(RTC_SDA_PIN, INPUT);       // the module has its own pull-up on SDA
  delayMicroseconds(50);             // let the pull-ups settle before the shutter is read again
  rtcBusActive = false;
}

static bool readRegs(uint8_t reg, uint8_t *buf, size_t n) {
  Wire.beginTransmission(DS3231_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(DS3231_ADDR, (uint8_t)n) != n) return false;
  for (size_t i = 0; i < n; i++) buf[i] = Wire.read();
  return true;
}

static bool writeRegs(uint8_t reg, const uint8_t *buf, size_t n) {
  Wire.beginTransmission(DS3231_ADDR);
  Wire.write(reg);
  Wire.write(buf, n);
  return Wire.endTransmission() == 0;
}

// Reads the time. False if the chip does not answer or its time is not valid
// (oscillator stopped: coin cell missing or flat, or never set).
static bool rtcReadTime(time_t &out, bool &answered) {
  answered = false;
  if (!busBegin()) return false;
  uint8_t status = 0, r[7];
  bool ok = readRegs(REG_STATUS, &status, 1) && readRegs(REG_TIME, r, 7);
  busEnd();
  if (!ok) return false;
  answered = true;
  if (status & STATUS_OSF) {
    Serial.println("[RTC] Oscillator stop flag set: time not valid (coin cell?).");
    return false;
  }
  struct tm t = {};
  t.tm_sec  = bcd2bin(r[0] & 0x7F);
  t.tm_min  = bcd2bin(r[1] & 0x7F);
  // Hours: 24 h mode is what we write; handle 12 h mode in case something else set it
  if (r[2] & 0x40) {
    int h = bcd2bin(r[2] & 0x1F) % 12;
    t.tm_hour = (r[2] & 0x20) ? h + 12 : h;
  } else {
    t.tm_hour = bcd2bin(r[2] & 0x3F);
  }
  t.tm_mday = bcd2bin(r[4] & 0x3F);
  t.tm_mon  = bcd2bin(r[5] & 0x1F) - 1;
  t.tm_year = 100 + bcd2bin(r[6]);           // 2000..2099 (century bit ignored)
  if (t.tm_mon < 0 || t.tm_mon > 11 || t.tm_mday < 1 || t.tm_mday > 31 ||
      t.tm_hour > 23 || t.tm_min > 59 || t.tm_sec > 59) {
    Serial.println("[RTC] Time registers out of range.");
    return false;
  }
  out = tmToEpoch(t);
  return out >= CLOCK_MIN_VALID;
}

static bool rtcWriteTime(time_t now) {
  struct tm t;
  gmtime_r(&now, &t);
  if (t.tm_year < 100 || t.tm_year > 199) return false;   // DS3231 holds 2000..2099
  const uint8_t r[7] = {
    bin2bcd(t.tm_sec), bin2bcd(t.tm_min), bin2bcd(t.tm_hour),   // bit 6 = 0: 24 h mode
    (uint8_t)(t.tm_wday + 1), bin2bcd(t.tm_mday), bin2bcd(t.tm_mon + 1),
    bin2bcd(t.tm_year - 100),
  };
  // Control: oscillator on battery (EOSC = 0), square wave off (INTCN = 1).
  // Status: clear OSF (the time is valid again) and turn the 32 kHz output off.
  const uint8_t control = 0x1C, status = 0x00;
  if (!busBegin()) return false;
  bool ok = writeRegs(REG_TIME, r, 7) &&
            writeRegs(REG_CONTROL, &control, 1) &&
            writeRegs(REG_STATUS, &status, 1);
  busEnd();
  return ok;
}

static void logTime(const char *prefix, time_t t) {
  struct tm v;
  gmtime_r(&t, &v);
  Serial.printf("%s %04d-%02d-%02d %02d:%02d:%02d\n", prefix,
                v.tm_year + 1900, v.tm_mon + 1, v.tm_mday, v.tm_hour, v.tm_min, v.tm_sec);
}

void rtcInitAtBoot() {
  rtcMutex = xSemaphoreCreateMutex();
  // A few tries: a shutter held at power-on keeps SCL low and the read fails
  for (int attempt = 0; attempt < 3; attempt++) {
    time_t t = 0;
    bool answered = false;
    const bool valid = rtcReadTime(t, answered);
    if (answered) {
      rtcFound = true;
      if (valid) {
        struct timeval tv = { t, 0 };
        settimeofday(&tv, nullptr);
        logTime("[RTC] DS3231 found, clock set to", t);
      } else {
        Serial.println("[RTC] DS3231 found, but its time is not set. Set it in Settings > Date & Time or from the portal.");
      }
      return;
    }
    delay(50);
  }
  Serial.println("[RTC] No DS3231 found: the clock is lost at power-off.");
}

bool rtcPresent() { return rtcFound; }

time_t clockMakeTime(int year, int month, int day, int hour, int minute, int second) {
  return (time_t)(daysFromCivil(year, month, day) * 86400LL + hour * 3600 + minute * 60 + second);
}

bool clockIsValid() { return time(nullptr) >= CLOCK_MIN_VALID; }

bool clockSet(time_t t) {
  struct timeval tv = { t, 0 };
  settimeofday(&tv, nullptr);
  if (!rtcFound || !rtcMutex) return true;
  bool ok = false;
  if (xSemaphoreTake(rtcMutex, pdMS_TO_TICKS(200))) {
    ok = rtcWriteTime(t);
    xSemaphoreGive(rtcMutex);
  }
  if (ok) logTime("[RTC] DS3231 set to", t);
  else    Serial.println("[RTC] Could not write the DS3231.");
  return ok;
}
