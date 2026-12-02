#pragma once
#include <Arduino.h>
#include <LittleFS.h>
#include <esp_heap_caps.h>

// 字库文件格式见 tools/gen_font.py 文件头注释
#define FONT_MAGIC 0x544E4F46u  // 'FONT'
#define FONT_VERSION 1

struct FontData {
  uint8_t* buf = nullptr;
  size_t   bufSize = 0;
  bool     ok = false;

  uint16_t glyphW = 0, glyphH = 0, asciiW = 0;
  uint16_t glyphStride = 0, asciiStride = 0;
  uint32_t glyphBytes = 0, asciiBytes = 0;
  uint32_t count = 0, dataOff = 0, asciiOff = 0, asciiCount = 0;

  bool load(const char* path) {
    unload();
    File f = LittleFS.open(path, "r");
    if (!f) return false;
    size_t n = f.size();
    if (n < 32) { f.close(); return false; }

    uint8_t* p = (uint8_t*)heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!p) p = (uint8_t*)malloc(n);
    if (!p) { f.close(); return false; }

    size_t rd = f.readBytes((char*)p, n);
    f.close();
    if (rd != n) { free(p); return false; }

    uint32_t magic = 0;
    uint16_t ver = 0;
    memcpy(&magic, p + 0, 4);
    memcpy(&ver, p + 4, 2);
    if (magic != FONT_MAGIC || ver != FONT_VERSION) { free(p); return false; }

    memcpy(&glyphW, p + 6, 2);
    memcpy(&glyphH, p + 8, 2);
    memcpy(&count, p + 12, 4);
    memcpy(&dataOff, p + 16, 4);
    memcpy(&asciiOff, p + 20, 4);
    memcpy(&asciiCount, p + 24, 4);
    memcpy(&asciiW, p + 28, 2);

    glyphStride = (glyphW + 7) / 8;
    asciiStride = (asciiW + 7) / 8;
    glyphBytes  = (uint32_t)glyphStride * glyphH;
    asciiBytes  = (uint32_t)asciiStride * glyphH;

    bool valid = glyphW && glyphH && asciiW && count &&
                 dataOff >= 32 && asciiOff >= dataOff &&
                 (uint64_t)dataOff + (uint64_t)count * glyphBytes <= n &&
                 (uint64_t)asciiOff + (uint64_t)asciiCount * asciiBytes <= n;
    if (!valid) { free(p); return false; }

    buf = p;
    bufSize = n;
    ok = true;
    return true;
  }

  void unload() {
    if (buf) free(buf);
    buf = nullptr;
    bufSize = 0;
    ok = false;
  }

  // 按 Unicode 二分查找字形序号，未收录返回 -1
  int32_t glyphIndex(uint32_t uni) const {
    if (!ok) return -1;
    int32_t lo = 0, hi = (int32_t)count - 1;
    while (lo <= hi) {
      int32_t mid = (lo + hi) >> 1;
      uint32_t u = 0;
      memcpy(&u, buf + 32 + (size_t)mid * 8, 4);
      if (u == uni) return mid;
      if (u < uni) lo = mid + 1; else hi = mid - 1;
    }
    return -1;
  }

  const uint8_t* glyphData(int32_t idx) const {
    return buf + dataOff + (size_t)idx * glyphBytes;
  }

  const uint8_t* asciiData(uint8_t ch) const {
    int32_t i = (int32_t)ch - 0x20;
    if (i < 0 || (uint32_t)i >= asciiCount) i = '?' - 0x20;
    return buf + asciiOff + (size_t)i * asciiBytes;
  }
};

// 从 UTF-8 串中取出下一个码点，i 自动前移
inline uint32_t utf8Next(const String& s, uint16_t& i) {
  if (i >= s.length()) return 0;
  uint8_t c = (uint8_t)s[i++];
  if (c < 0x80) return c;

  uint8_t need = 0;
  uint32_t cp = 0;
  if ((c & 0xE0) == 0xC0) { need = 1; cp = c & 0x1F; }
  else if ((c & 0xF0) == 0xE0) { need = 2; cp = c & 0x0F; }
  else if ((c & 0xF8) == 0xF0) { need = 3; cp = c & 0x07; }
  else return '?';

  for (uint8_t k = 0; k < need; k++) {
    if (i >= s.length()) return '?';
    uint8_t cc = (uint8_t)s[i++];
    if ((cc & 0xC0) != 0x80) return '?';
    cp = (cp << 6) | (cc & 0x3F);
  }
  return cp;
}
