#include "shared.h"

// ================= GALLERY FUNCTIONS =================

// The file list is built and freed by taskInput (scan, back navigation, delete,
// shutter exit) and read by taskDisplay (grid, views, player, slideshow), which
// run on different cores. galleryListMutex guards the array and the count; it is
// only held for short memory operations (never while taking another mutex), so
// readers copy the path they need with galleryCopyPath() and work on the copy.
static SemaphoreHandle_t galleryListMutex = nullptr;

static void galleryLock()   { if (galleryListMutex) xSemaphoreTake(galleryListMutex, portMAX_DELAY); }
static void galleryUnlock() { if (galleryListMutex) xSemaphoreGive(galleryListMutex); }

// Frees the list. Caller holds galleryListMutex.
static void freeGalleryFilesLocked() {
  if (galleryFiles) {
    for (int i = 0; i < galleryFileCount; i++) {
      if (galleryFiles[i]) free(galleryFiles[i]);
    }
    free(galleryFiles);
    galleryFiles = nullptr;
  }
  galleryFileCount = 0;
  galleryIndex = 0;
}

bool galleryCopyPath(int idx, char *out, size_t n) {
  bool ok = false;
  galleryLock();
  if (galleryFiles && idx >= 0 && idx < galleryFileCount && galleryFiles[idx]) {
    strncpy(out, galleryFiles[idx], n - 1);
    out[n - 1] = '\0';
    ok = true;
  }
  galleryUnlock();
  return ok;
}

void galleryRemoveEntry(int idx) {
  galleryLock();
  if (galleryFiles && idx >= 0 && idx < galleryFileCount) {
    free(galleryFiles[idx]);
    for (int i = idx; i < galleryFileCount - 1; i++) galleryFiles[i] = galleryFiles[i + 1];
    galleryFileCount--;
    if (galleryIndex >= galleryFileCount && galleryIndex > 0) galleryIndex--;
  }
  galleryUnlock();
}

// Scan SD root for .jpg or .avi files into PSRAM-backed array.
// The new list is built aside (the scan holds spiMutex) and swapped in at the end.
void scanGalleryFiles(bool videosOnly) {
  freeGalleryFiles();
  if (!globalSDState.isMounted) return;

  const char *ext = videosOnly ? ".avi" : ".jpg";

  // Allocate pointer array in PSRAM (2000 * 4 = 8KB — negligible)
  char **list = (char**)ps_malloc(GALLERY_MAX_FILES * sizeof(char*));
  if (!list) {
    Serial.println("[GAL] PSRAM alloc failed for file index");
    return;
  }

  int count = 0;
  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    File root = SD.open("/");
    if (root) {
      File f = root.openNextFile();
      while (f && count < GALLERY_MAX_FILES) {
        if (!f.isDirectory()) {
          String name = f.name();
          // Longer names would be truncated and then not found on open/delete
          size_t stored = name.length() + (name.startsWith("/") ? 0 : 1);
          if (name.endsWith(ext) && stored < GALLERY_NAME_LEN) {
            list[count] = (char*)ps_malloc(GALLERY_NAME_LEN);
            if (list[count]) {
              // f.name() may or may not include leading '/' depending on
              // ESP32 Arduino core version. Normalize to always have '/'.
              if (name.startsWith("/")) {
                strncpy(list[count], name.c_str(), GALLERY_NAME_LEN - 1);
              } else {
                snprintf(list[count], GALLERY_NAME_LEN, "/%s", name.c_str());
              }
              list[count][GALLERY_NAME_LEN - 1] = '\0';
              count++;
            }
          }
        }
        f = root.openNextFile();
      }
      root.close();
    }
    xSemaphoreGive(spiMutex);
  }

  // Sort descending by embedded number (newest/highest first).
  // Filenames follow patterns like /hd_pic_42.jpg, /vid_7.avi; the trailing
  // number is compared numerically so pic_10 > pic_9. qsort (O(n log n)): the
  // old insertion sort hit its worst case, because FAT lists files oldest first.
  if (count > 1) {
    qsort(list, count, sizeof(char*), [](const void *a, const void *b) {
      auto num = [](const char *s) {
        const char *p = s + strlen(s) - 1;
        while (p > s && *p != '_') p--;
        return (p > s) ? atoi(p + 1) : 0;
      };
      int na = num(*(const char* const*)a), nb = num(*(const char* const*)b);
      return (na < nb) - (na > nb);   // descending
    });
  }

  galleryLock();
  freeGalleryFilesLocked();
  galleryFiles = list;
  galleryFileCount = count;
  galleryIndex = 0;
  galleryUnlock();
  Serial.printf("[GAL] Found %d %s files\n", count, videosOnly ? "video" : "photo");
}

// Release gallery file index memory.
void freeGalleryFiles() {
  galleryLock();
  freeGalleryFilesLocked();
  galleryUnlock();
}

// Grid page index (0-indexed). Reset on gallery entry.
int gridPage = 0;

// ================= GALLERY THUMBNAILS =================
// Decoding a 1280x720 photo even at 1/8 takes ~270-350 ms (tjpgd still parses
// the whole stream), so each grid thumbnail (THUMB_W x THUMB_H RGB565, ~12.7 KB)
// is decoded once and saved to /.thumbs/<name>.t; after that it is read back in
// ~25 ms (a page of 12 in ~0.45 s). Photos get theirs right when they are taken
// (thumbSaveFromJpeg, while the "PIC SAVED" banner is up) and videos when the
// recording stops (from a copy of frame 12); otherwise on first view.
// The header stores the source file size: a mismatch (file replaced, or a name
// reused after deleting from a PC) means the thumbnail is stale and it is
// rebuilt. Deleting a file on the device or via the portal removes its
// thumbnail (thumbRemoveFile).
// One PSRAM buffer, allocated at boot (AGENTS rule 5), is shared by the gallery
// (taskDisplay) and photo capture (taskCapture); thumbBufMutex guards it and is
// always taken before spiMutex.
#define THUMB_DIR "/.thumbs"
struct ThumbFileHdr { char magic[4]; uint32_t srcSize; uint16_t w, h; };
static const size_t THUMB_BYTES = (size_t)THUMB_W * THUMB_H * sizeof(uint16_t);
static uint16_t *thumbBuf = nullptr;
static SemaphoreHandle_t thumbBufMutex = nullptr;
static LGFX_Sprite thumbSprite;                    // decodes into / pushes thumbBuf

void thumbInit() {
  thumbBuf = (uint16_t*)ps_malloc(THUMB_BYTES);
  thumbBufMutex = xSemaphoreCreateMutex();
  galleryListMutex = xSemaphoreCreateMutex();
  if (!thumbBuf) Serial.println("[ERR] Thumbnail buffer alloc failed.");
}

