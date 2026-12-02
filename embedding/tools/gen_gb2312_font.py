# -*- coding: utf-8 -*-
"""
生成 GB2312 全量 32x32 1bit 点阵字库（+ ASCII 半角），输出 include/cn_font_gb2312.h

用法:
    python tools/gen_gb2312_font.py

覆盖范围:
    - GB2312 全部 7445 个字符（6763 汉字 + 682 符号/标点/全角字符）
    - ASCII 0x20~0x7E 半角字符

输出结构:
    CN_UNI[]        升序 Unicode 码点表，二分查找用
    CN_BITS[]       与 CN_UNI 同序的字模，每字 32x32 = 128 字节，MSB 在左
    ASCII_BITS[]    95 个半角字模，每字 ASCII_W x 32 字节
"""
import os, sys, time
from PIL import Image, ImageDraw, ImageFont

SIZE = 32
BASELINE = 40
FONT_MAIN = "C:/Windows/Fonts/simhei.ttf"
FONT_FALLBACK = "C:/Windows/Fonts/simsun.ttc"
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
OUT_FILE = os.path.join(ROOT, "include", "cn_font_gb2312.h")

ASCII_FIRST, ASCII_LAST = 0x20, 0x7E


def gb2312_chars():
    out = []
    for hi in range(0xA1, 0xF8):
        for lo in range(0xA1, 0xFF):
            try:
                ch = bytes([hi, lo]).decode("gb2312")
            except UnicodeDecodeError:
                continue
            out.append(ch)
    return out


