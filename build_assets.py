#!/usr/bin/env python3
"""
build_assets.py - Asset pipeline for AcillDemo2 (640x256 HiRes 4-Bitplane Edition)
Generates:
  - demo_assets.c / demo_assets.h:
      * 16-color undithered master palette:
        - color 0: Copper transparent/sky
        - colors 1..9: dedicated logo.png colors via FASTOCTREE + Dither.NONE
        - colors 10..15: gold, royal blue, bright cyan, purple, lavender, white
      * Scene 1: 24-frame 3D-extruded beveled "Acill Classics" logo (256x128, 4 planes + mask)
      * Scene 2: 24-frame 3D perspective-textured Cube (160x72, 4 planes + mask, 160x80 texture)
      * Scene 3: 24-frame 3D shaded logo-mapped Sphere (160x80, 4 planes + mask, 160x80 texture)
      * Scrolling perspective checkerboard floor (16 phases, 640x50, 1 bitplane)
      * Cel-animated Retro Hardware Parade sprites (C64, Atari ST, NES, SNES, Mega Drive)
        5 consoles x 4 frames, 64x24 (HiRes 2:1 pixel aspect), 4 bitplanes + mask
  - scroll_data.c / scroll_data.h (uppercase scrolltext.txt + 16x16 smoothed bitmap font)
  - mod_data.c / mod_data.h (funky.mod split into song data + Chip RAM sample data)
"""

import math
import os
from PIL import Image, ImageEnhance

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))

# HiRes Dimensions (640x256 display, 4 bitplanes = 16 colors)
LOGO_W, LOGO_H, LOGO_FRAMES, LOGO_PLANES = 256, 128, 24, 4
LOGO_ROW_BYTES = LOGO_W // 8  # 32

CUBE_W, CUBE_H, CUBE_FRAMES, CUBE_PLANES = 160, 72, 24, 4
CUBE_ROW_BYTES = CUBE_W // 8  # 20

SPHERE_W, SPHERE_H, SPHERE_FRAMES, SPHERE_PLANES = 160, 80, 24, 4
SPHERE_ROW_BYTES = SPHERE_W // 8  # 20

FLOOR_W, FLOOR_H, FLOOR_PHASES = 640, 50, 16
FLOOR_ROW_BYTES = FLOOR_W // 8  # 80

SPR_W, SPR_H, SPR_FRAMES, SPR_CONSOLES, SPR_PLANES = 64, 24, 4, 5, 4
SPR_ROW_BYTES = SPR_W // 8  # 8

# Palette entries 10..15: Shared arcade / vector / scroller colors
SHARED_EXTRA_RGB = [
    (0xFF, 0xDD, 0x22),  # 10: Gold / Yellow (SNES / 16-bit ring / scroller)
    (0x22, 0x66, 0xCC),  # 11: Royal Blue (SNES / stars)
    (0x44, 0xCC, 0xFF),  # 12: Bright Cyan (vector / stars / highlights)
    (0x77, 0x44, 0xAA),  # 13: SNES dark purple
    (0xBB, 0x88, 0xEE),  # 14: SNES light lavender
    (0xEE, 0xEE, 0xEE),  # 15: Crisp White (highlights / stars / scroller)
]