static void thumbFilePath(const char *path, char *out, size_t n) {
  snprintf(out, n, THUMB_DIR "%s.t", path);   // path starts with '/'
}

void thumbRemoveFile(const char *path) {
  char tp[48];
  thumbFilePath(path, tp, sizeof(tp));
  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    if (SD.exists(tp)) SD.remove(tp);
    xSemaphoreGive(spiMutex);
  }
}

// Decode a photo (1280x720) or video frame (480x320) JPEG into thumbBuf.
// No SPI involved. Caller holds thumbBufMutex.
static bool thumbDecode(const uint8_t *jpg, size_t len, bool isVideo) {
  thumbSprite.setBuffer(thumbBuf, THUMB_W, THUMB_H, 16);
  thumbSprite.fillScreen(thumbSprite.color565(30, 30, 30));
  if (!isVideo) {
    // 1280x720 photo scaled to the cell (106x60)
    return jpegDecodeScaled(jpg, len, thumbBuf, THUMB_W, THUMB_H);
  }
  // 480x320 frame scaled to the cell height (90x60), centred, with a play icon
  const int w = THUMB_H * 480 / 320;
  bool ok = jpegDecodeScaled(jpg, len, thumbBuf + (THUMB_W - w) / 2, w, THUMB_H, THUMB_W);
  int cx = THUMB_W / 2, cy = THUMB_H / 2;
  thumbSprite.fillCircle(cx, cy, 12, TFT_BLACK);
  thumbSprite.fillTriangle(cx - 5, cy - 7, cx - 5, cy + 7, cx + 8, cy, TFT_CYAN);
  return ok;
}

// Save thumbBuf as the thumbnail of `path`. Caller holds thumbBufMutex, not spiMutex.
static void thumbWriteFile(const char *path, uint32_t srcSize) {
  char tp[48];
  thumbFilePath(path, tp, sizeof(tp));
  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    // Create the folder only when the open fails: a cached "folder exists" flag
    // went stale after swapping the card without a reboot.
    File tf = SD.open(tp, FILE_WRITE);
    if (!tf && SD.mkdir(THUMB_DIR)) tf = SD.open(tp, FILE_WRITE);
    if (tf) {
      ThumbFileHdr th = { {'T', 'H', 'B', '1'}, srcSize, THUMB_W, THUMB_H };
      tf.write((const uint8_t*)&th, sizeof(th));
      tf.write((const uint8_t*)thumbBuf, THUMB_BYTES);
      tf.close();
    }
    xSemaphoreGive(spiMutex);
  }
}

// Read the saved thumbnail of `path` into `out` (THUMB_W x THUMB_H RGB565, sprite
// byte order) if it exists and still matches the file. Takes spiMutex.
bool thumbReadFile(const char *path, uint16_t *out) {
  char tp[48];
  thumbFilePath(path, tp, sizeof(tp));
  bool ok = false;
  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    File f = SD.open(path, FILE_READ);
    if (f) {
      uint32_t srcSize = f.size();
      f.close();
      File tf = SD.open(tp, FILE_READ);
      if (tf) {
        ThumbFileHdr th;
        ok = tf.read((uint8_t*)&th, sizeof(th)) == sizeof(th) && memcmp(th.magic, "THB1", 4) == 0 &&
             th.srcSize == srcSize && th.w == THUMB_W && th.h == THUMB_H &&
             tf.read((uint8_t*)out, THUMB_BYTES) == THUMB_BYTES;
        tf.close();
      }
    }
    xSemaphoreGive(spiMutex);
  }
  return ok;
}

// Called right after a photo is saved (taskCapture): build its thumbnail now so
// the gallery never has to decode it. srcSize = size of the saved file.
void thumbSaveFromJpeg(const char *path, const uint8_t *jpg, size_t len, uint32_t srcSize, bool isVideo) {
  if (!thumbBuf || !jpg || len == 0) return;
  xSemaphoreTake(thumbBufMutex, portMAX_DELAY);
  uint32_t t = millis();
  if (thumbDecode(jpg, len, isVideo)) thumbWriteFile(path, srcSize);
  if (DEBUG_PERF) Serial.printf("[PERF] thumbnail for %s built in %lu ms\n", path, (unsigned long)(millis() - t));
  xSemaphoreGive(thumbBufMutex);
}

// Helper: render one thumbnail cell (grid index 0..GRID_ITEMS_PER_PAGE-1).
// Reads the saved thumbnail if it matches the file; otherwise reads the JPEG
// (photo, or frame 12 of an AVI), decodes and saves it. Placeholder on failure.
// Caller must NOT hold spiMutex — this function acquires it internally.
static void renderThumbCell(int col, int row, int fileIdx, bool isVideo) {
  UiRect c = gridCellRect(row * GRID_COLS + col);
  char path[GALLERY_NAME_LEN];
  if (!thumbBuf || !galleryCopyPath(fileIdx, path, sizeof(path))) return;

  xSemaphoreTake(thumbBufMutex, portMAX_DELAY);
  uint8_t *buf = dispBuf[0];
  size_t jpgLen = 0;
  uint32_t srcSize = 0;
  bool have = false, fromFile = false;
  char tp[48];
  thumbFilePath(path, tp, sizeof(tp));
  uint32_t tOpen = 0, tRead = 0, tDec = 0, t = micros();   // DEBUG_PERF timings
  if (buf && xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    File f = SD.open(path, FILE_READ);
    tOpen = micros() - t; t = micros();
    if (f) {
      srcSize = f.size();
      // 1) Saved thumbnail that still matches the file?
      File tf = SD.open(tp, FILE_READ);
      if (tf) {
        ThumbFileHdr th;
        fromFile = tf.read((uint8_t*)&th, sizeof(th)) == sizeof(th) && memcmp(th.magic, "THB1", 4) == 0 &&
                   th.srcSize == srcSize && th.w == THUMB_W && th.h == THUMB_H &&
                   tf.read((uint8_t*)thumbBuf, THUMB_BYTES) == THUMB_BYTES;
        tf.close();
      }
      // 2) Otherwise read the JPEG (photo, or frame 12 of the video)
      if (!fromFile) {
        if (isVideo) {
          jpgLen = extractAVIFrame(f, buf, DISP_BUF_SIZE, 12);
        } else if (srcSize <= DISP_BUF_SIZE) {
          jpgLen = f.read(buf, srcSize);
        }
      }
      f.close();
    }
    tRead = micros() - t;
    xSemaphoreGive(spiMutex);
  }
  t = micros();
  have = fromFile;
  if (!have && jpgLen > 0 && thumbDecode(buf, jpgLen, isVideo)) {
    have = true;
    thumbWriteFile(path, srcSize);   // next time it is read back instead
  }
  tDec = micros() - t;
  if (DEBUG_PERF) {
    Serial.printf("[PERF] thumb %s: open %.1f ms, %s %.1f ms, decode+save %.1f ms\n",
                  path, tOpen / 1000.0f, fromFile ? "thumb file" : "read", tRead / 1000.0f, tDec / 1000.0f);
  }

  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    if (have) {
      thumbSprite.setBuffer(thumbBuf, THUMB_W, THUMB_H, 16);
      thumbSprite.pushSprite(&tft, c.x, c.y);
    } else {
      // Placeholder: dark grey cell with a label
      tft.fillRect(c.x, c.y, c.w, c.h, tft.color565(30, 30, 30));
      tft.setTextDatum(middle_center);
      tft.setTextSize(1);
      tft.setTextColor(0x4208);
      tft.drawString(isVideo ? "VID" : "IMG", c.x + c.w / 2, c.y + c.h / 2);
      tft.setTextDatum(top_left);
    }
    xSemaphoreGive(spiMutex);
  }
  xSemaphoreGive(thumbBufMutex);
}

