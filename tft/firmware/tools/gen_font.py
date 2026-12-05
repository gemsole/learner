#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""生成 TFT 界面所需的 12x12 汉字点阵头文件。

只包含界面实际用到的汉字，体积约 300 字节，直接参与编译，不占文件系统。
用法：python tools/gen_font.py
"""

from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

# 界面用到的全部汉字（11 个）
CHARS = "青色点亮绿蓝灯熄灭次数"

CELL = 12
# 宋体在 12px 有内嵌点阵，小字号比雅黑清晰，优先使用
FONT_CANDIDATES = [
    r"C:\Windows\Fonts\simsun.ttc",
    r"C:\Windows\Fonts\simhei.ttf",
    r"C:\Windows\Fonts\msyh.ttc",
]


def pick_font():
    for path in FONT_CANDIDATES:
        if Path(path).exists():
            return path
    raise SystemExit("未找到可用中文字体，请修改 FONT_CANDIDATES")


def render(ch: str, font_path: str) -> Image.Image:
    # 宋体 12px 自带点阵笔画清晰，个别字体需要缩放兜底
    canvas = Image.new("L", (32, 32), 0)
    draw = ImageDraw.Draw(canvas)
    font = ImageFont.truetype(font_path, CELL)
    draw.text((4, 4), ch, font=font, fill=255)
    box = canvas.getbbox()
    if not box:
        return Image.new("1", (CELL, CELL), 0)
    glyph = canvas.crop(box)
    if glyph.width > CELL or glyph.height > CELL:
        scale = min(CELL / glyph.width, CELL / glyph.height)
        new_size = (max(1, round(glyph.width * scale)), max(1, round(glyph.height * scale)))
        glyph = glyph.resize(new_size, Image.LANCZOS)
    cell = Image.new("L", (CELL, CELL), 0)
    cell.paste(glyph, ((CELL - glyph.width) // 2, (CELL - glyph.height) // 2))
    # 二值化：阈值偏低，保证细笔画可见
    return cell.point(lambda p: 255 if p >= 100 else 0, mode="1")


def to_bytes(img: Image.Image):
    rows = []
    for y in range(CELL):
        row = 0
        for x in range(CELL):
            if img.getpixel((x, y)):
                row |= 1 << (CELL - 1 - x)
        rows.append((row >> 8) & 0xFF)
        rows.append(row & 0xFF)
    return rows


def main():
    font_path = pick_font()
    out = []
    out.append("#pragma once")
    out.append("// 由 tools/gen_font.py 自动生成，请勿手工修改")
    out.append("#include <stdint.h>")
    out.append("")
    out.append("#define CN_FONT_W 12")
    out.append("#define CN_FONT_H 12")
    out.append("")
    out.append("typedef struct {")
    out.append("  uint32_t cp;")
    out.append("  const uint8_t *bits;")
    out.append("} cn_glyph_t;")
    out.append("")

    entries = []
    for i, ch in enumerate(CHARS):
        data = to_bytes(render(ch, font_path))
        name = f"CN_GLYPH_{i}"
        out.append(f"// {ch}")
        out.append(f"static const uint8_t {name}[{len(data)}] = {{")
        out.append("  " + ", ".join(f"0x{b:02X}" for b in data) + ",")
        out.append("};")
        out.append("")
        entries.append((ord(ch), name, ch))

    out.append("static const cn_glyph_t CN_GLYPHS[] = {")
    for cp, name, ch in entries:
        out.append(f"  {{0x{cp:04X}, {name}}}, // {ch}")
    out.append("};")
    out.append("")
    out.append(f"#define CN_GLYPH_COUNT {len(entries)}")
    out.append("")

    target = Path(__file__).resolve().parent.parent / "src" / "cn_font.h"
    target.write_text("\n".join(out), encoding="utf-8")
    print(f"wrote {target} ({len(entries)} glyphs)")


if __name__ == "__main__":
    main()
