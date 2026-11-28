#include "shared.h"

// ================= AVI WRITER GLOBALS =================
// These are allocated once at boot in allocateBuffers() (main.cpp) and
// memset on each recording start. Never freed — prevents PSRAM fragmentation.
long avi_movi_size = 0;
unsigned long avi_start_time = 0;
int avi_total_frames = 0;
uint32_t *avi_frame_sizes = nullptr;
uint32_t *avi_audio_sizes = nullptr;
int avi_total_audio_chunks = 0;
static uint32_t avi_audio_bytes = 0;  // PCM bytes written (sizes vary per chunk)
uint8_t *avi_chunk_order = nullptr;  // 0=video, 1=audio — tracks actual file layout for correct idx1
int avi_total_chunks = 0;

// ================= AVI WRITER =================
void startAVI(File &file, int fps, int width, int height) {
  avi_movi_size = 0;
  avi_total_frames = 0;
  avi_total_audio_chunks = 0;
  avi_audio_bytes = 0;
  avi_total_chunks = 0;
  avi_start_time = millis();

  // Arrays are pre-allocated at boot — just zero them to clear stale data from last session.
  // This avoids PSRAM malloc/free cycles that cause heap fragmentation over multiple recordings.
  if (avi_frame_sizes) memset(avi_frame_sizes, 0, MAX_AVI_FRAMES * sizeof(uint32_t));
  if (avi_audio_sizes) memset(avi_audio_sizes, 0, MAX_AVI_FRAMES * sizeof(uint32_t));
  if (avi_chunk_order) memset(avi_chunk_order, 0, MAX_AVI_CHUNKS);

  uint8_t zero_buf[AVI_HEADER_SIZE];
  memset(zero_buf, 0, AVI_HEADER_SIZE);
  file.write(zero_buf, AVI_HEADER_SIZE);
}

bool writeAVIFrameFromBuf(File &file, uint8_t *buf, size_t len) {
  uint8_t dc_buf[4] = {0x30, 0x30, 0x64, 0x63}; // "00dc"
  size_t w1 = file.write(dc_buf, 4);

  uint32_t rem = len % 4;
  uint32_t padding = (rem == 0) ? 0 : 4 - rem;
  uint32_t totalLen = len + padding;

  size_t w2 = file.write((uint8_t*)&totalLen, 4);
  size_t w3 = file.write(buf, len);

  if (padding > 0) {
    uint8_t pad[3] = {0, 0, 0};
    file.write(pad, padding);
  }

  if (w1 != 4 || w2 != 4 || w3 != len) {
    return false;
  }

  avi_movi_size += (totalLen + 8);
  if (avi_frame_sizes && avi_total_frames < MAX_AVI_FRAMES) {
    avi_frame_sizes[avi_total_frames] = totalLen;
  }
  avi_total_frames++;
  if (avi_chunk_order && avi_total_chunks < MAX_AVI_CHUNKS) {
    avi_chunk_order[avi_total_chunks++] = 0;
  }
  return true;
}

bool writeAVIAudioChunk(File &file, uint8_t *buf, size_t bytes) {
  uint8_t wb_tag[4] = {0x30, 0x31, 0x77, 0x62}; // "01wb"
  size_t w1 = file.write(wb_tag, 4);

  uint32_t len = bytes;
  uint32_t rem = len % 4;
  uint32_t pad = (rem == 0) ? 0 : 4 - rem;
  uint32_t totalLen = len + pad;

  size_t w2 = file.write((uint8_t*)&totalLen, 4);
  size_t w3 = file.write(buf, bytes);

  if (pad > 0) {
    uint8_t zeros[3] = {0, 0, 0};
    file.write(zeros, pad);
  }

  if (w1 != 4 || w2 != 4 || w3 != bytes) return false;

  avi_movi_size += (totalLen + 8);
  avi_audio_bytes += bytes;
  if (avi_audio_sizes && avi_total_audio_chunks < MAX_AVI_FRAMES) {
    avi_audio_sizes[avi_total_audio_chunks] = totalLen;
  }
  avi_total_audio_chunks++;
  if (avi_chunk_order && avi_total_chunks < MAX_AVI_CHUNKS) {
    avi_chunk_order[avi_total_chunks++] = 1;
  }
  return true;
}