// Helper: draw selection border (encoder cursor) around a grid cell.
void drawGridCursor(int col, int row, uint16_t color) {
  UiRect c = gridCellRect(row * GRID_COLS + col);
  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    for (int k = 1; k <= 3; k++) tft.drawRect(c.x - k, c.y - k, c.w + 2 * k, c.h + 2 * k, color);
    xSemaphoreGive(spiMutex);
  }
}

// Helper: clear selection border by drawing black over it.
void clearGridCursor(int col, int row) {
  drawGridCursor(col, row, TFT_BLACK);
}

// Photo or video grid page: header (back + title), 4x3 thumbnails, page buttons.
// Tap zones are in translateTouch (same rects from shared.h).
static void drawGrid(bool isVideo) {
  if (galleryFileCount == 0) return;

  int totalPages = (galleryFileCount + GRID_ITEMS_PER_PAGE - 1) / GRID_ITEMS_PER_PAGE;
  if (gridPage >= totalPages) gridPage = totalPages - 1;
  if (gridPage < 0) gridPage = 0;
  int pageStart = gridPage * GRID_ITEMS_PER_PAGE;

  // Chrome first, so the screen responds at once; thumbnails fill in after
  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    tft.fillScreen(TFT_BLACK);
    uiDrawHeader(isVideo ? "VIDEOS" : "PHOTOS", TFT_CYAN, true, navBackFocused());
    uiDrawPageButton(GRID_PREV_BTN, false, gridPage > 0);
    uiDrawPageButton(GRID_NEXT_BTN, true, gridPage < totalPages - 1);
    char pg[16];
    snprintf(pg, sizeof(pg), "%d / %d", gridPage + 1, totalPages);
    uiFont(&fonts::FreeSansBold12pt7b);
    tft.setTextDatum(middle_center);
    tft.setTextColor(TFT_WHITE);
    tft.drawString(pg, SCREEN_W / 2, GRID_PREV_BTN.y + GRID_PREV_BTN.h / 2);
    uiResetFont();
    xSemaphoreGive(spiMutex);
  }

  const uint32_t t0 = millis();
  int cells = 0;
  for (int i = 0; i < GRID_ITEMS_PER_PAGE; i++) {
    int fileIdx = pageStart + i;
    if (fileIdx >= galleryFileCount) break;
    renderThumbCell(i % GRID_COLS, i / GRID_COLS, fileIdx, isVideo);
    cells++;
  }
  Serial.printf("[GAL] Grid page %d: %d thumbnails in %lu ms\n",
                gridPage + 1, cells, (unsigned long)(millis() - t0));

  // Draw cursor on current selection (not while the encoder focus is on <)
  int localIdx = galleryIndex - pageStart;
  if (!navBackFocused() && localIdx >= 0 && localIdx < GRID_ITEMS_PER_PAGE) {
    drawGridCursor(localIdx % GRID_COLS, localIdx / GRID_COLS, TFT_CYAN);
  }
}

// Encoder focus moved between < and a cell of the same page: header and cursor only.
void gridRefreshFocus() {
  const bool back = navBackFocused();
  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    uiDrawBackButton(back);
    xSemaphoreGive(spiMutex);
  }
  const int localIdx = galleryIndex - gridPage * GRID_ITEMS_PER_PAGE;
  if (localIdx >= 0 && localIdx < GRID_ITEMS_PER_PAGE) {
    drawGridCursor(localIdx % GRID_COLS, localIdx / GRID_COLS, back ? TFT_BLACK : TFT_CYAN);
  }
}

void drawPhotoGrid() { drawGrid(false); }
void drawVideoGrid() { drawGrid(true); }

// Gallery type selection (Photos / Videos): two large tiles.
void drawGalleryTypeMenu() {
  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    tft.fillScreen(TFT_BLACK);
    const bool back = navBackFocused();
    uiDrawHeader("GALLERY", TFT_CYAN, true, back);
    uiDrawTile(GAL_TYPE_PHOTOS, "Photos", "", TFT_CYAN, !back && galleryTypeSelection == 0);
    uiDrawTile(GAL_TYPE_VIDEOS, "Videos", "", TFT_MAGENTA, !back && galleryTypeSelection == 1);
    xSemaphoreGive(spiMutex);
  }
}

// Status line under a tile pair or over the gallery (e.g. "Scanning SD card...").
void drawGalleryStatus(const char *msg, uint16_t color) {
  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    tft.fillRect(0, SCREEN_H - 14, SCREEN_W, 14, TFT_BLACK);
    uiFont(&fonts::FreeSans9pt7b);
    tft.setTextDatum(bottom_center);
    tft.setTextColor(color);
    tft.drawString(msg, SCREEN_W / 2, SCREEN_H);
    uiResetFont();
    xSemaphoreGive(spiMutex);
  }
}

// Human-readable file size
static void formatSize(char *out, size_t n, size_t bytes) {
  if (bytes < 1024 * 1024) snprintf(out, n, "%.1f KB", bytes / 1024.0f);
  else                     snprintf(out, n, "%.1f MB", bytes / 1048576.0f);
}

// Header + side arrows + info line shared by the photo and video detail views.
// Caller holds spiMutex.
static void drawMediaChrome(const char *filePath, size_t bytes) {
  char title[24];
  snprintf(title, sizeof(title), "%d / %d", galleryIndex + 1, galleryFileCount);
  uiDrawHeader(title, TFT_WHITE, true, navBackFocused());
  uiDrawHeaderAction("Delete", TFT_RED);
  if (galleryIndex > 0)                    uiDrawSideArrow(28, MEDIA_CY, false);
  if (galleryIndex < galleryFileCount - 1) uiDrawSideArrow(SCREEN_W - 28, MEDIA_CY, true);

  const char *name = (filePath[0] == '/') ? filePath + 1 : filePath;
  char info[48], sz[16];
  formatSize(sz, sizeof(sz), bytes);
  snprintf(info, sizeof(info), "%s   %s", name, sz);
  uiDrawInfoLine(info, SCREEN_H - 9);
}