def render_glyph(font, ch, cell_w, baseline, crop_top):
    """按共同基线渲染，水平居中放进 cell_w x SIZE 的格子"""
    pad = cell_w * 2
    img = Image.new("L", (pad, SIZE * 2), 0)
    ImageDraw.Draw(img).text((pad // 2, baseline), ch, font=font, fill=255, anchor="ls")
    bbox = img.getbbox()
    gw = bbox[2] - bbox[0] if bbox else 0
    if bbox:
        dx = bbox[0] - (cell_w - gw) // 2
    else:
        dx = pad // 2
    out = Image.new("L", (cell_w, SIZE), 0)
    out.paste(img.crop((dx, crop_top, dx + cell_w, crop_top + SIZE)), (0, 0))
    return out


def to_bytes(img):
    w, h = img.size
    px = img.load()
    res = bytearray()
    for y in range(h):
        for bx in range(0, w, 8):
            b = 0
            for i in range(8):
                if bx + i < w and px[bx + i, y] > 127:
                    b |= 0x80 >> i
            res.append(b)
    return bytes(res)


def main():
    t0 = time.time()
    chars = gb2312_chars()
    print("gb2312 chars:", len(chars))
    probe_img = Image.new("L", (SIZE * 4, SIZE * 3), 0)
    d = ImageDraw.Draw(probe_img)

    def spread(font):
        top, bottom = 999, -1
        for ch in chars:
            bb = d.textbbox((64, BASELINE), ch, font=font, anchor="ls")
            if bb[2] > bb[0]:
                top = min(top, bb[1])
                bottom = max(bottom, bb[3])
        return top, bottom

    # 1) 选一个能完整放进 32 行的字号（从大到小试）
    render_size, top, bottom = SIZE, 0, 0
    for s in range(SIZE, 20, -1):
        f = ImageFont.truetype(FONT_MAIN, s)
        t, b = spread(f)
        if b - t + 1 <= SIZE:
            render_size, top, bottom = s, t, b
            break
    print("render size:", render_size, "glyph rows:", top, "..", bottom)

    font = ImageFont.truetype(FONT_MAIN, render_size)
    font_fb = ImageFont.truetype(FONT_FALLBACK, render_size)
    crop_top = top - (SIZE - (bottom - top + 1)) // 2
    print("crop_top:", crop_top, "rows", crop_top, "..", crop_top + SIZE - 1)

    # 2) ASCII 半角宽度
    max_w = 0
    for cp in range(ASCII_FIRST, ASCII_LAST + 1):
        bb = d.textbbox((64, BASELINE), chr(cp), font=font, anchor="ls")
        max_w = max(max_w, bb[2] - bb[0])
    ascii_w = max(12, min(24, max_w + 2))
    print("ascii max width:", max_w, "-> cell", ascii_w)

    # 3) .notdef 判定：用私用区码点渲染，得到字体缺失字形
    notdef = to_bytes(render_glyph(font, "\uE7FF", SIZE, BASELINE, crop_top))

    # 4) 逐个渲染
    items = []
    fallback_used = []
    for ch in chars:
        bits = to_bytes(render_glyph(font, ch, SIZE, BASELINE, crop_top))
        if bits == notdef:
            bits = to_bytes(render_glyph(font_fb, ch, SIZE, BASELINE, crop_top))
            fallback_used.append(ch)
        items.append((ord(ch), bits))
    items.sort(key=lambda x: x[0])

    ascii_items = []
    for cp in range(ASCII_FIRST, ASCII_LAST + 1):
        ascii_items.append(to_bytes(render_glyph(font, chr(cp), ascii_w, BASELINE, crop_top)))

    print("fallback glyphs:", len(fallback_used), "".join(fallback_used[:40]))
    glyph_bytes = SIZE // 8 * SIZE
    print("glyphs:", len(items), "bytes:", len(items) * glyph_bytes)

    # 5) 写头文件
    os.makedirs(os.path.dirname(OUT_FILE), exist_ok=True)
    L = []
    A = L.append
    A("// 本文件由 tools/gen_gb2312_font.py 自动生成，请勿手工修改。")
    A("// 字体: 黑体 SimHei %dx%d, 1bit 点阵, 每行 %d 字节, MSB 在左, 1 = 笔画" % (SIZE, SIZE, SIZE // 8))
    A("// 覆盖: GB2312 全部 %d 个字符 + ASCII 0x20~0x7E" % len(items))
    A("#pragma once")
    A("#include <stdint.h>")
    A("")
    A("#define CN_FONT_W %d" % SIZE)
    A("#define CN_FONT_H %d" % SIZE)
    A("#define CN_FONT_ROW_BYTES %d" % (SIZE // 8))
    A("#define CN_FONT_GLYPH_BYTES %d" % glyph_bytes)
    A("#define CN_GLYPH_COUNT %d" % len(items))
    A("#define ASCII_FIRST 0x%02X" % ASCII_FIRST)
    A("#define ASCII_LAST 0x%02X" % ASCII_LAST)
    A("#define ASCII_FONT_W %d" % ascii_w)
    A("#define ASCII_FONT_H %d" % SIZE)
    A("#define ASCII_ROW_BYTES %d" % (ascii_w // 8 if ascii_w % 8 == 0 else ascii_w // 8 + 1))
    A("#define ASCII_GLYPH_BYTES (ASCII_ROW_BYTES * ASCII_FONT_H)")
    A("")
    A("// 升序 Unicode 码点表，配合二分查找定位字模")
    A("static const uint16_t CN_UNI[CN_GLYPH_COUNT] = {")
    for i in range(0, len(items), 12):
        A("    " + ", ".join("0x%04X" % c for c, _ in items[i:i + 12]) + ",")
    A("};")
    A("")
    A("static const uint8_t CN_BITS[CN_GLYPH_COUNT * CN_FONT_GLYPH_BYTES] = {")
    for cp, bits in items:
        A("0x" + ",0x".join("%02X" % b for b in bits) + ",")
    A("};")
    A("")
    A("// ASCII 0x20~0x7E，宽度 ASCII_FONT_W")
    A("static const uint8_t ASCII_BITS[(ASCII_LAST - ASCII_FIRST + 1) * ASCII_GLYPH_BYTES] = {")
    for bits in ascii_items:
        A("0x" + ",0x".join("%02X" % b for b in bits) + ",")
    A("};")
    A("")
    with open(OUT_FILE, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(L))
    print("written:", OUT_FILE, os.path.getsize(OUT_FILE), "bytes", "%.1fs" % (time.time() - t0))

    # 6) 反向校验：从写好的头文件解析并渲染
    txt = open(OUT_FILE, encoding="utf-8").read()
    body = txt.split("CN_BITS[CN_GLYPH_COUNT * CN_FONT_GLYPH_BYTES] = {")[1].split("};")[0]
    vals = [int(v, 16) for v in body.replace("\n", "").split(",") if v.strip()]
    assert len(vals) == len(items) * glyph_bytes, (len(vals), len(items))

    sample = "愿你鸿运当头，旗开得胜！520 红旗让理想飞扬 ABC"
    uni_index = {c: i for i, (c, _) in enumerate(items)}
    img = Image.new("RGB", (len(sample) * SIZE + 40, SIZE), (16, 4, 4))
    x = 0
    for ch in sample:
        cp = ord(ch)
        if ASCII_FIRST <= cp <= ASCII_LAST:
            continue
        gi = uni_index.get(cp)
        if gi is None:
            continue
        for y in range(SIZE):
            t = y / (SIZE - 1)
            col = (255, int(243 - 153 * t), int(176 - 136 * t))
            for bx in range(SIZE):
                if vals[gi * glyph_bytes + y * 4 + bx // 8] & (0x80 >> (bx % 8)):
                    img.putpixel((x + bx, y), col)
        x += SIZE
    img = img.crop((0, 0, x, SIZE))
    img.save(os.path.join(ROOT, "tools", "verify_gb2312.png"))

    # 抽样若干随机汉字再单独出一张
    pick = "愿你鸿运当头旗开得胜红旗让理想飞扬恭喜发财新年快乐阖家幸福万事如意"
    img2 = Image.new("RGB", (len(pick) * SIZE, SIZE), (16, 4, 4))
    for i, ch in enumerate(pick):
        gi = uni_index.get(ord(ch))
        if gi is None:
            continue
        for y in range(SIZE):
            for bx in range(SIZE):
                if vals[gi * glyph_bytes + y * 4 + bx // 8] & (0x80 >> (bx % 8)):
                    img2.putpixel((i * SIZE + bx, y), (255, 220, 120))
    img2.save(os.path.join(ROOT, "tools", "verify_gb2312_sample.png"))
    print("verify images ok, %.1fs" % (time.time() - t0))


if __name__ == "__main__":
    main()