# Classic 8x8 ASCII 32..95 bitmap font
FONT_8X8 = {
    ' ': [0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00],
    '!': [0x18,0x18,0x18,0x18,0x18,0x00,0x18,0x00],
    '"': [0x66,0x66,0x66,0x00,0x00,0x00,0x00,0x00],
    '#': [0x66,0x66,0xFF,0x66,0xFF,0x66,0x66,0x00],
    '$': [0x18,0x3E,0x60,0x3C,0x06,0x7C,0x18,0x00],
    '%': [0x62,0x64,0x08,0x10,0x26,0x46,0x00,0x00],
    '&': [0x3C,0x66,0x3C,0x38,0x67,0x66,0x3F,0x00],
    "'": [0x18,0x18,0x30,0x00,0x00,0x00,0x00,0x00],
    '(': [0x0C,0x18,0x30,0x30,0x30,0x18,0x0C,0x00],
    ')': [0x30,0x18,0x0C,0x0C,0x0C,0x18,0x30,0x00],
    '*': [0x00,0x66,0x3C,0xFF,0x3C,0x66,0x00,0x00],
    '+': [0x00,0x18,0x18,0x7E,0x18,0x18,0x00,0x00],
    ',': [0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x30],
    '-': [0x00,0x00,0x00,0x7E,0x00,0x00,0x00,0x00],
    '.': [0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x00],
    '/': [0x06,0x0C,0x18,0x30,0x60,0xC0,0x80,0x00],
    '0': [0x3C,0x66,0x6E,0x76,0x66,0x66,0x3C,0x00],
    '1': [0x18,0x38,0x18,0x18,0x18,0x18,0x7E,0x00],
    '2': [0x3C,0x66,0x06,0x1C,0x30,0x60,0x7E,0x00],
    '3': [0x3C,0x66,0x06,0x1C,0x06,0x66,0x3C,0x00],
    '4': [0x0C,0x1C,0x3C,0x6C,0x7E,0x0C,0x0C,0x00],
    '5': [0x7E,0x60,0x7C,0x06,0x06,0x66,0x3C,0x00],
    '6': [0x3C,0x60,0x60,0x7C,0x66,0x66,0x3C,0x00],
    '7': [0x7E,0x06,0x0C,0x18,0x30,0x30,0x30,0x00],
    '8': [0x3C,0x66,0x66,0x3C,0x66,0x66,0x3C,0x00],
    '9': [0x3C,0x66,0x66,0x3E,0x06,0x06,0x3C,0x00],
    ':': [0x00,0x18,0x18,0x00,0x18,0x18,0x00,0x00],
    ';': [0x00,0x18,0x18,0x00,0x18,0x18,0x30,0x00],
    '<': [0x0C,0x18,0x30,0x60,0x30,0x18,0x0C,0x00],
    '=': [0x00,0x00,0x7E,0x00,0x7E,0x00,0x00,0x00],
    '>': [0x30,0x18,0x0C,0x06,0x0C,0x18,0x30,0x00],
    '?': [0x3C,0x66,0x06,0x1C,0x18,0x00,0x18,0x00],
    '@': [0x3C,0x66,0x6E,0x6E,0x60,0x62,0x3C,0x00],
    'A': [0x3C,0x66,0x66,0x7E,0x66,0x66,0x66,0x00],
    'B': [0x7C,0x66,0x66,0x7C,0x66,0x66,0x7C,0x00],
    'C': [0x3C,0x66,0x60,0x60,0x60,0x66,0x3C,0x00],
    'D': [0x78,0x6C,0x66,0x66,0x66,0x6C,0x78,0x00],
    'E': [0x7E,0x60,0x60,0x78,0x60,0x60,0x7E,0x00],
    'F': [0x7E,0x60,0x60,0x78,0x60,0x60,0x60,0x00],
    'G': [0x3C,0x66,0x60,0x6E,0x66,0x66,0x3E,0x00],
    'H': [0x66,0x66,0x66,0x7E,0x66,0x66,0x66,0x00],
    'I': [0x3C,0x18,0x18,0x18,0x18,0x18,0x3C,0x00],
    'J': [0x1E,0x0C,0x0C,0x0C,0x6C,0x6C,0x38,0x00],
    'K': [0x66,0x6C,0x78,0x70,0x78,0x6C,0x66,0x00],
    'L': [0x60,0x60,0x60,0x60,0x60,0x60,0x7E,0x00],
    'M': [0x63,0x77,0x7F,0x6B,0x63,0x63,0x63,0x00],
    'N': [0x66,0x76,0x7E,0x7E,0x6E,0x66,0x66,0x00],
    'O': [0x3C,0x66,0x66,0x66,0x66,0x66,0x3C,0x00],
    'P': [0x7C,0x66,0x66,0x7C,0x60,0x60,0x60,0x00],
    'Q': [0x3C,0x66,0x66,0x66,0x6A,0x6C,0x36,0x00],
    'R': [0x7C,0x66,0x66,0x7C,0x6C,0x66,0x66,0x00],
    'S': [0x3C,0x66,0x60,0x3C,0x06,0x66,0x3C,0x00],
    'T': [0x7E,0x18,0x18,0x18,0x18,0x18,0x18,0x00],
    'U': [0x66,0x66,0x66,0x66,0x66,0x66,0x3C,0x00],
    'V': [0x66,0x66,0x66,0x66,0x66,0x3C,0x18,0x00],
    'W': [0x63,0x63,0x63,0x6B,0x7F,0x77,0x63,0x00],
    'X': [0x66,0x66,0x3C,0x18,0x3C,0x66,0x66,0x00],
    'Y': [0x66,0x66,0x66,0x3C,0x18,0x18,0x18,0x00],
    'Z': [0x7E,0x06,0x0C,0x18,0x30,0x60,0x7E,0x00],
    '[': [0x3C,0x30,0x30,0x30,0x30,0x30,0x3C,0x00],
    '\\':[0xC0,0x60,0x30,0x18,0x0C,0x06,0x02,0x00],
    ']': [0x3C,0x0C,0x0C,0x0C,0x0C,0x0C,0x3C,0x00],
    '^': [0x18,0x3C,0x66,0x00,0x00,0x00,0x00,0x00],
    '_': [0x00,0x00,0x00,0x00,0x00,0x00,0xFF,0x00],
}


def scale2x_char(rows_8x8):
    def get(x, y):
        if x < 0 or x >= 8 or y < 0 or y >= 8:
            return 0
        return 1 if (rows_8x8[y] & (0x80 >> x)) else 0

    out = [[0] * 16 for _ in range(16)]
    for y in range(8):
        for x in range(8):
            p = get(x, y)
            a = get(x, y - 1)
            b = get(x + 1, y)
            c = get(x - 1, y)
            d = get(x, y + 1)
            e0, e1, e2, e3 = p, p, p, p
            if c == a and c != d and a != b:
                e0 = a
            if a == b and a != c and b != d:
                e1 = b
            if d == c and d != b and c != a:
                e2 = c
            if b == d and b != a and d != c:
                e3 = d
            out[y * 2][x * 2] = e0
            out[y * 2][x * 2 + 1] = e1
            out[y * 2 + 1][x * 2] = e2
            out[y * 2 + 1][x * 2 + 1] = e3

    words = []
    for y in range(16):
        w = 0
        for x in range(16):
            if out[y][x]:
                w |= (1 << (15 - x))
        words.append(w)
    return words


def format_c_bytes(data, per_line=16):
    lines = []
    for i in range(0, len(data), per_line):
        chunk = data[i:i + per_line]
        lines.append("    " + ", ".join(f"0x{b:02X}" for b in chunk))
    return ",\n".join(lines)


def rgb_to_amiga12(r, g, b):
    return ((r >> 4) << 8) | ((g >> 4) << 4) | (b >> 4)


def nearest_pal_idx(r, g, b, pal_rgb, start_idx=1):
    best_idx = start_idx
    best_dist = 1e9
    for i, (pr, pg, pb) in enumerate(pal_rgb):
        dr = r - pr
        dg = g - pg
        db = b - pb
        d = dr * dr + dg * dg + db * db
        if d < best_dist:
            best_dist = d
            best_idx = start_idx + i
    return best_idx