// Encoder focus moved to / from <: redraw the header only (the photo stays).
void mediaRefreshHeader() {
  char title[24];
  snprintf(title, sizeof(title), "%d / %d", galleryIndex + 1, galleryFileCount);
  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    uiDrawHeader(title, TFT_WHITE, true, navBackFocused());
    uiDrawHeaderAction("Delete", TFT_RED);
    xSemaphoreGive(spiMutex);
  }
}

// Single photo: 1280x720 JPEG scaled to 435x245 below the header.
// Reads the file into dispBuf[0] (free: the camera copy is paused in gallery states).
void drawGalleryPhotoView() {
  if (!globalSDState.isMounted) return;
  char filePath[GALLERY_NAME_LEN];
  if (!galleryCopyPath(galleryIndex, filePath, sizeof(filePath))) return;
  uint8_t *jpgBuf = dispBuf[0];
  size_t jpgLen = 0;
  size_t fileBytes = 0;

  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    File f = SD.open(filePath, FILE_READ);
    if (f) {
      fileBytes = f.size();
      if (fileBytes <= DISP_BUF_SIZE && jpgBuf) jpgLen = f.read(jpgBuf, fileBytes);
      f.close();
    }
    xSemaphoreGive(spiMutex);
  }

  // Decode + scale outside the SPI mutex, then push in one go
  const int w = 435, h = 245;               // 1280x720 at 0.34, below the header
  const int x = (SCREEN_W - w) / 2, y = UI_HEADER_H + 2;
  uint16_t *view = jpegViewBuffer();
  uint32_t tD = micros();
  bool decoded = jpgLen > 0 && view && jpegDecodeScaled(jpgBuf, jpgLen, view, w, h);
  uint32_t tDec = micros() - tD;

  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    tft.fillScreen(TFT_BLACK);
    if (decoded) {
      tD = micros();
      tft.pushImage(x, y, w, h, view);
      if (DEBUG_PERF) Serial.printf("[PERF] photo view %s: %u B, decode %.1f ms, push %.1f ms\n",
                                    filePath, (unsigned)jpgLen, tDec / 1000.0f, (micros() - tD) / 1000.0f);
    } else {
      uiFont(&fonts::FreeSansBold12pt7b);
      tft.setTextDatum(middle_center);
      tft.setTextColor(TFT_RED);
      tft.drawString("Cannot display", SCREEN_W / 2, MEDIA_CY);
      uiResetFont();
    }
    drawMediaChrome(filePath, fileBytes);
    xSemaphoreGive(spiMutex);
  }
}

// Extract the Nth JPEG frame from an AVI file's MOVI list.
// Returns the JPEG data size written to buf, or 0 on failure.
// Caller must hold spiMutex (SD file access) and ensure buf is large enough.
// Fast path: find the frame through the idx1 index at the end of the file (one
// small read) instead of walking every chunk header from the start (~25 reads
// and seeks for frame 12, ~180 ms). Layout written by avi_writer.cpp: the movi
// LIST header is at 312 ("LIST", size, "movi"), idx1 offsets are relative to the
// "movi" fourcc at 320, and after the movi list come INFO and idx1.
// Returns 0 if the index is missing or does not check out (e.g. an unfinished
// recording, whose header is still zero): the caller then walks the chunks.
static size_t extractAVIFrameIdx1(File &f, uint8_t *buf, size_t bufSize, int targetFrame) {
  const uint32_t MOVI_LIST = 312, MOVI_FOURCC = 320;
  uint8_t h[12];
  f.seek(MOVI_LIST);
  if (f.read(h, 12) != 12 || memcmp(h, "LIST", 4) != 0 || memcmp(h + 8, "movi", 4) != 0) return 0;
  uint32_t moviSize;
  memcpy(&moviSize, h + 4, 4);
  if (moviSize < 4) return 0;

  // Walk the few top-level chunks after movi (INFO LIST, then idx1)
  uint32_t pos = MOVI_FOURCC + moviSize, fileSize = f.size();
  for (int guard = 0; guard < 4 && pos + 8 <= fileSize; guard++) {
    f.seek(pos);
    if (f.read(h, 8) != 8) return 0;
    uint32_t sz;
    memcpy(&sz, h + 4, 4);
    if (memcmp(h, "idx1", 4) == 0) {
      // Entries: fourcc, flags, offset, size (16 bytes). Read in small batches.
      uint8_t e[16 * 32];
      uint32_t entries = sz / 16, read = 0;
      int vIdx = 0;
      while (read < entries) {
        uint32_t n = entries - read;
        if (n > 32) n = 32;
        if (f.read(e, n * 16) != n * 16) return 0;
        for (uint32_t i = 0; i < n; i++) {
          const uint8_t *en = e + i * 16;
          if (memcmp(en, "00dc", 4) != 0) continue;
          if (vIdx++ != targetFrame) continue;
          uint32_t off, len;
          memcpy(&off, en + 8, 4);
          memcpy(&len, en + 12, 4);
          if (len == 0 || len > bufSize) return 0;
          // Verify the chunk header the index points at before trusting it
          f.seek(MOVI_FOURCC + off);
          uint8_t ch[8];
          if (f.read(ch, 8) != 8 || memcmp(ch, "00dc", 4) != 0) return 0;
          return (f.read(buf, len) == len) ? len : 0;
        }
        read += n;
      }
      return 0;
    }
    pos += 8 + sz + (sz & 1);
  }
  return 0;
}

// Skips `chunkSize` bytes of chunk data. False if that goes past the end of the
// file: a corrupt size (e.g. 0xFFFFFFF8) would otherwise wrap the 32-bit
// position back onto the same chunk and loop forever with spiMutex held.
static bool aviSkipChunk(File &f, uint32_t chunkSize) {
  uint64_t next = (uint64_t)f.position() + chunkSize;
  if (next > f.size()) return false;
  return f.seek((uint32_t)next);
}