void endAVI(File &file, int fps, int width, int height) {
  // Defensive guard: if SD was removed mid-recording, the file handle is invalid.
  // Attempting to seek/write would crash or corrupt memory. Bail out gracefully.
  if (!file) {
    Serial.println("[REC] endAVI: file handle invalid (SD removed?), skipping finalization.");
    return;
  }

  unsigned long duration = millis() - avi_start_time;
  float real_fps = (float)avi_total_frames / (duration / 1000.0f);
  if (real_fps <= 0) real_fps = (float)TARGET_FPS;
  // Log only (the file format is unchanged): quality and average video frame size
  // help compare Settings > Video Quality values.
  uint32_t vidBytes = 0;
  for (int i = 0; avi_frame_sizes && i < avi_total_frames && i < MAX_AVI_FRAMES; i++) vidBytes += avi_frame_sizes[i];
  Serial.printf("[REC] Actual FPS: %.2f, frames: %d, audio chunks: %d, quality %d, avg frame %.1f KB\n",
                real_fps, avi_total_frames, avi_total_audio_chunks, VIDEO_JPEG_QUALITY,
                avi_total_frames ? vidBytes / 1024.0f / avi_total_frames : 0.0f);



  // Audio chunks carry whatever was captured (variable size), so the audio
  // stream length is the real sample count: it is the real recording time.
  uint32_t total_audio_samples = avi_audio_bytes / 2;

  // Video rate: frames over the audio duration, so both streams last exactly the
  // same (the capture is paced at ~TARGET_FPS but is never exact). Stored as
  // rate/scale with 1/1000 fps resolution; falls back to the wall-clock rate
  // when there is no audio.
  float audioSec = (float)total_audio_samples / AUDIO_SAMPLE_RATE;
  float video_fps = (audioSec > 0.5f && avi_total_frames > 0) ? avi_total_frames / audioSec : real_fps;
  if (video_fps < 1.0f) video_fps = 1.0f;
  Serial.printf("[REC] Audio %.2f s -> video rate %.3f fps\n", audioSec, video_fps);

  // step 1: write INFO LIST chunk at end of file (before idx1)
  // Contains metadata visible in media players: software, comment.
  file.seek(0, SeekEnd);

  const char *infoSoftware = "Retro Cam firmware " FIRMWARE_VERSION;
  const char *infoComment  = "Retro Cam - XIAO ESP32-S3 Sense";

  // Each INFO sub-chunk: 4-byte tag + 4-byte size + string (null-terminated, padded to even)
  auto infoChunkSize = [](const char *str) -> uint32_t {
    uint32_t len = strlen(str) + 1;  // include null terminator
    if (len % 2 != 0) len++;         // pad to even boundary (RIFF requirement)
    return len;
  };
  uint32_t isftSize = infoChunkSize(infoSoftware);
  uint32_t icmtSize = infoChunkSize(infoComment);
  // LIST header: "LIST" (4) + listSize (4) + "INFO" (4)
  // Sub-chunks: tag (4) + size (4) + data per chunk
  uint32_t infoPayload = 4 + (4 + 4 + isftSize) + (4 + 4 + icmtSize);

  file.write((const uint8_t*)"LIST", 4);
  file.write((uint8_t*)&infoPayload, 4);
  file.write((const uint8_t*)"INFO", 4);

  // Helper lambda: write a single INFO sub-chunk
  auto writeInfoChunk = [&](const char *tag, const char *str, uint32_t paddedSize) {
    file.write((const uint8_t*)tag, 4);
    file.write((uint8_t*)&paddedSize, 4);
    file.write((const uint8_t*)str, strlen(str) + 1);
    // Pad to even boundary if needed
    if ((strlen(str) + 1) % 2 != 0) {
      uint8_t pad = 0;
      file.write(&pad, 1);
    }
  };

  writeInfoChunk("ISFT", infoSoftware, isftSize);
  writeInfoChunk("ICMT", infoComment, icmtSize);



  // step 2: write idx1 at end of file
  file.write((const uint8_t*)"idx1", 4);
  int total_idx_entries = avi_total_chunks;
  uint32_t idx1Size = total_idx_entries * 16;
  file.write((uint8_t*)&idx1Size, 4);

  // Build idx1 in actual chunk write order (not assumed V-A interleaving).
  // Entries are batched (IDX1_BATCH x 16 bytes per file.write): a long clip has
  // ~18000 entries, and four tiny writes each made stopping take seconds.
  // Same bytes as before: fourcc, flags, offset from 'movi', size (all LE).
  struct Idx1Entry { char id[4]; uint32_t flags, offset, size; };
  static const int IDX1_BATCH = 512;                 // 8 KB, static: off the stack
  static Idx1Entry batch[IDX1_BATCH];
  int nb = 0;
  uint32_t chunkOffset = 4;
  int vi = 0, ai = 0;
  for (int i = 0; i < avi_total_chunks; i++) {
    Idx1Entry &e = batch[nb++];
    if (avi_chunk_order && avi_chunk_order[i] == 0) {
      uint32_t fSize = (avi_frame_sizes && vi < MAX_AVI_FRAMES) ? avi_frame_sizes[vi] : 0;
      memcpy(e.id, "00dc", 4);
      e.flags = 0x10;  // AVIIF_KEYFRAME
      e.offset = chunkOffset;
      e.size = fSize;
      chunkOffset += fSize + 8;
      vi++;
    } else {
      uint32_t aSize = (avi_audio_sizes && ai < MAX_AVI_FRAMES) ? avi_audio_sizes[ai] : 0;
      memcpy(e.id, "01wb", 4);
      e.flags = 0x00;
      e.offset = chunkOffset;
      e.size = aSize;
      chunkOffset += aSize + 8;
      ai++;
    }
    if (nb == IDX1_BATCH || i == avi_total_chunks - 1) {
      file.write((const uint8_t*)batch, nb * sizeof(Idx1Entry));
      nb = 0;
    }
  }
  static_assert(sizeof(Idx1Entry) == 16, "idx1 entries must be 16 bytes");

  // step 3: capture exact file position right after idx1 — file.size() may return
  // stale data before FAT commits, which caused riffSize = 0xFFFFFFF8 in MediaInfo.
  uint32_t totalSize = (uint32_t)file.position();
  uint32_t riffSize  = totalSize - 8;

  file.seek(0);
  // microSecPerFrame matches the video rate computed above (the on-device player reads it).
  uint32_t microSecPerFrame_hdr = (uint32_t)(1000000.0f / video_fps + 0.5f);
  uint32_t maxBytesPerSec = (uint32_t)((width * height * 2) * video_fps) + AUDIO_SAMPLE_RATE * 2;

  file.write((const uint8_t*)"RIFF", 4);
  file.write((uint8_t*)&riffSize, 4);
  file.write((const uint8_t*)"AVI ", 4);

  file.write((const uint8_t*)"LIST", 4);
  uint32_t hdrlSize = 292;
  file.write((uint8_t*)&hdrlSize, 4);
  file.write((const uint8_t*)"hdrl", 4);

  file.write((const uint8_t*)"avih", 4);
  uint32_t avihSize = 56;
  file.write((uint8_t*)&avihSize, 4);

  file.write((uint8_t*)&microSecPerFrame_hdr, 4);
  file.write((uint8_t*)&maxBytesPerSec, 4);
  uint32_t padding = 0;
  file.write((uint8_t*)&padding, 4);
  uint32_t avih_flags = 0x10;  // AVIF_HASINDEX
  file.write((uint8_t*)&avih_flags, 4);
  file.write((uint8_t*)&avi_total_frames, 4);
  file.write((uint8_t*)&padding, 4);
  uint32_t streams = 2;  // video + audio
  file.write((uint8_t*)&streams, 4);
  uint32_t bufSize = width * height * 2;
  file.write((uint8_t*)&bufSize, 4);
  file.write((uint8_t*)&width, 4);
  file.write((uint8_t*)&height, 4);
  file.write((uint8_t*)&padding, 4);
  file.write((uint8_t*)&padding, 4);
  file.write((uint8_t*)&padding, 4);
  file.write((uint8_t*)&padding, 4);

  file.write((const uint8_t*)"LIST", 4);
  uint32_t strlSize = 116;
  file.write((uint8_t*)&strlSize, 4);
  file.write((const uint8_t*)"strl", 4);

  file.write((const uint8_t*)"strh", 4);
  uint32_t strhSize = 56;
  file.write((uint8_t*)&strhSize, 4);
  file.write((const uint8_t*)"vids", 4);
  file.write((const uint8_t*)"MJPG", 4);
  file.write((uint8_t*)&padding, 4);
  file.write((uint8_t*)&padding, 4);
  file.write((uint8_t*)&padding, 4);
  uint32_t scale = 1000;                                     // rate/scale = fps
  file.write((uint8_t*)&scale, 4);
  uint32_t rate = (uint32_t)(video_fps * 1000.0f + 0.5f);
  file.write((uint8_t*)&rate, 4);
  file.write((uint8_t*)&padding, 4);
  file.write((uint8_t*)&avi_total_frames, 4);
  file.write((uint8_t*)&bufSize, 4);
  file.write((uint8_t*)&padding, 4);
  file.write((uint8_t*)&padding, 4);
  file.write((uint8_t*)&padding, 4);
  file.write((uint8_t*)&padding, 4);

  file.write((const uint8_t*)"strf", 4);
  uint32_t strfSize = 40;
  file.write((uint8_t*)&strfSize, 4);
  file.write((uint8_t*)&strfSize, 4);
  file.write((uint8_t*)&width, 4);
  file.write((uint8_t*)&height, 4);
  uint16_t planes = 1;
  file.write((uint8_t*)&planes, 2);
  uint16_t bitCount = 24;
  file.write((uint8_t*)&bitCount, 2);
  file.write((const uint8_t*)"MJPG", 4);
  uint32_t imageSize = width * height * 3;
  file.write((uint8_t*)&imageSize, 4);
  file.write((uint8_t*)&padding, 4);
  file.write((uint8_t*)&padding, 4);
  file.write((uint8_t*)&padding, 4);
  file.write((uint8_t*)&padding, 4);

  // audio stream LIST (strl)
  file.write((const uint8_t*)"LIST", 4);
  uint32_t strlSize_aud = 92;
  file.write((uint8_t*)&strlSize_aud, 4);
  file.write((const uint8_t*)"strl", 4);

  // audio strh
  file.write((const uint8_t*)"strh", 4);
  file.write((uint8_t*)&strhSize, 4);
  file.write((const uint8_t*)"auds", 4);
  file.write((uint8_t*)&padding, 4);
  file.write((uint8_t*)&padding, 4);
  file.write((uint8_t*)&padding, 4);
  file.write((uint8_t*)&padding, 4);
  uint32_t audio_scale = 1;
  file.write((uint8_t*)&audio_scale, 4);
  uint32_t audio_rate = AUDIO_SAMPLE_RATE;
  file.write((uint8_t*)&audio_rate, 4);
  file.write((uint8_t*)&padding, 4);
  file.write((uint8_t*)&total_audio_samples, 4);
  uint32_t audio_buf_suggest = AUDIO_SAMPLE_RATE * 2;
  file.write((uint8_t*)&audio_buf_suggest, 4);
  file.write((uint8_t*)&padding, 4);
  uint32_t audio_sample_size = 2;
  file.write((uint8_t*)&audio_sample_size, 4);
  file.write((uint8_t*)&padding, 4);
  file.write((uint8_t*)&padding, 4);

  // audio strf (PCMWAVEFORMAT)
  file.write((const uint8_t*)"strf", 4);
  uint32_t strfSize_aud = 16;
  file.write((uint8_t*)&strfSize_aud, 4);
  uint16_t wFormatTag = 1;  // PCM
  file.write((uint8_t*)&wFormatTag, 2);
  uint16_t nChannels = 1;
  file.write((uint8_t*)&nChannels, 2);
  uint32_t nSamplesPerSec = AUDIO_SAMPLE_RATE;
  file.write((uint8_t*)&nSamplesPerSec, 4);
  uint32_t nAvgBytesPerSec = AUDIO_SAMPLE_RATE * 2;
  file.write((uint8_t*)&nAvgBytesPerSec, 4);
  uint16_t nBlockAlign = 2;
  file.write((uint8_t*)&nBlockAlign, 2);
  uint16_t wBitsPerSample = 16;
  file.write((uint8_t*)&wBitsPerSample, 2);

  // movi LIST header
  file.write((const uint8_t*)"LIST", 4);
  uint32_t moviListSize = 4 + avi_movi_size;
  file.write((uint8_t*)&moviListSize, 4);
  file.write((const uint8_t*)"movi", 4);

  // AVI metadata arrays are intentionally kept alive (never freed).
  // They are boot-allocated and reused across sessions via memset in startAVI().

  file.close();
}
