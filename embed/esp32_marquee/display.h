#pragma once
#include "config.h"
#include <TFT_eSPI.h>
#include "font.h"

// 单行文字轮播渲染：内容超屏宽自动右->左滚动，整帧在内存合成分块推送
class Marquee {
public:
  TFT_eSPI tft;

  Marquee() : _band(&tft) {}

  bool begin(const String& text, uint8_t sizePx, uint16_t fg, uint16_t bg, uint8_t speed) {
    tft.init();
    tft.setRotation(SCREEN_ROTATION);
    tft.invertDisplay(SCREEN_INVERT ? true : false);
    tft.fillScreen(bg);

    _fg = fg;
    _bg = bg;
    _speed = speed;
    _text = text;

    if (!selectFont(sizePx)) return false;

    _textW = measure(_text);
    _offset = 0;
    _dirty = true;
    _lastFrame = millis();
    renderFrame();
    return true;
  }

  bool fontReady() const { return _fontOk; }

  void setText(const String& t) {
    if (t == _text) return;
    _text = t;
    if (_fontOk) _textW = measure(_text);
    _offset = 0;
    _dirty = true;
    if (_fontOk) { renderFrame(); _dirty = false; }
  }

  void setStyle(uint8_t sizePx, uint16_t fg, uint16_t bg, uint8_t speed) {
    bool sizeChanged = (sizePx != _sizePx);
    bool bgChanged = (bg != _bg);

    _fg = fg;
    _bg = bg;
    _speed = speed;
    if (bgChanged) tft.fillScreen(_bg);

    if (sizeChanged) {
      if (selectFont(sizePx) && _fontOk) _textW = measure(_text);
      _offset = 0;
    }
    _dirty = true;
    if (_fontOk) { renderFrame(); _dirty = false; }
  }

  void tick(uint32_t now) {
    if (!_fontOk) return;
    if (now - _lastFrame < FRAME_INTERVAL_MS) return;
    uint32_t dt = now - _lastFrame;
    _lastFrame = now;

    if (_textW <= SCREEN_W) {
      if (!_dirty) return;
      renderFrame();
      _dirty = false;
      return;
    }

    int prev = (int)_offset;
    _travel = (float)(_textW + SCROLL_GAP);
    _offset += (float)_speed * (float)dt / 1000.0f;
    while (_offset >= _travel) _offset -= _travel;

    if (_dirty || (int)_offset != prev) {
      renderFrame();
      _dirty = false;
    }
  }

private:
  TFT_eSprite _band;
  FontData    _font;
  String      _text;

  uint16_t _fg = TFT_WHITE;
  uint16_t _bg = TFT_BLACK;
  uint8_t  _speed = 40;
  uint8_t  _sizePx = 0;

  int      _textW = 0;
  float    _offset = 0;
  float    _travel = 1;
  bool     _dirty = true;
  bool     _fontOk = false;
  int      _bandH = 32;
  int      _bandY = 64;
  uint32_t _lastFrame = 0;

  bool selectFont(uint8_t sizePx) {
    if (sizePx != 16) sizePx = 24;
    _sizePx = sizePx;

    char path[16];
    snprintf(path, sizeof(path), "/font%d.bin", sizePx);
    _fontOk = _font.load(path);
    if (!_fontOk) {
      _sizePx = 0;   // 允许下次请求重试加载
      showFontError();
      return false;
    }

    _bandH = _font.glyphH + 8;
    _bandY = (SCREEN_H - _bandH) / 2;
    if (_band.created()) _band.deleteSprite();
    _band.setColorDepth(16);
    if (!_band.createSprite(SCREEN_W, _bandH)) {
      _fontOk = false;
      showFontError();
      return false;
    }
    return true;
  }

  int measure(const String& s) {
    if (!_fontOk) return 0;
    int total = 0;
    uint16_t i = 0;
    while (i < s.length()) {
      uint32_t uni = utf8Next(s, i);
      total += (uni < 0x80) ? _font.asciiW : _font.glyphW;
    }
    return total;
  }

  void renderFrame() {
    if (!_fontOk) return;
    _band.fillSprite(_bg);
    int x = (_textW <= SCREEN_W) ? (SCREEN_W - _textW) / 2
                                 : SCREEN_W - (int)_offset;
    drawText(x);
    _band.pushSprite(0, _bandY);
  }

  void drawText(int x) {
    int pen = x;
    int y = (_bandH - _font.glyphH) / 2;
    uint16_t i = 0;

    while (i < _text.length() && pen < SCREEN_W) {
      uint32_t uni = utf8Next(_text, i);
      if (uni == 0) break;

      const uint8_t* g;
      int w, stride;
      if (uni < 0x80) {
        if (uni < 0x20) { pen += _font.asciiW; continue; }
        g = _font.asciiData((uint8_t)uni);
        w = _font.asciiW;
        stride = _font.asciiStride;
      } else {
        int32_t idx = _font.glyphIndex(uni);
        if (idx < 0) {
          g = _font.asciiData('?');
          w = _font.asciiW;
          stride = _font.asciiStride;
        } else {
          g = _font.glyphData(idx);
          w = _font.glyphW;
          stride = _font.glyphStride;
        }
      }

      if (pen + w > 0) blit(pen, y, g, w, _font.glyphH, stride);
      pen += w;
    }
  }

  void blit(int x, int y, const uint8_t* g, int w, int h, int stride) {
    for (int row = 0; row < h; row++) {
      const uint8_t* line = g + row * stride;
      int py = y + row;
      for (int col = 0; col < w; col++) {
        if ((line[col >> 3] & (0x80 >> (col & 7))) == 0) continue;
        int px = x + col;
        if (px < 0 || px >= SCREEN_W) continue;
        _band.drawPixel(px, py, _fg);
      }
    }
  }

  void showFontError() {
    tft.fillScreen(TFT_BLACK);
    tft.setTextColor(TFT_RED, TFT_BLACK);
    tft.setTextDatum(TL_DATUM);
    tft.drawString("FONT NOT FOUND", 6, 60, 2);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.drawString("upload /data", 6, 84, 2);
    tft.drawString("dir to LittleFS", 6, 104, 2);
  }
};