size_t extractAVIFrame(File &aviFile, uint8_t *buf, size_t bufSize, int targetFrame) {
  if (!aviFile || !buf || bufSize == 0) return 0;

  size_t n = extractAVIFrameIdx1(aviFile, buf, bufSize, targetFrame);
  if (n > 0) return n;

  // Fallback: walk the movi chunks from the start
  aviFile.seek(AVI_HEADER_SIZE);  // skip AVI header, enter MOVI

  int videoFrameIdx = 0;
  uint8_t tag[4];

  while (aviFile.read(tag, 4) == 4) {
    uint32_t chunkSize = 0;
    if (aviFile.read((uint8_t*)&chunkSize, 4) != 4) break;

    // Stop at idx1 marker
    if (tag[0] == 'i' && tag[1] == 'd' && tag[2] == 'x' && tag[3] == '1') break;

    // "00dc" = video frame (JPEG)
    if (tag[0] == 0x30 && tag[1] == 0x30 && tag[2] == 0x64 && tag[3] == 0x63) {
      if (videoFrameIdx == targetFrame && chunkSize > 0 && chunkSize <= bufSize) {
        size_t rd = aviFile.read(buf, chunkSize);
        return (rd == chunkSize) ? chunkSize : 0;
      }
      videoFrameIdx++;
    }

    // Skip this chunk's data (seek past it)
    if (!aviSkipChunk(aviFile, chunkSize)) break;
  }

  return 0;  // target frame not found
}

// Single video: frame 12 (~1.2 s in) as a 367x245 still, a large play button in
// the centre (tap it or click the encoder to play).
void drawGalleryVideoView() {
  char filePath[GALLERY_NAME_LEN];
  if (!galleryCopyPath(galleryIndex, filePath, sizeof(filePath))) return;
  uint8_t *thumbBuf = dispBuf[0];  // safe — camera copy paused during gallery
  size_t thumbLen = 0;
  size_t fileBytes = 0;

  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    File aviFile = SD.open(filePath, FILE_READ);
    if (aviFile) {
      fileBytes = aviFile.size();
      thumbLen = extractAVIFrame(aviFile, thumbBuf, DISP_BUF_SIZE, 12);
      aviFile.close();
    }
    xSemaphoreGive(spiMutex);
  }

  const int w = 367, h = 245;               // 480x320 at ~0.765
  const int x = (SCREEN_W - w) / 2, y = UI_HEADER_H + 2;
  uint16_t *view = jpegViewBuffer();
  bool decoded = thumbLen > 0 && view && jpegDecodeScaled(thumbBuf, thumbLen, view, w, h);

  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    tft.fillScreen(TFT_BLACK);
    if (decoded) tft.pushImage(x, y, w, h, view);

    // Play button
    const int cx = SCREEN_W / 2, cy = MEDIA_CY, r = 40;
    tft.fillCircle(cx, cy, r, TFT_BLACK);
    tft.drawCircle(cx, cy, r, TFT_CYAN);
    tft.drawCircle(cx, cy, r - 1, TFT_CYAN);
    tft.fillTriangle(cx - 12, cy - 20, cx - 12, cy + 20, cx + 22, cy, TFT_CYAN);

    drawMediaChrome(filePath, fileBytes);
    xSemaphoreGive(spiMutex);
  }
}

// Delete confirmation: file name and two large buttons, Cancel / Delete.
void drawDeleteConfirm() {
  char path[GALLERY_NAME_LEN];
  if (!galleryCopyPath(galleryIndex, path, sizeof(path))) return;

  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    tft.fillScreen(TFT_BLACK);
    const bool back = navBackFocused();
    uiDrawHeader("DELETE?", TFT_RED, true, back);

    const char *name = path;
    if (name[0] == '/') name++;
    uiFont(&fonts::FreeSansBold12pt7b);
    tft.setTextDatum(middle_center);
    tft.setTextColor(TFT_WHITE);
    tft.drawString(name, SCREEN_W / 2, 96);
    uiResetFont();
    uiDrawInfoLine("This cannot be undone", 124);

    uiDrawTile(DEL_CANCEL_BTN, "Cancel", "", TFT_GREEN, !back && deleteSelection == 0);
    uiDrawTile(DEL_DELETE_BTN, "Delete", "", TFT_RED, !back && deleteSelection == 1);
    xSemaphoreGive(spiMutex);
  }
}

// Silent AVI video playback on TFT.
// Parses MOVI LIST for 00dc (JPEG) chunks, skips 01wb (audio) chunks.
// Uses dispBuf[0] as frame read buffer (safe — camera copy is paused).
// Runs in taskDisplay context; consumes encoder events for pause/stop.
// ---- Video player control column (same geometry as the viewfinder column) ----
// Status block: frame counter and playback time. Caller holds spiMutex.
static void drawPlayerStatus(int frameNum, uint32_t frameTimeMs) {
  const int x0 = VF_PANEL_X + 1, cx = VF_PANEL_CX;
  tft.fillRect(x0, 0, VF_PANEL_W - 1, 90, TFT_BLACK);
  uint32_t sec = (uint32_t)frameNum * frameTimeMs / 1000;
  char t[16];
  snprintf(t, sizeof(t), "%02u:%02u", (unsigned)(sec / 60), (unsigned)(sec % 60));
  uiFont(&fonts::FreeSansBold12pt7b);
  tft.setTextDatum(middle_center);
  tft.setTextColor(TFT_WHITE);
  tft.drawString(t, cx, 26);
  uiFont(&fonts::FreeSans9pt7b);
  tft.setTextColor(0x9CF3);
  snprintf(t, sizeof(t), "frame %d", frameNum);
  tft.drawString(t, cx, 58);
  uiResetFont();
}

// Pause/play button (shutter position) and STOP (MENU position). focus = encoder
// focus: 0 = pause/play, 1 = STOP (cyan ring). Caller holds spiMutex.
static void drawPlayerColumn(bool paused, int frameNum, int focus = 0) {
  const int x0 = VF_PANEL_X, cx = VF_PANEL_CX, cy = VF_SHUTTER_CY, r = VF_SHUTTER_R;
  tft.fillRect(x0, 90, VF_PANEL_W, SCREEN_H - 90, TFT_BLACK);
  tft.drawFastVLine(x0, 0, SCREEN_H, 0x2104);
  tft.fillCircle(cx, cy, r, TFT_WHITE);
  tft.fillCircle(cx, cy, r - 5, TFT_BLACK);
  if (paused) {   // show "play"
    tft.fillTriangle(cx - 14, cy - 22, cx - 14, cy + 22, cx + 24, cy, TFT_CYAN);
  } else {        // show "pause"
    tft.fillRect(cx - 18, cy - 20, 12, 40, TFT_WHITE);
    tft.fillRect(cx + 6, cy - 20, 12, 40, TFT_WHITE);
  }
  if (focus == 0) for (int k = 3; k <= 5; k++) tft.drawCircle(cx, cy, r + k, TFT_CYAN);
  tft.fillRoundRect(x0 + 10, VF_MENU_Y, VF_PANEL_W - 20, VF_MENU_H, 10, 0x2104);
  for (int k = 0; k < (focus == 1 ? 3 : 1); k++)
    tft.drawRoundRect(x0 + 10 + k, VF_MENU_Y + k, VF_PANEL_W - 20 - 2 * k, VF_MENU_H - 2 * k, 10 - k,
                      focus == 1 ? TFT_CYAN : TFT_RED);
  uiFont(&fonts::FreeSansBold12pt7b);
  tft.setTextDatum(middle_center);
  tft.setTextColor(TFT_RED);
  tft.drawString("STOP", cx, VF_MENU_Y + VF_MENU_H / 2);
  uiResetFont();
  if (frameNum == 0) drawPlayerStatus(0, 1);
}