def encode_planar_frame(idx_grid, w, h, nplanes, include_mask=True):
    row_bytes = w // 8
    planes = [bytearray(row_bytes * h) for _ in range(nplanes)]
    mask = bytearray(row_bytes * h) if include_mask else None
    for y in range(h):
        row = idx_grid[y]
        for x in range(w):
            c = row[x]
            if c == 0:
                continue
            byte_idx = y * row_bytes + (x // 8)
            bit = 7 - (x % 8)
            if include_mask:
                mask[byte_idx] |= (1 << bit)
            for p in range(nplanes):
                if c & (1 << p):
                    planes[p][byte_idx] |= (1 << bit)
    out = bytearray()
    for p in range(nplanes):
        out.extend(planes[p])
    return out, mask


def load_logo_and_palette():
    im = Image.open(os.path.join(SCRIPT_DIR, "logo.png")).convert("RGBA")

    # 1. Trim transparent outer margins using im.getbbox()
    bbox = im.getbbox()
    if bbox:
        im = im.crop(bbox)

    # Preserve 1:1 square aspect ratio
    w, h = im.size
    if w != h:
        side = max(w, h)
        sq = Image.new("RGBA", (side, side), (0, 0, 0, 0))
        sq.paste(im, ((side - w) // 2, (side - h) // 2))
        im = sq

    # Slight contrast and sharpness enhancement before downscaling
    r, g, b, a = im.split()
    rgb = Image.merge("RGB", (r, g, b))
    rgb = ImageEnhance.Contrast(rgb).enhance(1.12)
    rgb = ImageEnhance.Sharpness(rgb).enhance(1.25)
    im_enh = Image.merge("RGBA", (*rgb.split(), a))

    # Resize to 256x128 for 2:1 HiRes aspect ratio (appears square on screen)
    im_256 = im_enh.resize((LOGO_W, LOGO_H), Image.LANCZOS)
    sr, sg, sb, sa = im_256.split()
    sa_bin = sa.point(lambda p: 255 if p >= 128 else 0)
    srgb = Image.merge("RGB", (sr, sg, sb))

    # Quantize to 9 dedicated logo colors (entries 1..9 in 16-color palette)
    q256 = srgb.quantize(colors=9, method=Image.FASTOCTREE, dither=Image.Dither.NONE)
    raw_pal = q256.getpalette()[:9 * 3]
    logo_colors_9 = [(raw_pal[i * 3], raw_pal[i * 3 + 1], raw_pal[i * 3 + 2]) for i in range(9)]
    logo_colors_9.sort(key=lambda c: 0.299 * c[0] + 0.587 * c[1] + 0.114 * c[2])

    pal_img = Image.new("P", (1, 1))
    flat_pal = []
    for cr, cg, cb in logo_colors_9:
        flat_pal.extend([cr, cg, cb])
    flat_pal.extend([0] * (256 * 3 - len(flat_pal)))
    pal_img.putpalette(flat_pal)

    q256_rgb = srgb.quantize(palette=pal_img, dither=Image.Dither.NONE).convert("RGB")
    im_256 = Image.merge("RGBA", (*q256_rgb.split(), sa_bin))

    # Resize to 160x80 for 3D cube and 3D sphere textures (appears square on screen)
    im_160_raw = im_enh.resize((160, 80), Image.LANCZOS)
    r160, g160, b160, a160 = im_160_raw.split()
    a160_bin = a160.point(lambda p: 255 if p >= 128 else 0)
    rgb160 = Image.merge("RGB", (r160, g160, b160))
    q160_rgb = rgb160.quantize(palette=pal_img, dither=Image.Dither.NONE).convert("RGB")
    im_160 = Image.merge("RGBA", (*q160_rgb.split(), a160_bin))

    # Master 16-color palette (4 bitplanes):
    # 0: transparent / copper background
    # 1..9: dedicated logo colors
    # 10..15: shared extra colors (scroller, floor, stars, consoles)
    master_rgb = [(0, 0, 0)] + logo_colors_9 + SHARED_EXTRA_RGB
    master_amiga = [rgb_to_amiga12(cr, cg, cb) for (cr, cg, cb) in master_rgb]
    return im_256, im_160, logo_colors_9, master_amiga


def build_extruded_logo(im_logo, logo_colors_9):
    """Scene 1: 24-frame 3D-extruded beveled 'Acill Classics' logo (256x128, 4 planes + mask)."""
    canvas = im_logo if im_logo.size == (LOGO_W, LOGO_H) else im_logo.resize((LOGO_W, LOGO_H), Image.LANCZOS)
    px = canvas.load()

    pal_cache = {}
    def get_idx(r, g, b):
        k = (r, g, b)
        if k not in pal_cache:
            pal_cache[k] = nearest_pal_idx(r, g, b, logo_colors_9, 1)
        return pal_cache[k]

    # Pre-extract active pixels & compute bevel shading
    active_pixels = []
    for y in range(LOGO_H):
        for x in range(LOGO_W):
            r, g, b, a = px[x, y]
            if a <= 128:
                continue
            tl_empty = (x == 0 or px[x - 1, y][3] <= 128 or y == 0 or px[x, y - 1][3] <= 128)
            br_empty = (x == LOGO_W - 1 or px[x + 1, y][3] <= 128 or y == LOGO_H - 1 or px[x, y + 1][3] <= 128)
            if tl_empty and not br_empty:
                r = min(255, int(r * 1.25 + 40))
                g = min(255, int(g * 1.25 + 40))
                b = min(255, int(b * 1.25 + 40))
            elif br_empty and not tl_empty:
                r = int(r * 0.65)
                g = int(g * 0.65)
                b = int(b * 0.65)
            c_idx = get_idx(r, g, b)
            active_pixels.append((x, y, r, g, b, c_idx))

    cx = (LOGO_W - 1) / 2.0
    cy = (LOGO_H - 1) / 2.0
    all_frames = bytearray()
    all_masks = bytearray()

    for f in range(LOGO_FRAMES):
        theta = 0.52 * math.sin(2.0 * math.pi * f / LOGO_FRAMES)
        cos_t = math.cos(theta)
        sin_t = math.sin(theta)
        grid = [[0] * LOGO_W for _ in range(LOGO_H)]

        for layer in range(6, -1, -1):
            z_off = layer * 1.15
            shade = 1.0 if layer == 0 else (0.38 + 0.05 * (6 - layer))
            for sx, sy, r, g, b, c_idx in active_pixels:
                xn = (sx - cx)
                yn = (sy - cy)
                # 2x horizontal scaling for HiRes aspect
                x3 = xn * cos_t + z_off * sin_t * 2.0
                z3 = -(xn * 0.5) * sin_t + z_off * cos_t
                persp = 180.0 / (180.0 + z3)
                dx = int(round(x3 * persp + cx))
                dy = int(round(yn * persp + cy))
                if 0 <= dx < LOGO_W and 0 <= dy < LOGO_H:
                    if layer == 0:
                        grid[dy][dx] = c_idx
                    else:
                        sr = int(r * shade)
                        sg = int(g * shade)
                        sb = int(b * shade)
                        grid[dy][dx] = get_idx(sr, sg, sb)

        f_bytes, m_bytes = encode_planar_frame(grid, LOGO_W, LOGO_H, LOGO_PLANES, True)
        all_frames.extend(f_bytes)
        all_masks.extend(m_bytes)

    return all_frames, all_masks


def build_textured_cube(im_logo, logo_colors_9):
    """Scene 2: 24-frame rotating 3D perspective-textured Cube (160x72, 4 planes + mask, 160x80 texture)."""
    tex_w, tex_h = 160, 80
    im_s = im_logo if im_logo.size == (tex_w, tex_h) else im_logo.resize((tex_w, tex_h), Image.LANCZOS)
    tex_img = Image.new("RGBA", (tex_w, tex_h), (20, 32, 72, 255))
    tex_img.paste(im_s, (0, 0), im_s)
    tpx = tex_img.load()

    tex_rgb = [[tpx[x, y][:3] for x in range(tex_w)] for y in range(tex_h)]
    for x in range(tex_w):
        tex_rgb[0][x] = (17, 17, 34)
        tex_rgb[tex_h - 1][x] = (17, 17, 34)
        tex_rgb[1][x] = (68, 204, 255)
        tex_rgb[tex_h - 2][x] = (68, 204, 255)
    for y in range(tex_h):
        tex_rgb[y][0] = (17, 17, 34)
        tex_rgb[y][tex_w - 1] = (17, 17, 34)
        tex_rgb[y][1] = (68, 204, 255)
        tex_rgb[y][tex_w - 2] = (68, 204, 255)

    verts = [
        (-1, -1, -1), ( 1, -1, -1), ( 1,  1, -1), (-1,  1, -1),
        (-1, -1,  1), ( 1, -1,  1), ( 1,  1,  1), (-1,  1,  1),
    ]
    faces = [
        (4, 5, 6, 7),  # front +Z
        (1, 0, 3, 2),  # back -Z
        (5, 1, 2, 6),  # right +X
        (0, 4, 7, 3),  # left -X
        (3, 2, 6, 7),  # top +Y
        (0, 1, 5, 4),  # bottom -Y
    ]

    cx = CUBE_W / 2.0
    cy = CUBE_H / 2.0
    cam_z = 4.2
    fov = 115.0

    pal_cache = {}
    def get_idx(r, g, b):
        k = (r, g, b)
        if k not in pal_cache:
            pal_cache[k] = nearest_pal_idx(r, g, b, logo_colors_9, 1)
        return pal_cache[k]

    all_frames = bytearray()
    all_masks = bytearray()

    for f in range(CUBE_FRAMES):
        ay = 2.0 * math.pi * f / CUBE_FRAMES
        ax = 0.42 * math.sin(2.0 * math.pi * f / CUBE_FRAMES) + 0.25
        cy_a, sy_a = math.cos(ay), math.sin(ay)
        cx_a, sx_a = math.cos(ax), math.sin(ax)

        rv = []
        for vx, vy, vz in verts:
            x1 = vx * cy_a + vz * sy_a
            z1 = -vx * sy_a + vz * cy_a
            y2 = vy * cx_a - z1 * sx_a
            z2 = vy * sx_a + z1 * cx_a
            rv.append((x1, y2, z2))

        grid = [[0] * CUBE_W for _ in range(CUBE_H)]
        zbuf = [[1e9] * CUBE_W for _ in range(CUBE_H)]

        for fi, (i0, i1, i2, i3) in enumerate(faces):
            p0, p1, p2, p3 = rv[i0], rv[i1], rv[i2], rv[i3]
            ux, uy, uz = p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]
            vx, vy, vz = p3[0] - p0[0], p3[1] - p0[1], p3[2] - p0[2]
            nx = uy * vz - uz * vy
            ny = uz * vx - ux * vz
            nz = ux * vy - uy * vx
            nlen = math.sqrt(nx * nx + ny * ny + nz * nz) + 1e-9
            nx, ny, nz = nx / nlen, ny / nlen, nz / nlen

            fcx = (p0[0] + p2[0]) * 0.5
            fcy = (p0[1] + p2[1]) * 0.5
            fcz = (p0[2] + p2[2]) * 0.5
            if nx * (-fcx) + ny * (-fcy) + nz * (-cam_z - fcz) <= 0:
                continue

            light = max(0.38, min(1.15, 0.55 + (-nx * 0.3 - ny * 0.4 - nz * 0.6) * 0.5))

            proj = []
            for px3, py3, pz3 in (p0, p1, p2, p3):
                zz = pz3 + cam_z
                sx = cx + (px3 * fov * 2.0) / zz  # 2x horizontal scale for HiRes
                sy = cy + (py3 * fov) / zz
                proj.append((sx, sy, 1.0 / zz))

            min_x = max(0, int(math.floor(min(p[0] for p in proj))))
            max_x = min(CUBE_W - 1, int(math.ceil(max(p[0] for p in proj))))
            min_y = max(0, int(math.floor(min(p[1] for p in proj))))
            max_y = min(CUBE_H - 1, int(math.ceil(max(p[1] for p in proj))))

            tris = [
                (proj[0], proj[1], proj[2], (0.0, 0.0), (1.0, 0.0), (1.0, 1.0)),
                (proj[0], proj[2], proj[3], (0.0, 0.0), (1.0, 1.0), (0.0, 1.0)),
            ]

            for (a, b, c, uva, uvb, uvc) in tris:
                ax2, ay2, azinv = a
                bx2, by2, bzinv = b
                cx2, cy2, czinv = c
                area = (bx2 - ax2) * (cy2 - ay2) - (by2 - ay2) * (cx2 - ax2)
                if abs(area) < 1e-4:
                    continue
                inv_area = 1.0 / area
                for py in range(min_y, max_y + 1):
                    pyf = py + 0.5
                    for px_pos in range(min_x, max_x + 1):
                        pxf = px_pos + 0.5
                        w0 = ((bx2 - pxf) * (cy2 - pyf) - (by2 - pyf) * (cx2 - pxf)) * inv_area
                        w1 = ((cx2 - pxf) * (ay2 - pyf) - (cy2 - pyf) * (ax2 - pxf)) * inv_area
                        w2 = 1.0 - w0 - w1
                        if area < 0:
                            w0, w1, w2 = -w0, -w1, -w2
                        if w0 >= -0.005 and w1 >= -0.005 and w2 >= -0.005:
                            zinv = w0 * azinv + w1 * bzinv + w2 * czinv
                            z = 1.0 / max(1e-5, zinv)
                            if z < zbuf[py][px_pos]:
                                zbuf[py][px_pos] = z
                                u = (w0 * uva[0] * azinv + w1 * uvb[0] * bzinv + w2 * uvc[0] * czinv) * z
                                v = (w0 * uva[1] * azinv + w1 * uvb[1] * bzinv + w2 * uvc[1] * czinv) * z
                                tx = max(0, min(tex_w - 1, int(u * (tex_w - 1))))
                                ty = max(0, min(tex_h - 1, int(v * (tex_h - 1))))
                                r, g, b_col = tex_rgb[ty][tx]
                                r = min(255, int(r * light))
                                g = min(255, int(g * light))
                                b_col = min(255, int(b_col * light))
                                grid[py][px_pos] = get_idx(r, g, b_col)

        f_bytes, m_bytes = encode_planar_frame(grid, CUBE_W, CUBE_H, CUBE_PLANES, True)
        all_frames.extend(f_bytes)
        all_masks.extend(m_bytes)

    return all_frames, all_masks


def build_shaded_sphere(im_logo, logo_colors_9):
    """Scene 3: 24-frame spinning 3D shaded Sphere/Ball mapped with 160x80 logo texture (160x80, 4 planes + mask)."""
    tex_w, tex_h = 160, 80
    im_s = im_logo if im_logo.size == (tex_w, tex_h) else im_logo.resize((tex_w, tex_h), Image.LANCZOS)

    tex_img = Image.new("RGBA", (tex_w, tex_h), (28, 44, 96, 255))
    tpx = tex_img.load()
    for y in range(tex_h):
        for x in range(tex_w):
            if y < 6 or y >= tex_h - 6:
                tpx[x, y] = (240, 200, 40, 255)
            elif ((x // 32) + (y // 8)) & 1:
                tpx[x, y] = (34, 58, 120, 255)
    tex_img.paste(im_s, (0, 0), im_s)
    tpx = tex_img.load()

    cx = (SPHERE_W - 1) / 2.0
    cy = (SPHERE_H - 1) / 2.0
    radius = 37.5
    lx, ly, lz = -0.42, -0.48, 0.77

    pal_cache = {}
    def get_idx(r, g, b):
        k = (r, g, b)
        if k not in pal_cache:
            pal_cache[k] = nearest_pal_idx(r, g, b, logo_colors_9, 1)
        return pal_cache[k]

    all_frames = bytearray()
    all_masks = bytearray()

    for f in range(SPHERE_FRAMES):
        ay = 2.0 * math.pi * f / SPHERE_FRAMES
        tilt = 0.22
        ct, st = math.cos(tilt), math.sin(tilt)
        grid = [[0] * SPHERE_W for _ in range(SPHERE_H)]

        for y in range(SPHERE_H):
            ny_s = (y - cy) / radius
            for x in range(SPHERE_W):
                # 2x horizontal radius for HiRes 2:1 aspect ratio
                nx_s = (x - cx) / (radius * 2.0)
                r2 = nx_s * nx_s + ny_s * ny_s
                if r2 > 1.0:
                    continue
                if r2 > 0.91:
                    grid[y][x] = 1  # Dark cel outline
                    continue
                nz_s = math.sqrt(1.0 - r2)

                ny_t = ny_s * ct - nz_s * st
                nz_t = ny_s * st + nz_s * ct
                nx_t = nx_s

                lon = math.atan2(nx_t, nz_t) + ay
                lat = math.asin(max(-1.0, min(1.0, ny_t)))

                u = ((lon / math.pi) % 1.0)
                v = (lat / math.pi) + 0.5
                tx = max(0, min(tex_w - 1, int(u * tex_w)))
                ty = max(0, min(tex_h - 1, int(v * tex_h)))
                r, g, b, _ = tpx[tx, ty]

                ndotl = nx_s * lx + ny_s * ly + nz_s * lz
                if ndotl > 0.86:
                    grid[y][x] = 15  # crisp white highlight (entry 15)
                    continue
                elif ndotl > 0.45:
                    shade = 1.08
                elif ndotl > 0.05:
                    shade = 0.85
                elif ndotl > -0.30:
                    shade = 0.60
                else:
                    shade = 0.38

                r = min(255, int(r * shade))
                g = min(255, int(g * shade))
                b = min(255, int(b * shade))
                grid[y][x] = get_idx(r, g, b)

        f_bytes, m_bytes = encode_planar_frame(grid, SPHERE_W, SPHERE_H, SPHERE_PLANES, True)
        all_frames.extend(f_bytes)
        all_masks.extend(m_bytes)

    return all_frames, all_masks


def build_checkerboard_floor():
    """16 phases of 640x50 1-bitplane perspective checkerboard floor."""
    all_phases = bytearray()
    for phase in range(FLOOR_PHASES):
        plane = bytearray(FLOOR_ROW_BYTES * FLOOR_H)
        z_scroll = (phase / float(FLOOR_PHASES)) * 2.0
        for y in range(FLOOR_H):
            t = y / float(FLOOR_H - 1)
            z = 1.0 / (0.20 + t * 0.80)
            wz = int(math.floor(z * 1.65 + z_scroll))
            for x in range(FLOOR_W):
                wx = int(math.floor((x - 320.0) * z * 0.019))
                if (wx + wz) & 1:
                    byte_idx = y * FLOOR_ROW_BYTES + (x // 8)
                    bit = 7 - (x % 8)
                    plane[byte_idx] |= (1 << bit)
        all_phases.extend(plane)
    return all_phases


def parse_sprite_art(rows, char_map):
    grid = [[0] * SPR_W for _ in range(SPR_H)]
    for y in range(min(SPR_H, len(rows))):
        line = rows[y]
        for x in range(min(SPR_W, len(line))):
            grid[y][x] = char_map.get(line[x], 0)
    return grid


def shift_grid_y(grid, dy):
    out = [[0] * SPR_W for _ in range(SPR_H)]
    for y in range(SPR_H):
        sy = y - dy
        if 0 <= sy < SPR_H:
            out[y] = list(grid[sy])
    return out


def build_parade_sprites():
    """5 consoles x 4 cel-animated frames (64x24 HiRes, 4 bitplanes + mask)."""
    # Palette mapping to 16 colors:
    # '.'=0, 'K'=1, 'D'=2, 'M'=3, 'L'=6, 'W'=15(white),
    # 'B'=2(dark), 'C'=7(gold/beige), 'R'=4(red), 'G'=8(gold/green), 'Y'=10(gold),
    # 'U'=11(royal blue), 'P'=13(purple), 'V'=14(lavender)
    cmap = {
        '.': 0, 'K': 1, 'D': 2, 'M': 3, 'L': 6, 'W': 15,
        'B': 2, 'C': 7, 'R': 4, 'G': 8, 'Y': 10, 'U': 11,
        'N': 12, 'P': 13, 'V': 14, 'A': 15
    }

    # 32-col base art strings
    c64_base_32 = [
        "................................",
        "................................",
        "................................",
        "................................",
        "................................",
        "......KKKKKKKKKKKKKKKKKKKK......",
        ".....KCCCCCCCCCCCCCCCCCCCCK.....",
        "....KCCWWWWCCCCCCCCCCCCRCCCK....",
        "....KCCUUUUCCCCCCCCCCCCCCCCK....",
        "...KCCCCCCCCCCCCCCCCCCCCCCCCK...",
        "...KCCBBBBBBBBBBBBBBBBBBBBCCK...",
        "...KCBWBBBBBBBBBBBBBBBBBBBBCK...",
        "...KCBBBBBBBBBBBBBBBBBBBBBBCK...",
        "...KCBWBBBBBBBBBBBBBBBBBBBBCK...",
        "...KCBBBBBBBBBBBBBBBBBBBBBBCK...",
        "...KCCBBBBBBBBBBBBBBBBBBBBCCK...",
        "...KCCCCCCCCCCCCCCCCCCCCCCCCK...",
        "....KKKKKKKKKKKKKKKKKKKKKKKK....",
        ".......KKK............KKK.......",
        ".......KDK............KDK.......",
        "......KKKK............KKKK......",
        "................................",
        "................................",
        "................................",
    ]

    st_base_32 = [
        "................................",
        "................................",
        "................................",
        "................................",
        "................................",
        ".....KKKKKKKKKKKKKKKKKKKKKK.....",
        "....KLLLLLLLLLLLLLLLLLLLLLLK....",
        "....KLLDDDDDDDDDDDLLLLGLLLLK....",
        "...KLLLLLLLLLLLLLLLLLLLLLLLLK...",
        "...KLLMMMMMMMMMMMMMMMMMMMMLLK...",
        "...KLMLLLLLLLLLLLLLLLLLLLLMLK...",
        "...KLMLLLLLLLLLLLLLLLLLLLLMLK...",
        "...KLMLLLLLLLLLLLLLLLLLLLLMLK...",
        "...KLLMMMMMMMMMMMMMMMMMMMMLLK...",
        "...KLLLLLLLLLLLLLLLLLLLLLLLLK...",
        "...KLLLKKKKKKLLLLLLLLLLLLLLLK...",
        "....KKKKKKKKKKKKKKKKKKKKKKKK....",
        ".......KKK............KKK.......",
        ".......KDK............KDK.......",
        "......KKKK............KKKK......",
        "................................",
        "................................",
        "................................",
        "................................",
    ]

    nes_base_32 = [
        "................................",
        "................................",
        "................................",
        "................................",
        ".....KKKKKKKKKKKKKKKKKKKKKK.....",
        "....KLLLLLLLLLLLLLLLLLLLLLLK....",
        "....KLLLLLLLLLLLLLLLLLLLLLLK....",
        "....KLLLLLLLLLLLLLLDDDDDDDDK....",
        "....KLLRRRRRLLLLLLLDDDDDDDDK....",
        "....KLLLLLLLLLLLLLLDDDDDDDDK....",
        "....KMMMMMMMMMMMMMMDDDDDDDDK....",
        "....KMMMMMMMMMMMMMMDDDDDDDDK....",
        "....KMMMRMMMMMMMMMMDDDDDDDDK....",
        "....KMMLLLLMMMMMMMMMMMMMMMMK....",
        "....KMMMMMMMMMMMMMMMMMMMMMMK....",
        "....KDDDDDDDDDDDDDDDDDDDDDDK....",
        ".....KKKKKKKKKKKKKKKKKKKKKK.....",
        ".......KKK............KKK.......",
        ".......KDK............KDK.......",
        "......KKKK............KKKK......",
        "................................",
        "................................",
        "................................",
        "................................",
    ]

    snes_base_32 = [
        "................................",
        "................................",
        "................................",
        "...........KKKKKKKKKK...........",
        "..........KMMMMMMMMMMK..........",
        "......KKKKKMMMMMMMMMMKKKKK......",
        ".....KLLLLLLLLLLLLLLLLLLLLK.....",
        "....KLLPPPPPPPLLLLPPPPPPPLLK....",
        "....KLLPVVVVVPLLLLRVVVVVVPLK....",
        "....KLLPPPPPPPLLLLPPPPPPPLLK....",
        "...KLLLLLLLLLLLLLLLLLLLLLLLLK...",
        "...KLLMMMMMMMMMMMMMMMMMMMMLLK...",
        "...KLLMLLKDDKLLLLLLKDDKLLMLLK...",
        "...KLLMMMMMMMMMMMMMMMMMMMMLLK...",
        "...KLLLLLRGYYULLLLLLLLLLLLLLK...",
        "....KDDDDDDDDDDDDDDDDDDDDDDK....",
        ".....KKKKKKKKKKKKKKKKKKKKKK.....",
        ".......KKK............KKK.......",
        ".......KDK............KDK.......",
        "......KKKK............KKKK......",
        "................................",
        "................................",
        "................................",
        "................................",
    ]

    md_base_32 = [
        "................................",
        "................................",
        "................................",
        "...........KKKKKKKKKK...........",
        "..........KDDDDDDDDDDK..........",
        "......KKKKKDDDDDDDDDDKKKKK......",
        ".....KDDDDDDDDDDDDDDDDDDDDK.....",
        "....KDDDDDYYYYYYYYYYYYDDDDDK....",
        "....KDDDDYDDDDDDDDDDDDYDDDDK....",
        "....KDDDYDDDDDDDDDDDDDDYDDDK....",
        "....KDDDYDDDDWWRRWWDDDDYDDDK....",
        "....KDDDDYDDDDDDDDDDDDYDDDDK....",
        "....KDDDDDYYYYYYYYYYYYDDDDDK....",
        "...KDDDDDRDDDDDDDDDDDDDDDDDDK...",
        "...KDDDDDDDDDDDDDDDDDDDDDDDDK...",
        "....KMMMMMMMMMMMMMMMMMMMMMMK....",
        ".....KKKKKKKKKKKKKKKKKKKKKK.....",
        ".......KKK............KKK.......",
        ".......KDK............KDK.......",
        "......KKKK............KKKK......",
        "................................",
        "................................",
        "................................",
        "................................",
    ]

    # Double horizontally for 64-pixel HiRes display
    bases_64 = []
    for art in [c64_base_32, st_base_32, nes_base_32, snes_base_32, md_base_32]:
        art_64 = ["".join(ch * 2 for ch in row) for row in art]
        bases_64.append(art_64)

    all_frames = bytearray()
    all_masks = bytearray()

    for idx, art in enumerate(bases_64):
        g0 = parse_sprite_art(art, cmap)
        for f in range(SPR_FRAMES):
            dy = [0, -2, -3, -1][f]
            gf = shift_grid_y(g0, dy)
            if f in (2, 3):
                for y in range(SPR_H):
                    for x in range(SPR_W):
                        if gf[y][x] == 4 and (x < 20 or idx == 0):
                            gf[y][x] = 2
                        elif idx == 1 and gf[y][x] == 8:
                            gf[y][x] = 2
            if f == 1:
                for y in range(17, 22):
                    gf[y] = gf[y][2:] + [0, 0]
            elif f == 3:
                for y in range(17, 22):
                    gf[y] = [0, 0] + gf[y][:-2]

            fb, mb = encode_planar_frame(gf, SPR_W, SPR_H, SPR_PLANES, True)
            all_frames.extend(fb)
            all_masks.extend(mb)

    return all_frames, all_masks


def build_demo_assets():
    im_256, im_160, logo_colors_9, master_amiga = load_logo_and_palette()

    logo_frames, logo_masks = build_extruded_logo(im_256, logo_colors_9)
    cube_frames, cube_masks = build_textured_cube(im_160, logo_colors_9)
    sphere_frames, sphere_masks = build_shaded_sphere(im_160, logo_colors_9)
    floor_data = build_checkerboard_floor()
    parade_frames, parade_masks = build_parade_sprites()

    with open(os.path.join(SCRIPT_DIR, "demo_assets.h"), "w") as f:
        f.write(f"""#ifndef DEMO_ASSETS_H
#define DEMO_ASSETS_H

#include <exec/types.h>

#define LOGO_W         {LOGO_W}
#define LOGO_H         {LOGO_H}
#define LOGO_PLANES    {LOGO_PLANES}
#define LOGO_ROW_BYTES {LOGO_ROW_BYTES}
#define LOGO_FRAMES    {LOGO_FRAMES}
#define LOGO_PLANE_SZ  (LOGO_ROW_BYTES * LOGO_H)
#define LOGO_FRAME_SZ  (LOGO_PLANE_SZ * LOGO_PLANES)
#define LOGO_ALL_SZ    {len(logo_frames)}
#define LOGO_MASK_SZ   {len(logo_masks)}

#define CUBE_W         {CUBE_W}
#define CUBE_H         {CUBE_H}
#define CUBE_PLANES    {CUBE_PLANES}
#define CUBE_ROW_BYTES {CUBE_ROW_BYTES}
#define CUBE_FRAMES    {CUBE_FRAMES}
#define CUBE_PLANE_SZ  (CUBE_ROW_BYTES * CUBE_H)
#define CUBE_FRAME_SZ  (CUBE_PLANE_SZ * CUBE_PLANES)
#define CUBE_ALL_SZ    {len(cube_frames)}
#define CUBE_MASK_SZ   {len(cube_masks)}

#define SPHERE_W         {SPHERE_W}
#define SPHERE_H         {SPHERE_H}
#define SPHERE_PLANES    {SPHERE_PLANES}
#define SPHERE_ROW_BYTES {SPHERE_ROW_BYTES}
#define SPHERE_FRAMES    {SPHERE_FRAMES}
#define SPHERE_PLANE_SZ  (SPHERE_ROW_BYTES * SPHERE_H)
#define SPHERE_FRAME_SZ  (SPHERE_PLANE_SZ * SPHERE_PLANES)
#define SPHERE_ALL_SZ    {len(sphere_frames)}
#define SPHERE_MASK_SZ   {len(sphere_masks)}

#define FLOOR_W         {FLOOR_W}
#define FLOOR_H         {FLOOR_H}
#define FLOOR_PHASES    {FLOOR_PHASES}
#define FLOOR_ROW_BYTES {FLOOR_ROW_BYTES}
#define FLOOR_PHASE_SZ  (FLOOR_ROW_BYTES * FLOOR_H)
#define FLOOR_ALL_SZ    {len(floor_data)}

#define SPR_W         {SPR_W}
#define SPR_H         {SPR_H}
#define SPR_PLANES    {SPR_PLANES}
#define SPR_ROW_BYTES {SPR_ROW_BYTES}
#define SPR_FRAMES    {SPR_FRAMES}
#define SPR_CONSOLES  {SPR_CONSOLES}
#define SPR_PLANE_SZ  (SPR_ROW_BYTES * SPR_H)
#define SPR_FRAME_SZ  (SPR_PLANE_SZ * SPR_PLANES)
#define SPR_ALL_SZ    {len(parade_frames)}
#define SPR_MASK_SZ   {len(parade_masks)}

extern const UWORD master_palette[16];
extern const UBYTE logo_frames_data[LOGO_ALL_SZ];
extern const UBYTE logo_masks_data[LOGO_MASK_SZ];
extern const UBYTE cube_frames_data[CUBE_ALL_SZ];
extern const UBYTE cube_masks_data[CUBE_MASK_SZ];
extern const UBYTE sphere_frames_data[SPHERE_ALL_SZ];
extern const UBYTE sphere_masks_data[SPHERE_MASK_SZ];
extern const UBYTE floor_phases_data[FLOOR_ALL_SZ];
extern const UBYTE parade_frames_data[SPR_ALL_SZ];
extern const UBYTE parade_masks_data[SPR_MASK_SZ];

#endif
""")

    with open(os.path.join(SCRIPT_DIR, "demo_assets.c"), "w") as f:
        f.write('#include "demo_assets.h"\n\n')
        f.write("const UWORD master_palette[16] = {\n    ")
        f.write(", ".join(f"0x{c:04X}" for c in master_amiga))
        f.write("\n};\n\n")

        for name, arr in [
            ("logo_frames_data", logo_frames),
            ("logo_masks_data", logo_masks),
            ("cube_frames_data", cube_frames),
            ("cube_masks_data", cube_masks),
            ("sphere_frames_data", sphere_frames),
            ("sphere_masks_data", sphere_masks),
            ("floor_phases_data", floor_data),
            ("parade_frames_data", parade_frames),
            ("parade_masks_data", parade_masks),
        ]:
            f.write(f"const UBYTE {name}[{len(arr)}] = {{\n")
            f.write(format_c_bytes(arr))
            f.write("\n};\n\n")

    print(f"Generated demo_assets.c/.h (HiRes 640x256, 4 bitplanes): logo={len(logo_frames)}+{len(logo_masks)}, "
          f"cube={len(cube_frames)}+{len(cube_masks)}, sphere={len(sphere_frames)}+{len(sphere_masks)}, "
          f"floor={len(floor_data)}, parade={len(parade_frames)}+{len(parade_masks)}")


def build_scroll_and_font():
    with open(os.path.join(SCRIPT_DIR, "scrolltext.txt"), "r", encoding="utf-8", errors="replace") as f:
        raw = f.read()
    text = raw.upper().replace("\r", " ").replace("\n", " ")
    cleaned = "".join(ch if 32 <= ord(ch) <= 95 else " " for ch in text)
    if not cleaned:
        cleaned = "   WELCOME TO ACILL CLASSICS!   "

    font_words = []
    for code in range(32, 96):
        ch = chr(code)
        rows = FONT_8X8.get(ch, FONT_8X8[' '])
        font_words.extend(scale2x_char(rows))

    with open(os.path.join(SCRIPT_DIR, "scroll_data.h"), "w") as f:
        f.write("""#ifndef SCROLL_DATA_H
#define SCROLL_DATA_H

#include <exec/types.h>

#define FONT_W 16
#define FONT_H 16
#define FONT_CHARS 64

extern const char scroll_text[];
extern const UWORD scroll_text_len;
extern const UWORD font_16x16[FONT_CHARS * FONT_H];

#endif
""")

    esc = cleaned.replace("\\", "\\\\").replace('"', '\\"')
    with open(os.path.join(SCRIPT_DIR, "scroll_data.c"), "w") as f:
        f.write('#include "scroll_data.h"\n\n')
        f.write(f'const char scroll_text[] = "{esc}";\n')
        f.write(f'const UWORD scroll_text_len = {len(cleaned)};\n\n')
        f.write("const UWORD font_16x16[FONT_CHARS * FONT_H] = {\n")
        for i in range(0, len(font_words), 16):
            chunk = font_words[i:i + 16]
            f.write("    " + ", ".join(f"0x{w:04X}" for w in chunk) + (",\n" if i + 16 < len(font_words) else "\n"))
        f.write("};\n")

    print(f"Generated scroll_data.c/.h: {len(cleaned)} chars")


def build_mod():
    with open(os.path.join(SCRIPT_DIR, "funky.mod"), "rb") as f:
        data = f.read()

    num_patterns = max(data[952:952 + 128]) + 1
    song_size = 1084 + num_patterns * 1024
    song_bytes = data[:song_size]
    sample_bytes = data[song_size:]

    with open(os.path.join(SCRIPT_DIR, "mod_data.h"), "w") as f:
        f.write(f"""#ifndef MOD_DATA_H
#define MOD_DATA_H

#include <exec/types.h>

#define MOD_SONG_SIZE    {len(song_bytes)}
#define MOD_SAMPLE_SIZE  {len(sample_bytes)}

extern const UBYTE mod_song_data[MOD_SONG_SIZE];
extern const UBYTE mod_sample_data[MOD_SAMPLE_SIZE];

#endif
""")

    with open(os.path.join(SCRIPT_DIR, "mod_data.c"), "w") as f:
        f.write('#include "mod_data.h"\n\n')
        f.write("const UBYTE mod_song_data[MOD_SONG_SIZE] = {\n")
        f.write(format_c_bytes(song_bytes))
        f.write("\n};\n\n")
        f.write("const UBYTE mod_sample_data[MOD_SAMPLE_SIZE] = {\n")
        f.write(format_c_bytes(sample_bytes))
        f.write("\n};\n")

    print(f"Generated mod_data.c/.h: song={len(song_bytes)} bytes, samples={len(sample_bytes)} bytes")


if __name__ == "__main__":
    build_demo_assets()
    build_scroll_and_font()
    build_mod()
