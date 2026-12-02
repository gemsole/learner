#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
生成 ESP32 点阵中文字库（16x16 / 24x24）
用法: python gen_font.py [输出目录] [ttf路径]
输出: font16.bin  font24.bin

文件结构（小端）:
  0   uint32 magic  = 0x544E4F46 ('FONT')
  4   uint16 version = 1
  6   uint16 glyphW      汉字/全角字形宽度
  8   uint16 glyphH      字形高度
  10  uint16 reserved
  12  uint32 count       索引条目数
  16  uint32 dataOffset  字形位图区起始
  20  uint32 asciiOffset ASCII 位图区起始
  24  uint32 asciiCount  95 (0x20~0x7E)
  28  uint16 asciiW      ASCII 字形宽度(半角)
  30  uint16 reserved
  32  index  count * 8   { uint32 unicode; uint32 idx } 按 unicode 升序
      glyphs count * glyphBytes  (行优先, 每行高位在左)
      ascii  95 * asciiBytes
"""
import os
import struct
import sys

from PIL import Image, ImageDraw, ImageFont

MAGIC = 0x544E4F46
VERSION = 1
THRESHOLD = 110


def gb2312_chars():
    seen, chars = set(), []
    for zone in range(1, 95):
        for pos in range(1, 95):
            raw = bytes([0xA0 + zone, 0xA0 + pos])
            try:
                ch = raw.decode("gb2312")
            except UnicodeDecodeError:
                continue
            if ch not in seen:
                seen.add(ch)
                chars.append(ch)
    return chars


def render_glyph(ch, font, width, height):
    img = Image.new("L", (width, height), 0)
    draw = ImageDraw.Draw(img)
    left, top, right, bottom = draw.textbbox((0, 0), ch, font=font)
    gw, gh = right - left, bottom - top
    x = (width - gw) // 2 - left
    y = (height - gh) // 2 - top
    draw.text((x, y), ch, font=font, fill=255)
    return img


def pack_glyph(img, width, height):
    stride = (width + 7) // 8
    out = bytearray(stride * height)
    px = img.load()
    for y in range(height):
        for x in range(width):
            if px[x, y] >= THRESHOLD:
                out[y * stride + x // 8] |= 0x80 >> (x % 8)
    return bytes(out)


def build(size, ttf_path, out_path):
    font = ImageFont.truetype(ttf_path, size - 2)
    ascii_w = size // 2

    chars = gb2312_chars()
    entries = sorted((ord(c), i) for i, c in enumerate(chars))
    order = [c for _, i in entries for c in [chars[i]]]
    unicodes = [u for u, _ in entries]

    glyph_bytes = ((size + 7) // 8) * size
    ascii_bytes = ((ascii_w + 7) // 8) * size

    blobs = [pack_glyph(render_glyph(c, font, size, size), size, size) for c in order]
    ascii_blobs = []
    for code in range(0x20, 0x7F):
        img = render_glyph(chr(code), font, ascii_w, size)
        ascii_blobs.append(pack_glyph(img, ascii_w, size))

    header_len = 32
    index_len = len(order) * 8
    data_offset = header_len + index_len
    ascii_offset = data_offset + len(order) * glyph_bytes

    with open(out_path, "wb") as f:
        f.write(struct.pack("<IHHHHIIIIHH", MAGIC, VERSION, size, size, 0,
                            len(order), data_offset, ascii_offset, len(ascii_blobs),
                            ascii_w, 0))
        for idx, uni in enumerate(unicodes):
            f.write(struct.pack("<II", uni, idx))
        for blob in blobs:
            assert len(blob) == glyph_bytes
            f.write(blob)
        for blob in ascii_blobs:
            assert len(blob) == ascii_bytes
            f.write(blob)

    return len(order), glyph_bytes, ascii_bytes, os.path.getsize(out_path)


def preview(ttf_path, out_png):
    """渲染预览条，便于目视检查点阵质量"""
    text = "欢迎使用 ESP32 显示屏 ABC123"
    cell = 24
    width = cell * len(text) + 16
    img = Image.new("RGB", (width, 48), (10, 15, 20))
    draw = ImageDraw.Draw(img)
    font = ImageFont.truetype(ttf_path, cell - 2)
    draw.text((8, 8), text, font=font, fill=(34, 211, 238))
    img.save(out_png)


def main():
    out_dir = sys.argv[1] if len(sys.argv) > 1 else "."
    ttf = sys.argv[2] if len(sys.argv) > 2 else r"C:\Windows\Fonts\simhei.ttf"
    os.makedirs(out_dir, exist_ok=True)
    for size in (16, 24):
        path = os.path.join(out_dir, "font%d.bin" % size)
        count, gb, ab, total = build(size, ttf, path)
        print("font%d.bin: glyphs=%d glyphBytes=%d asciiBytes=%d total=%.1fKB"
              % (size, count, gb, ab, total / 1024))
    preview(ttf, os.path.join(out_dir, "preview.png"))


if __name__ == "__main__":
    main()