// Back to the video detail view, unless another task already moved on (a shutter
// press during playback goes to IDLE and must stay there).
static void leavePlayer() {
  if (appStateTransition(STATE_VIDEO_PLAYING, STATE_GALLERY_VIDEO_VIEW)) {
    galleryNeedsRedraw = true;
    if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
  }
}

void playVideoOnTFT() {
  char filePath[GALLERY_NAME_LEN];
  if (!galleryCopyPath(galleryIndex, filePath, sizeof(filePath))) {
    leavePlayer();
    return;
  }

  File aviFile;
  bool opened = false;
  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    aviFile = SD.open(filePath, FILE_READ);
    opened = (bool)aviFile;
    xSemaphoreGive(spiMutex);
  }

  if (!opened) {
    if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
      tft.fillScreen(TFT_BLACK);
      tft.setTextDatum(middle_center);
      tft.setTextSize(2);
      tft.setTextColor(TFT_RED);
      tft.drawString("Cannot open file", SCREEN_W / 2, SCREEN_H / 2);
      tft.setTextDatum(top_left);
      xSemaphoreGive(spiMutex);
    }
    vTaskDelay(pdMS_TO_TICKS(1000));
    leavePlayer();
    return;
  }

  Serial.printf("[GAL] Playing: %s\n", filePath);

  // Same layout as the viewfinder: video on the left, control column on the right
  // (pause/play in the shutter position, STOP in the MENU position).
  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    tft.fillScreen(TFT_BLACK);
    drawPlayerColumn(false, 0);
    xSemaphoreGive(spiMutex);
  }

  // Read microSecPerFrame from AVI header (offset 32, 4 bytes LE) so playback
  // speed matches the actual recording rate, even if capture FPS varied.
  uint32_t microSecPerFrame = 0;
  uint32_t frameTimeMs = 1000 / TARGET_FPS;  // fallback: 100ms
  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    aviFile.seek(32);
    if (aviFile.read((uint8_t*)&microSecPerFrame, 4) == 4 &&
        microSecPerFrame > 0 && microSecPerFrame < 1000000) {
      frameTimeMs = microSecPerFrame / 1000;
      Serial.printf("[GAL] AVI microSecPerFrame=%u → %u ms/frame\n",
                    microSecPerFrame, frameTimeMs);
    } else {
      Serial.printf("[GAL] Bad microSecPerFrame (%u), using default %u ms\n",
                    microSecPerFrame, frameTimeMs);
    }
    // Seek to MOVI chunk data start (past header)
    aviFile.seek(AVI_HEADER_SIZE);
    xSemaphoreGive(spiMutex);
  }

  uint8_t *frameBuf = dispBuf[0];  // reuse display buffer (camera copy paused)
  bool paused = false;
  bool stopped = false;
  int frameNum = 0;
  int unknownChunks = 0;
  const uint32_t playStart = millis();
  uint32_t lastStatus = 0;
  // Playback clock: video frame k is due at clockStart + k * frameTimeMs. A frame
  // that is already more than one frame late is skipped (not decoded), so the
  // video plays at real speed and full size even though decoding a frame takes
  // ~230 ms here (4:2:2 JPEG without JPEGDEC's SIMD path + scaling in PSRAM).
  uint32_t clockStart = 0, pauseStart = 0;
  int videoIdx = 0, skipped = 0;

  int plFocus = 0;   // encoder focus: 0 = pause/play, 1 = STOP
  while (!stopped && appState == STATE_VIDEO_PLAYING) {
    // Input: tap = pause-resume; long press, STOP or back = stop.
    // Encoder: turn moves the focus between pause/play and STOP, click presses it.
    InputEvent ev;
    while (xQueueReceive(inputEventQueue, &ev, 0) == pdTRUE) {
      bool stopTap = (ev.type == INPUT_TOUCH_TAP) &&
                     (vfMenuHit(ev.x, ev.y) || UI_BACK_HIT.contains(ev.x, ev.y));
      if (ev.type == INPUT_ENC_CW || ev.type == INPUT_ENC_CCW) {
        plFocus = 1 - plFocus;
        if (xSemaphoreTake(spiMutex, pdMS_TO_TICKS(50))) {
          drawPlayerColumn(paused, videoIdx, plFocus);
          xSemaphoreGive(spiMutex);
        }
      } else if (ev.type == INPUT_ENC_LONG || stopTap || (ev.type == INPUT_ENC_CLICK && plFocus == 1)) {
        stopped = true;
      } else if (ev.type == INPUT_ENC_CLICK || ev.type == INPUT_TOUCH_TAP) {
        paused = !paused;
        if (paused) pauseStart = millis();
        else if (clockStart) clockStart += millis() - pauseStart;   // the clock stops while paused
        if (xSemaphoreTake(spiMutex, pdMS_TO_TICKS(50))) {
          drawPlayerColumn(paused, videoIdx, plFocus);
          xSemaphoreGive(spiMutex);
        }
      }
    }

    if (paused) {
      vTaskDelay(pdMS_TO_TICKS(50));
      continue;
    }

    // ── Read the next chunk under the SPI mutex; decode a video frame outside
    // it (JPEGDEC + scale), then take the mutex again only to push it.
    uint8_t tag[4];
    uint32_t chunkSize = 0;
    size_t bytesRead = 0;
    bool endOfData = false;
    bool drewFrame = false;  // only apply frame timing after a video frame
    bool frameReady = false; // frameBuf holds a complete JPEG frame

    if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
      bytesRead = aviFile.read(tag, 4);
      if (bytesRead == 4) {
        aviFile.read((uint8_t*)&chunkSize, 4);
      }

      if (bytesRead < 4) {
        endOfData = true;
      } else if (tag[0] == 'i' && tag[1] == 'd' && tag[2] == 'x' && tag[3] == '1') {
        endOfData = true;
      }
      // "00dc" = video frame (JPEG)
      else if (tag[0] == 0x30 && tag[1] == 0x30 && tag[2] == 0x64 && tag[3] == 0x63) {
        unknownChunks = 0;
        if (clockStart == 0) clockStart = millis();
        const uint32_t due = clockStart + (uint32_t)videoIdx * frameTimeMs;
        const bool late = (int32_t)(millis() - due) > (int32_t)frameTimeMs;
        videoIdx++;
        if (late) {
          if (!aviSkipChunk(aviFile, chunkSize)) endOfData = true;   // behind schedule: skip this frame
          skipped++;
        } else if (chunkSize > 0 && chunkSize <= DISP_BUF_SIZE && frameBuf) {
          size_t rd = aviFile.read(frameBuf, chunkSize);
          frameReady = (rd == chunkSize);
        } else {
          if (!aviSkipChunk(aviFile, chunkSize)) endOfData = true;
        }
      }
      // "01wb" = audio chunk — skip
      else if (tag[0] == 0x30 && tag[1] == 0x31 && tag[2] == 0x77 && tag[3] == 0x62) {
        unknownChunks = 0;
        if (!aviSkipChunk(aviFile, chunkSize)) endOfData = true;
      }
      // Unknown chunk — skip
      else {
        unknownChunks++;
        if (unknownChunks > 10) {
          Serial.println("[GAL] Too many unknown chunks, aborting playback.");
          endOfData = true;
        } else {
          if (!aviSkipChunk(aviFile, chunkSize)) endOfData = true;
        }
      }
      xSemaphoreGive(spiMutex);
    }

    if (endOfData) break;

    if (frameReady) {
      // 480x320 frame at 2/3 -> 320x213, vertically centred in the left area
      const int vw = UI_W, vh = 213;
      uint16_t *view = jpegViewBuffer();
      uint32_t tD = micros();
      bool decoded = view && jpegDecodeScaled(frameBuf, chunkSize, view, vw, vh);
      uint32_t tDec = micros() - tD;
      if (decoded && xSemaphoreTake(spiMutex, portMAX_DELAY)) {
        tD = micros();
        tft.pushImage(0, (SCREEN_H - vh) / 2, vw, vh, view);
        uint32_t tPush = micros() - tD;
        frameNum++;
        drewFrame = true;
        if (millis() - lastStatus >= 500) {   // frame counter / time, 2 Hz
          lastStatus = millis();
          drawPlayerStatus(videoIdx, frameTimeMs);
        }
        xSemaphoreGive(spiMutex);
        if (DEBUG_PERF) {
          static uint32_t accD = 0, accP = 0, n = 0;
          accD += tDec; accP += tPush;
          if (++n == 20) {
            Serial.printf("[PERF] playback: decode %.1f ms + push %.1f ms per frame (%u B)\n",
                          accD / 20000.0f, accP / 20000.0f, (unsigned)chunkSize);
            accD = accP = n = 0;
          }
        }
      }
    }

    // Frame timing — only after rendering a video frame: wait until the next
    // frame is due (never when running late). Audio/unknown chunks loop back
    // immediately so they don't add to the frame interval.
    if (drewFrame) {
      int32_t wait = (int32_t)(clockStart + (uint32_t)videoIdx * frameTimeMs - millis());
      if (wait > 0) vTaskDelay(pdMS_TO_TICKS(wait));
    }
  }

  // Close file and return to video list
  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    aviFile.close();
    xSemaphoreGive(spiMutex);
  }

  uint32_t playMs = millis() - playStart;
  Serial.printf("[GAL] Playback ended. %d of %d frames shown (%d skipped) in %u ms (%.1f fps shown), stopped: %d\n",
                frameNum, videoIdx, skipped, playMs, playMs ? frameNum * 1000.0f / playMs : 0.0f, (int)stopped);

  // Stopped or finished: back to the video detail view (Delete lives there)
  leavePlayer();
}

// ================= SLIDESHOW MODE =================
// Runs in taskDisplay context (Core 1).
// Camera is deinited (STATE_SLIDESHOW is in taskCapture skip list).
// Scans SD for .jpg files on entry, then cycles through them full-screen.
// ENC_CLICK = pause/resume | ENC_LONG = exit to MENU_MAIN
// Shutter = handled externally by taskInput (sets appState = STATE_MENU_MAIN)
void runSlideshow() {
  scanGalleryFiles(false);

  if (galleryFileCount == 0) {
    if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
      tft.fillScreen(TFT_BLACK);
      uiDrawHeader("SLIDESHOW", TFT_MAGENTA, false);
      uiFont(&fonts::FreeSansBold18pt7b);
      tft.setTextDatum(middle_center);
      tft.setTextColor(TFT_RED);
      tft.drawString("No photos found", SCREEN_W / 2, 150);
      uiResetFont();
      uiDrawInfoLine("Take some photos first", 196);
      xSemaphoreGive(spiMutex);
    }
    vTaskDelay(pdMS_TO_TICKS(2000));
    if (appStateTransition(STATE_SLIDESHOW, STATE_MENU_MAIN)) {
      freeGalleryFiles();
      galleryNeedsRedraw = true;
      if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
    }
    return;
  }

  int intervalMs = camSettings.slideshow_interval * 1000;
  if (intervalMs < 1000) intervalMs = 3000;

  Serial.printf("[SLIDE] Starting slideshow: %d photos, %ds interval\n",
                galleryFileCount, camSettings.slideshow_interval);

  galleryIndex = 0;
  int shownIndex = 0;          // photo currently on screen (galleryIndex = next one)
  bool paused = false;
  unsigned long lastAdvance = 0;

  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    tft.fillScreen(TFT_BLACK);
    uiFont(&fonts::FreeSansBold24pt7b);
    tft.setTextDatum(middle_center);
    tft.setTextColor(TFT_MAGENTA);
    tft.drawString("SLIDESHOW", SCREEN_W / 2, SCREEN_H / 2);
    uiResetFont();
    xSemaphoreGive(spiMutex);
  }
  vTaskDelay(pdMS_TO_TICKS(800));

  bool backFocus = false;   // encoder focus on < (drawn over the photo, slideshow paused)
  while (appState == STATE_SLIDESHOW) {
    // Input: click / tap = pause-resume; swipe or encoder turn = next / previous
    // now; long press or the back button = exit. Encoder: turning back past the
    // first photo shows < with the focus (click = exit); turning forward leaves it.
    InputEvent ev;
    while (xQueueReceive(inputEventQueue, &ev, 0) == pdTRUE) {
      bool backTap = (ev.type == INPUT_TOUCH_TAP) && UI_BACK_HIT.contains(ev.x, ev.y);
      const bool turn = (ev.type == INPUT_ENC_CW || ev.type == INPUT_ENC_CCW);
      if (backFocus && !backTap && (ev.type == INPUT_TOUCH_TAP || ev.type == INPUT_TOUCH_SWIPE)) {
        backFocus = false;             // touch: drop the encoder focus, show the photo again
        galleryIndex = shownIndex;
        paused = false;
        lastAdvance = 0;
      } else if (turn && backFocus) {
        if (ev.type == INPUT_ENC_CW) {
          backFocus = false;
          galleryIndex = shownIndex;   // redraw the photo without the button
          paused = false;
          lastAdvance = 0;
        }
      } else if (ev.type == INPUT_ENC_CCW && shownIndex == 0) {
        backFocus = true;
        paused = true;
        if (xSemaphoreTake(spiMutex, pdMS_TO_TICKS(50))) {
          uiDrawBackButton(true);
          xSemaphoreGive(spiMutex);
        }
      } else if (turn || (ev.type == INPUT_TOUCH_SWIPE && (ev.x == SWIPE_LEFT || ev.x == SWIPE_RIGHT))) {
        int step = (ev.type == INPUT_ENC_CW || (ev.type == INPUT_TOUCH_SWIPE && ev.x == SWIPE_LEFT)) ? 1 : -1;
        const int n = galleryFileCount;   // 0 if the shutter freed the list
        if (n <= 0) continue;
        galleryIndex = (shownIndex + step + n) % n;
        paused = false;
        lastAdvance = 0;       // show it now
      } else if (!backTap && !(backFocus && ev.type == INPUT_ENC_CLICK) &&
                 (ev.type == INPUT_ENC_CLICK || ev.type == INPUT_TOUCH_TAP)) {
        paused = !paused;
        if (paused) {
          if (xSemaphoreTake(spiMutex, pdMS_TO_TICKS(50))) {
            const int cx = SCREEN_W / 2, cy = SCREEN_H / 2;
            tft.fillCircle(cx, cy, 44, TFT_BLACK);
            tft.drawCircle(cx, cy, 44, TFT_WHITE);
            tft.fillRect(cx - 18, cy - 22, 12, 44, TFT_WHITE);
            tft.fillRect(cx + 6, cy - 22, 12, 44, TFT_WHITE);
            xSemaphoreGive(spiMutex);
          }
        } else {
          galleryIndex = shownIndex;  // redraw the same photo without the pause icon
          lastAdvance = 0;
        }
      } else if (ev.type == INPUT_ENC_LONG || backTap || (backFocus && ev.type == INPUT_ENC_CLICK)) {
        Serial.println("[SLIDE] Back: exiting slideshow.");
        if (appStateTransition(STATE_SLIDESHOW, STATE_MENU_MAIN)) {
          freeGalleryFiles();
          galleryNeedsRedraw = true;
          if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
        }
        return;
      }
    }

    if (paused) {
      vTaskDelay(pdMS_TO_TICKS(100));
      continue;
    }

    unsigned long now = millis();
    bool timeToAdvance = (lastAdvance == 0) ||
                         ((now - lastAdvance) >= (unsigned long)intervalMs);

    if (timeToAdvance) {
      // The shutter's exit to IDLE frees the list from taskInput: work on a copy
      char filePath[GALLERY_NAME_LEN];
      const int total = galleryFileCount;
      // Freed: emergencyExitToIdle() is still re-initialising the camera and sets
      // IDLE next. Wait for that instead of exiting to the menu in between.
      if (total <= 0 || !galleryCopyPath(galleryIndex, filePath, sizeof(filePath))) {
        vTaskDelay(pdMS_TO_TICKS(20));
        continue;
      }
      uint8_t *jpgBuf = dispBuf[0];
      size_t jpgLen = 0;

      if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
        File f = SD.open(filePath, FILE_READ);
        if (f) {
          size_t sz = f.size();
          if (sz > 0 && sz <= DISP_BUF_SIZE && jpgBuf) {
            jpgLen = f.read(jpgBuf, sz);
          }
          f.close();
        }
        xSemaphoreGive(spiMutex);
      }

      // 1280x720 at 3/8 = 480x270, full width, vertically centred. Decoded
      // outside the SPI mutex, pushed in one go.
      uint32_t tD = micros();
      bool decoded = jpgLen > 0 && jpegViewBuffer() &&
                     jpegDecodeScaled(jpgBuf, jpgLen, jpegViewBuffer(), SCREEN_W, 270);
      if (DEBUG_PERF) Serial.printf("[PERF] slideshow %s: %u B, decode %.1f ms\n",
                                    filePath, (unsigned)jpgLen, (micros() - tD) / 1000.0f);

      if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
        tft.fillScreen(TFT_BLACK);
        if (decoded) {
          tft.pushImage(0, (SCREEN_H - 270) / 2, SCREEN_W, 270, jpegViewBuffer());
        } else {
          uiFont(&fonts::FreeSansBold12pt7b);
          tft.setTextDatum(middle_center);
          tft.setTextColor(TFT_RED);
          tft.drawString("Cannot load photo", SCREEN_W / 2, SCREEN_H / 2);
          uiResetFont();
        }
        // Back button over the photo, index in the top band, name in the bottom band
        const UiRect &b = UI_BACK_BTN;
        tft.fillRoundRect(b.x, b.y, b.w, b.h, 10, 0x2104);
        tft.drawRoundRect(b.x, b.y, b.w, b.h, 10, 0x7BEF);
        tft.fillTriangle(b.x + b.w / 2 - 12, b.y + b.h / 2, b.x + b.w / 2 + 8, b.y + b.h / 2 - 14,
                         b.x + b.w / 2 + 8, b.y + b.h / 2 + 14, TFT_WHITE);
        char hdr[24];
        snprintf(hdr, sizeof(hdr), "%d / %d", galleryIndex + 1, total);
        uiFont(&fonts::FreeSans9pt7b);
        tft.setTextDatum(top_right);
        tft.setTextColor(TFT_MAGENTA);
        tft.drawString(hdr, SCREEN_W - 8, 4);
        uiResetFont();
        const char *dispName = filePath;
        if (dispName[0] == '/') dispName++;
        uiDrawInfoLine(dispName, SCREEN_H - 12);
        xSemaphoreGive(spiMutex);
      }

      shownIndex = galleryIndex;
      galleryIndex = (galleryIndex + 1) % total;
      lastAdvance = millis();
    }

    vTaskDelay(pdMS_TO_TICKS(100));
  }

  Serial.println("[SLIDE] Slideshow ended.");

  // Only redirect to MENU_MAIN if we weren't already sent to a live state
  // (e.g. shutter long-press → emergencyExitToIdle() → STATE_IDLE → recording;
  // that path already freed the list).
  if (appStateTransition(STATE_SLIDESHOW, STATE_MENU_MAIN) || appState == STATE_MENU_MAIN) {
    freeGalleryFiles();
    galleryNeedsRedraw = true;
    if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
  }
  // Otherwise (STATE_IDLE, STATE_RECORDING, etc.) leave state and camera untouched.
}