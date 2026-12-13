#include <exec/types.h>
#include <exec/memory.h>
#include <graphics/gfxbase.h>
#include <graphics/view.h>
#include <hardware/custom.h>
#include <hardware/dmabits.h>
#include <hardware/cia.h>
#include <hardware/blit.h>

#include <proto/exec.h>
#include <proto/graphics.h>
#include <proto/intuition.h>

#include "demo_assets.h"
#include "scroll_data.h"
#include "mod_data.h"
#include "ptplayer.h"

#ifndef mt_install_cia
#define mt_install_cia mt_install
#endif
#ifndef mt_remove_cia
#define mt_remove_cia mt_remove
#endif

#define MOD_TOTAL_SIZE   (MOD_SONG_SIZE + MOD_SAMPLE_SIZE)

/* 640x256 HiRes 4-Bitplane Setup (16 colors, 2:1 pixel aspect ratio) */
#define SCREEN_W         640
#define SCREEN_H         256
#define SCREEN_PLANES    4
#define SCREEN_ROWBYTES  (SCREEN_W / 8)                   /* 80 */
#define SCREEN_PLANE_SZ  (SCREEN_ROWBYTES * SCREEN_H)     /* 20480 */
#define SCREEN_TOTAL_SZ  (SCREEN_PLANE_SZ * SCREEN_PLANES)/* 81920 */

#define SKY_H            170
#define FLOOR_Y          170
#define SCROLL_BAND_Y    4
#define SCROLL_BAND_H    42

#define COPPER_MAX_BYTES 4096

#define SCENE_FRAMES     700   /* 14 seconds at 50Hz */
#define TRANS_FRAMES     24    /* ~0.48s venetian blind */
#define NUM_SCENES       3

#define NUM_STARS        96
#define STRIP_WORDS      44    /* 704 pixels wide */

struct GfxBase *GfxBase = NULL;
struct IntuitionBase *IntuitionBase = NULL;

static volatile struct Custom * const custom = (volatile struct Custom *)0xDFF000;
static volatile struct CIA * const ciaa = (volatile struct CIA *)0xBFE001;

/* 64-entry sine table (-16..+16) */
static const BYTE sin64[64] = {
      0,   2,   3,   5,   6,   8,   9,  10,
     11,  12,  13,  14,  15,  15,  16,  16,
     16,  16,  16,  15,  15,  14,  13,  12,
     11,  10,   9,   8,   6,   5,   3,   2,
      0,  -2,  -3,  -5,  -6,  -8,  -9, -10,
    -11, -12, -13, -14, -15, -15, -16, -16,
    -16, -16, -16, -15, -15, -14, -13, -12,
    -11, -10,  -9,  -8,  -6,  -5,  -3,  -2
};

/* 256-entry fixed-point sine table (-256..+256) for 3D vector math */
static const WORD sin256[256] = {
       0,   6,  13,  19,  25,  31,  38,  44,  50,  56,  62,  68,  74,  80,  86,  92,
      98, 104, 109, 115, 121, 126, 132, 137, 142, 147, 152, 157, 162, 167, 172, 177,
     181, 185, 190, 194, 198, 202, 206, 209, 213, 216, 220, 223, 226, 229, 231, 234,
     237, 239, 241, 243, 245, 247, 248, 250, 251, 252, 253, 254, 255, 255, 256, 256,
     256, 256, 256, 255, 255, 254, 253, 252, 251, 250, 248, 247, 245, 243, 241, 239,
     237, 234, 231, 229, 226, 223, 220, 216, 213, 209, 206, 202, 198, 194, 190, 185,
     181, 177, 172, 167, 162, 157, 152, 147, 142, 137, 132, 126, 121, 115, 109, 104,
      98,  92,  86,  80,  74,  68,  62,  56,  50,  44,  38,  31,  25,  19,  13,   6,
       0,  -6, -13, -19, -25, -31, -38, -44, -50, -56, -62, -68, -74, -80, -86, -92,
     -98,-104,-109,-115,-121,-126,-132,-137,-142,-147,-152,-157,-162,-167,-172,-177,
    -181,-185,-190,-194,-198,-202,-206,-209,-213,-216,-220,-223,-226,-229,-231,-234,
    -237,-239,-241,-243,-245,-247,-248,-250,-251,-252,-253,-254,-255,-255,-256,-256,
    -256,-256,-256,-255,-255,-254,-253,-252,-251,-250,-248,-247,-245,-243,-241,-239,
    -237,-234,-231,-229,-226,-223,-220,-216,-213,-209,-206,-202,-198,-194,-190,-185,
    -181,-177,-172,-167,-162,-157,-152,-147,-142,-137,-132,-126,-121,-115,-109,-104,
     -98, -92, -86, -80, -74, -68, -62, -56, -50, -44, -38, -31, -25, -19, -13,  -6
};

typedef struct {
    UWORD x;
    UBYTE y;
    UBYTE layer;
} Star;

typedef struct {
    BYTE x, y, z;
} Vec3B;

typedef struct {
    UBYTE v0, v1, v2, v3;
    UBYTE col_lit;
    UBYTE col_dark;
} Face3D;

typedef struct {
    UBYTE num_verts;
    UBYTE num_faces;
    const Vec3B *verts;
    const Face3D *faces;
} Model3D;

/* --------------------------------------------------------------------------
 * Low-poly 3D Cel-Shaded Console Models (Scene 2)
 * Colors index into master_palette[1..15]:
 *  1:outline/black, 2:dark, 3:mid, 4:red, 5:mid gold, 6:light grey,
 *  7:gold/beige, 8:bright gold, 9:white, 10:gold, 11:royal blue,
 *  12:cyan, 13:purple, 14:lavender, 15:white
 * -------------------------------------------------------------------------- */

/* 1. Commodore 64 Breadbin */
static const Vec3B c64_verts[10] = {
    {-26,  6, -14}, { 26,  6, -14}, { 26,  6,  14}, {-26,  6,  14}, /* 0..3 bottom */
    {-26, -2, -14}, { 26, -2, -14}, { 26, -6,  14}, {-26, -6,  14}, /* 4..7 sloped top */
    {-22, -4, -10}, { 22, -4, -10}                                  /* 8..9 key strip */
};
static const Face3D c64_faces[6] = {
    {4, 5, 6, 7,  7,  2}, /* top beige */
    {0, 1, 5, 4,  2,  1}, /* front keyboard */
    {1, 2, 6, 5,  7,  2}, /* right */
    {2, 3, 7, 6,  2,  1}, /* back */
    {3, 0, 4, 7,  7,  2}, /* left */
    {3, 2, 1, 0,  2,  1}  /* bottom */
};

/* 2. Atari ST Wedge */
static const Vec3B st_verts[8] = {
    {-28,  6, -15}, { 28,  6, -15}, { 28,  6,  15}, {-28,  6,  15},
    {-28, -1, -15}, { 28, -1, -15}, { 28, -7,  15}, {-28, -7,  15}
};
static const Face3D st_faces[6] = {
    {4, 5, 6, 7,  6,  3}, /* top light grey */
    {0, 1, 5, 4,  3,  2}, /* front */
    {1, 2, 6, 5,  6,  3}, /* right */
    {2, 3, 7, 6,  3,  2}, /* back */
    {3, 0, 4, 7,  6,  3}, /* left */
    {3, 2, 1, 0,  2,  1}  /* bottom */
};

/* 3. NES Boxy Front-Loader */
static const Vec3B nes_verts[8] = {
    {-24,  9, -16}, { 24,  9, -16}, { 24,  9,  16}, {-24,  9,  16},
    {-24, -8, -16}, { 24, -8, -16}, { 24, -8,  16}, {-24, -8,  16}
};
static const Face3D nes_faces[6] = {
    {4, 5, 6, 7,  6,  3}, /* top light grey */
    {0, 1, 5, 4,  3,  2}, /* front mid grey */
    {1, 2, 6, 5,  6,  3}, /* right */
    {2, 3, 7, 6,  2,  1}, /* back */
    {3, 0, 4, 7,  3,  2}, /* left */
    {3, 2, 1, 0,  2,  1}  /* bottom */
};

/* 4. SNES with Purple/Lavender Cartridge Top */
static const Vec3B snes_verts[12] = {
    {-24,  8, -16}, { 24,  8, -16}, { 24,  8,  16}, {-24,  8,  16},
    {-22, -4, -15}, { 22, -4, -15}, { 22, -4,  15}, {-22, -4,  15},
    {-12, -9,  -6}, { 12, -9,  -6}, { 12, -9,   8}, {-12, -9,   8}
};
static const Face3D snes_faces[9] = {
    {4, 5, 6, 7,  6,  3}, /* main deck */
    {8, 9,10,11, 14, 13}, /* purple top ridge */
    {4, 5, 9, 8, 13,  2}, /* ridge front */
    {6, 7,11,10, 13,  2}, /* ridge back */
    {0, 1, 5, 4,  3,  2}, /* front */
    {1, 2, 6, 5,  6,  3}, /* right */
    {2, 3, 7, 6,  3,  2}, /* back */
    {3, 0, 4, 7,  6,  3}, /* left */
    {3, 2, 1, 0,  2,  1}  /* bottom */
};

/* 5. Sega Mega Drive */
static const Vec3B md_verts[12] = {
    {-25,  7, -16}, { 25,  7, -16}, { 25,  7,  16}, {-25,  7,  16},
    {-25, -3, -16}, { 25, -3, -16}, { 25, -3,  16}, {-25, -3,  16},
    {-10, -8,  -8}, { 10, -8,  -8}, { 10, -8,   8}, {-10, -8,   8}
};
static const Face3D md_faces[9] = {
    {4, 5, 6, 7,  2,  1}, /* charcoal deck */
    {8, 9,10,11,  4,  2}, /* red/dark 16-bit ring top */
    {4, 5, 9, 8, 10,  2}, /* gold trim front */
    {6, 7,11,10,  2,  1}, /* ridge back */
    {0, 1, 5, 4,  2,  1}, /* front */
    {1, 2, 6, 5,  3,  2}, /* right */
    {2, 3, 7, 6,  2,  1}, /* back */
    {3, 0, 4, 7,  3,  2}, /* left */
    {3, 2, 1, 0,  1,  1}  /* bottom */
};

static const Model3D console_models[5] = {
    {10, 6, c64_verts, c64_faces},
    { 8, 6, st_verts,  st_faces},
    { 8, 6, nes_verts, nes_faces},
    {12, 9, snes_verts,snes_faces},
    {12, 9, md_verts,  md_faces}
};

static Star stars[NUM_STARS];
static UWORD scroll_strip[FONT_H * STRIP_WORDS];
static UWORD scroll_char_idx = 0;
static UWORD scroll_sub_x = 0;

static WORD poly_minx[SKY_H];
static WORD poly_maxx[SKY_H];

static void CopyBytes(const UBYTE *src, UBYTE *dst, ULONG len)
{
    while (len--) {
        *dst++ = *src++;
    }
}

static void WaitVBlank(void)
{
    while ((custom->vposr & 1) == 0) {
    }
    while ((custom->vposr & 1) != 0) {
    }
}

static void BlitClearBand(UBYTE *scr, UWORD start_y, UWORD height, UWORD plane_mask)
{
    UWORD p;
    ULONG y_off = (ULONG)start_y * SCREEN_ROWBYTES;
    UWORD bsz = (UWORD)((height << 6) | (SCREEN_ROWBYTES / 2));

    for (p = 0; p < SCREEN_PLANES; p++) {
        if ((plane_mask & (1 << p)) == 0) {
            continue;
        }
        WaitBlit();
        custom->bltcon0 = 0x0100; /* D only, minterm 0 */
        custom->bltcon1 = 0x0000;
        custom->bltdmod = 0;
        custom->bltdpt  = scr + (ULONG)p * SCREEN_PLANE_SZ + y_off;
        custom->bltsize = bsz;
    }
}

static void BlitCopyFloor(UBYTE *scr, const UBYTE *floor_chip, UWORD phase)
{
    const UBYTE *src = floor_chip + (ULONG)phase * FLOOR_PHASE_SZ;
    UBYTE *dst = scr + (ULONG)(SCREEN_PLANES - 1) * SCREEN_PLANE_SZ + (ULONG)FLOOR_Y * SCREEN_ROWBYTES;

    WaitBlit();
    custom->bltcon0 = 0x09F0; /* A -> D */
    custom->bltcon1 = 0x0000;
    custom->bltafwm = 0xFFFF;
    custom->bltalwm = 0xFFFF;
    custom->bltamod = 0;
    custom->bltdmod = 0;
    custom->bltapt  = (APTR)src;
    custom->bltdpt  = dst;
    custom->bltsize = (FLOOR_H << 6) | (FLOOR_ROW_BYTES / 2);
}

static void BlitCookieCut(UBYTE *scr, const UBYTE *src_base, const UBYTE *mask_ptr,
                          UWORD w_bytes, UWORD h, UWORD nplanes,
                          WORD dst_x_byte, WORD dst_y)
{
    ULONG dst_off = (ULONG)dst_y * SCREEN_ROWBYTES + (ULONG)dst_x_byte;
    UWORD mod = (UWORD)(SCREEN_ROWBYTES - w_bytes);
    UWORD bsz = (UWORD)((h << 6) | (w_bytes / 2));
    ULONG plane_sz = (ULONG)w_bytes * h;
    UWORD p;

    for (p = 0; p < nplanes; p++) {
        const UBYTE *src_ptr = src_base + (ULONG)p * plane_sz;
        UBYTE *dst_ptr = scr + (ULONG)p * SCREEN_PLANE_SZ + dst_off;

        WaitBlit();
        custom->bltcon0 = 0x0FCA; /* A+B+C->D: AB + ~AC */
        custom->bltcon1 = 0x0000;
        custom->bltafwm = 0xFFFF;
        custom->bltalwm = 0xFFFF;
        custom->bltamod = 0;
        custom->bltbmod = 0;
        custom->bltcmod = mod;
        custom->bltdmod = mod;
        custom->bltapt  = (APTR)mask_ptr;
        custom->bltbpt  = (APTR)src_ptr;
        custom->bltcpt  = dst_ptr;
        custom->bltdpt  = dst_ptr;
        custom->bltsize = bsz;
    }
}

static void BlitLogoBounce(UBYTE *scr, const UBYTE *frames_chip, const UBYTE *masks_chip,
                           UWORD frame, WORD dst_y, UWORD dst_h)
{
    const UBYTE *mask_base = masks_chip + (ULONG)frame * LOGO_PLANE_SZ;
    const UBYTE *src_base  = frames_chip + (ULONG)frame * LOGO_FRAME_SZ;
    WORD dst_x_byte = (SCREEN_W - LOGO_W) / 2 / 8;

    if (dst_h == LOGO_H) {
        BlitCookieCut(scr, src_base, mask_base, LOGO_ROW_BYTES, LOGO_H,
                      LOGO_PLANES, dst_x_byte, dst_y);
        return;
    }

    /* Squash / stretch vertical row-mapped blit */
    {
        UWORD mod = (UWORD)(SCREEN_ROWBYTES - LOGO_ROW_BYTES);
        UWORD p, dy;

        for (p = 0; p < LOGO_PLANES; p++) {
            const UBYTE *plane_src = src_base + (ULONG)p * LOGO_PLANE_SZ;
            UBYTE *plane_dst = scr + (ULONG)p * SCREEN_PLANE_SZ + dst_x_byte;

            for (dy = 0; dy < dst_h; dy++) {
                WORD y_scr = (WORD)(dst_y + (WORD)dy);
                UWORD sy;
                ULONG src_off;
                UBYTE *dst_ptr;

                if (y_scr < 0 || y_scr >= SKY_H) {
                    continue;
                }
                sy = (UWORD)(((ULONG)dy * LOGO_H) / dst_h);
                if (sy >= LOGO_H) sy = LOGO_H - 1;
                src_off = (ULONG)sy * LOGO_ROW_BYTES;
                dst_ptr = plane_dst + (ULONG)y_scr * SCREEN_ROWBYTES;

                WaitBlit();
                custom->bltcon0 = 0x0FCA;
                custom->bltcon1 = 0x0000;
                custom->bltafwm = 0xFFFF;
                custom->bltalwm = 0xFFFF;
                custom->bltamod = 0;
                custom->bltbmod = 0;
                custom->bltcmod = mod;
                custom->bltdmod = mod;
                custom->bltapt  = (APTR)(mask_base + src_off);
                custom->bltbpt  = (APTR)(plane_src + src_off);
                custom->bltcpt  = dst_ptr;
                custom->bltdpt  = dst_ptr;
                custom->bltsize = (UWORD)((1 << 6) | (LOGO_ROW_BYTES / 2));
            }
        }
    }
}

/* Clipped pixel-accurate sprite blit (64x24 HiRes, 4 planes) */
static void DrawParadeSprite(UBYTE *scr, const UBYTE *frames_chip, const UBYTE *masks_chip,
                             UWORD console_idx, UWORD anim_frame, WORD x_pos, WORD y_pos)
{
    UWORD idx = (UWORD)(console_idx * SPR_FRAMES + anim_frame);
    const UBYTE *src_base = frames_chip + (ULONG)idx * SPR_FRAME_SZ;
    const UBYTE *mask_ptr = masks_chip + (ULONG)idx * SPR_PLANE_SZ;
    WORD row, col_byte;

    if (x_pos <= -SPR_W || x_pos >= SCREEN_W) {
        return;
    }

    for (row = 0; row < SPR_H; row++) {
        WORD sy = (WORD)(y_pos + row);
        UWORD row_off;
        UBYTE *p0, *p1, *p2, *p3;

        if (sy < 0 || sy >= (FLOOR_Y + FLOOR_H)) {
            continue;
        }
        row_off = (UWORD)(row * SPR_ROW_BYTES);
        p0 = scr + (ULONG)sy * SCREEN_ROWBYTES;
        p1 = p0 + SCREEN_PLANE_SZ;
        p2 = p1 + SCREEN_PLANE_SZ;
        p3 = p2 + SCREEN_PLANE_SZ;

        for (col_byte = 0; col_byte < SPR_ROW_BYTES; col_byte++) {
            UBYTE m = mask_ptr[row_off + col_byte];
            UBYTE b0, b1, b2, b3;
            WORD dx = (WORD)(x_pos + col_byte * 8);
            WORD byte_idx;
            UWORD shift;

            if (m == 0) {
                continue;
            }
            b0 = src_base[row_off + col_byte];
            b1 = src_base[SPR_PLANE_SZ + row_off + col_byte];
            b2 = src_base[2 * SPR_PLANE_SZ + row_off + col_byte];
            b3 = src_base[3 * SPR_PLANE_SZ + row_off + col_byte];

            shift = (UWORD)(dx & 7);
            byte_idx = (WORD)(dx >> 3);

            if (shift == 0) {
                if (byte_idx >= 0 && byte_idx < SCREEN_ROWBYTES) {
                    UBYTE inv_m = (UBYTE)~m;
                    p0[byte_idx] = (UBYTE)((p0[byte_idx] & inv_m) | b0);
                    p1[byte_idx] = (UBYTE)((p1[byte_idx] & inv_m) | b1);
                    p2[byte_idx] = (UBYTE)((p2[byte_idx] & inv_m) | b2);
                    p3[byte_idx] = (UBYTE)((p3[byte_idx] & inv_m) | b3);
                }
            } else {
                UWORD rshift = (UWORD)(8 - shift);
                UBYTE m_hi = (UBYTE)(m >> shift);
                UBYTE m_lo = (UBYTE)(m << rshift);

                if (byte_idx >= 0 && byte_idx < SCREEN_ROWBYTES && m_hi) {
                    UBYTE inv = (UBYTE)~m_hi;
                    p0[byte_idx] = (UBYTE)((p0[byte_idx] & inv) | (b0 >> shift));
                    p1[byte_idx] = (UBYTE)((p1[byte_idx] & inv) | (b1 >> shift));
                    p2[byte_idx] = (UBYTE)((p2[byte_idx] & inv) | (b2 >> shift));
                    p3[byte_idx] = (UBYTE)((p3[byte_idx] & inv) | (b3 >> shift));
                }
                if (byte_idx + 1 >= 0 && byte_idx + 1 < SCREEN_ROWBYTES && m_lo) {
                    UBYTE inv = (UBYTE)~m_lo;
                    p0[byte_idx + 1] = (UBYTE)((p0[byte_idx + 1] & inv) | (b0 << rshift));
                    p1[byte_idx + 1] = (UBYTE)((p1[byte_idx + 1] & inv) | (b1 << rshift));
                    p2[byte_idx + 1] = (UBYTE)((p2[byte_idx + 1] & inv) | (b2 << rshift));
                    p3[byte_idx + 1] = (UBYTE)((p3[byte_idx + 1] & inv) | (b3 << rshift));
                }
            }
        }
    }
}

/* --------------------------------------------------------------------------
 * Fast 68000 3D Cel-Shaded Vector Renderer (Scene 2)
 * -------------------------------------------------------------------------- */
static void DrawLineColor1(UBYTE *scr, WORD x0, WORD y0, WORD x1, WORD y1)
{
    WORD dx = (x1 > x0) ? (x1 - x0) : (x0 - x1);
    WORD dy = (y1 > y0) ? (y1 - y0) : (y0 - y1);
    WORD sx = (x0 < x1) ? 1 : -1;
    WORD sy = (y0 < y1) ? 1 : -1;
    WORD err = dx - dy;
    UBYTE *p0 = scr;
    UBYTE *p1 = scr + SCREEN_PLANE_SZ;
    UBYTE *p2 = p1 + SCREEN_PLANE_SZ;
    UBYTE *p3 = p2 + SCREEN_PLANE_SZ;

    for (;;) {
        if (x0 >= 0 && x0 < SCREEN_W && y0 >= 0 && y0 < SKY_H) {
            ULONG off = (ULONG)y0 * SCREEN_ROWBYTES + (UWORD)(x0 >> 3);
            UBYTE bit = (UBYTE)(0x80 >> (x0 & 7));
            UBYTE inv = (UBYTE)~bit;
            /* Color 1 = bitplane 0 set, planes 1..3 clear */
            p0[off] |= bit;
            p1[off] &= inv;
            p2[off] &= inv;
            p3[off] &= inv;
        }
        if (x0 == x1 && y0 == y1) {
            break;
        }
        {
            WORD e2 = (WORD)(err << 1);
            if (e2 > -dy) {
                err -= dy;
                x0 += sx;
            }
            if (e2 < dx) {
                err += dx;
                y0 += sy;
            }
        }
    }
}

static void ScanEdge(WORD x0, WORD y0, WORD x1, WORD y1)
{
    WORD dy, y, steps;
    LONG x_fp, dx_fp;

    if (y0 == y1) {
        if (y0 >= 0 && y0 < SKY_H) {
            if (x0 < poly_minx[y0]) poly_minx[y0] = x0;
            if (x1 < poly_minx[y0]) poly_minx[y0] = x1;
            if (x0 > poly_maxx[y0]) poly_maxx[y0] = x0;
            if (x1 > poly_maxx[y0]) poly_maxx[y0] = x1;
        }
        return;
    }
    if (y0 > y1) {
        WORD tx = x0; x0 = x1; x1 = tx;
        WORD ty = y0; y0 = y1; y1 = ty;
    }
    dy = (WORD)(y1 - y0);
    dx_fp = (((LONG)(x1 - x0)) << 12) / dy;
    x_fp = ((LONG)x0) << 12;

    if (y0 < 0) {
        x_fp += dx_fp * (-y0);
        y0 = 0;
    }
    if (y1 >= SKY_H) {
        y1 = SKY_H - 1;
    }
    steps = (WORD)(y1 - y0);
    for (y = y0; y <= y0 + steps; y++) {
        WORD x = (WORD)((x_fp + 2048) >> 12);
        if (x < poly_minx[y]) poly_minx[y] = x;
        if (x > poly_maxx[y]) poly_maxx[y] = x;
        x_fp += dx_fp;
    }
}

static void FillSpan4(UBYTE *scr, WORD y, WORD x0, WORD x1, UBYTE col)
{
    WORD b0, b1, b;
    UBYTE left_mask, right_mask;
    ULONG row_off;
    UBYTE *p0, *p1, *p2, *p3;
    UBYTE c0 = (col & 1) ? 0xFF : 0x00;
    UBYTE c1 = (col & 2) ? 0xFF : 0x00;
    UBYTE c2 = (col & 4) ? 0xFF : 0x00;
    UBYTE c3 = (col & 8) ? 0xFF : 0x00;

    if (x0 < 0) x0 = 0;
    if (x1 >= SCREEN_W) x1 = SCREEN_W - 1;
    if (x0 > x1) return;

    row_off = (ULONG)y * SCREEN_ROWBYTES;
    p0 = scr + row_off;
    p1 = p0 + SCREEN_PLANE_SZ;
    p2 = p1 + SCREEN_PLANE_SZ;
    p3 = p2 + SCREEN_PLANE_SZ;

    b0 = (WORD)(x0 >> 3);
    b1 = (WORD)(x1 >> 3);
    left_mask  = (UBYTE)(0xFF >> (x0 & 7));
    right_mask = (UBYTE)(0xFF << (7 - (x1 & 7)));

    if (b0 == b1) {
        UBYTE m = (UBYTE)(left_mask & right_mask);
        UBYTE inv = (UBYTE)~m;
        p0[b0] = (UBYTE)((p0[b0] & inv) | (c0 & m));
        p1[b0] = (UBYTE)((p1[b0] & inv) | (c1 & m));
        p2[b0] = (UBYTE)((p2[b0] & inv) | (c2 & m));
        p3[b0] = (UBYTE)((p3[b0] & inv) | (c3 & m));
        return;
    }

    {
        UBYTE invL = (UBYTE)~left_mask;
        UBYTE invR = (UBYTE)~right_mask;
        p0[b0] = (UBYTE)((p0[b0] & invL) | (c0 & left_mask));
        p1[b0] = (UBYTE)((p1[b0] & invL) | (c1 & left_mask));
        p2[b0] = (UBYTE)((p2[b0] & invL) | (c2 & left_mask));
        p3[b0] = (UBYTE)((p3[b0] & invL) | (c3 & left_mask));

        for (b = b0 + 1; b < b1; b++) {
            p0[b] = c0;
            p1[b] = c1;
            p2[b] = c2;
            p3[b] = c3;
        }

        p0[b1] = (UBYTE)((p0[b1] & invR) | (c0 & right_mask));
        p1[b1] = (UBYTE)((p1[b1] & invR) | (c1 & right_mask));
        p2[b1] = (UBYTE)((p2[b1] & invR) | (c2 & right_mask));
        p3[b1] = (UBYTE)((p3[b1] & invR) | (c3 & right_mask));
    }
}

static void DrawModel3D(UBYTE *scr, UBYTE model_idx, WORD cx, WORD cy, UBYTE ay, UBYTE ax)
{
    const Model3D *m = &console_models[model_idx];
    WORD sx[12], sy[12];
    WORD cy_a = sin256[(ay + 64) & 255];
    WORD sy_a = sin256[ay];
    WORD cx_a = sin256[(ax + 64) & 255];
    WORD sx_a = sin256[ax];
    UWORD i;

    for (i = 0; i < m->num_verts; i++) {
        WORD vx = m->verts[i].x;
        WORD vy = m->verts[i].y;
        WORD vz = m->verts[i].z;

        WORD x1 = (WORD)((vx * cy_a + vz * sy_a) >> 8);
        WORD z1 = (WORD)((-vx * sy_a + vz * cy_a) >> 8);
        WORD y2 = (WORD)((vy * cx_a - z1 * sx_a) >> 8);
        WORD z2 = (WORD)((vy * sx_a + z1 * cx_a) >> 8);
        WORD denom = (WORD)(z2 + 128);

        if (denom < 32) denom = 32;
        /* 2x horizontal scale for HiRes 2:1 pixel aspect ratio */
        sx[i] = (WORD)(cx + ((x1 * 272) / denom));
        sy[i] = (WORD)(cy + ((y2 * 136) / denom));
    }

    for (i = 0; i < m->num_faces; i++) {
        const Face3D *f = &m->faces[i];
        WORD x0 = sx[f->v0], y0 = sy[f->v0];
        WORD x1 = sx[f->v1], y1 = sy[f->v1];
        WORD x2 = sx[f->v2], y2 = sy[f->v2];
        WORD x3 = sx[f->v3], y3 = sy[f->v3];
        LONG cross = (LONG)(x1 - x0) * (y2 - y0) - (LONG)(y1 - y0) * (x2 - x0);
        WORD y_top, y_bot, y;
        UBYTE col;

        if (cross <= 0) {
            continue; /* Backface culled */
        }

        /* Simple cel-shading */
        col = (y2 > y0 || x1 > x0) ? f->col_lit : f->col_dark;

        y_top = y0; y_bot = y0;
        if (y1 < y_top) y_top = y1;
        if (y2 < y_top) y_top = y2;
        if (y3 < y_top) y_top = y3;
        if (y1 > y_bot) y_bot = y1;
        if (y2 > y_bot) y_bot = y2;
        if (y3 > y_bot) y_bot = y3;

        if (y_top < 0) y_top = 0;
        if (y_bot >= SKY_H) y_bot = SKY_H - 1;

        for (y = y_top; y <= y_bot; y++) {
            poly_minx[y] = SCREEN_W;
            poly_maxx[y] = -1;
        }

        ScanEdge(x0, y0, x1, y1);
        ScanEdge(x1, y1, x2, y2);
        ScanEdge(x2, y2, x3, y3);
        ScanEdge(x3, y3, x0, y0);

        for (y = y_top; y <= y_bot; y++) {
            if (poly_minx[y] <= poly_maxx[y]) {
                FillSpan4(scr, y, poly_minx[y], poly_maxx[y], col);
            }
        }

        /* Crisp dark cel outlines */
        DrawLineColor1(scr, x0, y0, x1, y1);
        DrawLineColor1(scr, x1, y1, x2, y2);
        DrawLineColor1(scr, x2, y2, x3, y3);
        DrawLineColor1(scr, x3, y3, x0, y0);
    }
}

/* --------------------------------------------------------------------------
 * Parallax Starfield (Scene 3)
 * -------------------------------------------------------------------------- */
static void InitStars(void)
{
    ULONG seed = 0x1337BEEF;
    UWORD i;

    for (i = 0; i < NUM_STARS; i++) {
        seed = seed * 1664525UL + 1013904223UL;
        stars[i].x = (UWORD)((seed >> 16) % SCREEN_W);
        seed = seed * 1664525UL + 1013904223UL;
        stars[i].y = (UBYTE)(48 + ((seed >> 16) % (SKY_H - 52)));
        stars[i].layer = (UBYTE)(i % 3);
    }
}

static void UpdateAndDrawStars(UBYTE *scr)
{
    UBYTE *p0 = scr;
    UBYTE *p1 = scr + SCREEN_PLANE_SZ;
    UBYTE *p2 = p1 + SCREEN_PLANE_SZ;
    UBYTE *p3 = p2 + SCREEN_PLANE_SZ;
    UWORD i;

    for (i = 0; i < NUM_STARS; i++) {
        UWORD speed = (UWORD)((stars[i].layer + 1) * 2);
        UWORD x = stars[i].x;
        ULONG off;
        UBYTE bit;

        if (x < speed) {
            x = (UWORD)(SCREEN_W - 1 - (speed - 1 - x));
        } else {
            x = (UWORD)(x - speed);
        }
        stars[i].x = x;

        off = (ULONG)stars[i].y * SCREEN_ROWBYTES + (x >> 3);
        bit = (UBYTE)(0x80 >> (x & 7));

        /* Layer 0 -> col 11 (royal blue: 1+2+8), Layer 1 -> col 12 (cyan: 4+8), Layer 2 -> col 15 (white: 1+2+4+8) */
        if (stars[i].layer == 0) {
            p0[off] |= bit; p1[off] |= bit; p3[off] |= bit;
        } else if (stars[i].layer == 1) {
            p2[off] |= bit; p3[off] |= bit;
        } else {
            p0[off] |= bit; p1[off] |= bit; p2[off] |= bit; p3[off] |= bit;
        }
    }
}

/* --------------------------------------------------------------------------
 * 50fps Sine-Wave Scroller (bitplane 2, top safe area y = 10..41, 640px wide)
 * -------------------------------------------------------------------------- */
static void UpdateAndDrawScroller(UBYTE *scr, UWORD tick)
{
    UBYTE *plane2 = scr + 2 * SCREEN_PLANE_SZ;
    UWORD row, w;
    UBYTE ch = (UBYTE)scroll_text[scroll_char_idx];
    const UWORD *glyph;
    UWORD mask_bit;
    UWORD col;

    if (ch < 32 || ch > 95) {
        ch = ' ';
    }
    glyph = &font_16x16[(UWORD)(ch - 32) * FONT_H];
    mask_bit = (UWORD)(0x8000 >> scroll_sub_x);

    for (row = 0; row < FONT_H; row++) {
        UWORD *row_ptr = &scroll_strip[row * STRIP_WORDS];
        UWORD carry = (glyph[row] & mask_bit) ? 1 : 0;
        for (w = STRIP_WORDS; w > 0; w--) {
            UWORD val = row_ptr[w - 1];
            UWORD next_carry = (val & 0x8000) ? 1 : 0;
            row_ptr[w - 1] = (UWORD)((val << 1) | carry);
            carry = next_carry;
        }
    }

    scroll_sub_x++;
    if (scroll_sub_x >= FONT_W) {
        scroll_sub_x = 0;
        scroll_char_idx++;
        if (scroll_char_idx >= scroll_text_len) {
            scroll_char_idx = 0;
        }
    }

    /* 160 nibbles across 80 bytes = 640 HiRes pixels */
    for (col = 0; col < 160; col++) {
        UWORD word_idx = col >> 2;
        UWORD nibble_shift = (3 - (col & 3)) << 2;
        UWORD byte_x = col >> 1;
        WORD base_y = 18 + (sin64[(col + tick) & 63] >> 1);

        if ((col & 1) == 0) {
            for (row = 0; row < FONT_H; row++) {
                UBYTE nib = (UBYTE)((scroll_strip[row * STRIP_WORDS + word_idx] >> nibble_shift) & 0x0F);
                if (nib) {
                    plane2[(ULONG)(base_y + row) * SCREEN_ROWBYTES + byte_x] |= (UBYTE)(nib << 4);
                }
            }
        } else {
            for (row = 0; row < FONT_H; row++) {
                UBYTE nib = (UBYTE)((scroll_strip[row * STRIP_WORDS + word_idx] >> nibble_shift) & 0x0F);
                if (nib) {
                    plane2[(ULONG)(base_y + row) * SCREEN_ROWBYTES + byte_x] |= nib;
                }
            }
        }
    }
}

/* --------------------------------------------------------------------------
 * Copperlist Builder: Stepped Sky, Venetian-Blind Wipe, Checkerboard, Scroller
 * -------------------------------------------------------------------------- */
static const UWORD sky_palettes[3][10] = {
    /* Scene 1: Classic Arcade Blue Sky */
    { 0x002, 0x013, 0x014, 0x025, 0x126, 0x138, 0x249, 0x25B, 0x36C, 0x48E },
    /* Scene 2: Retro Violet-Indigo Sky */
    { 0x102, 0x103, 0x204, 0x215, 0x316, 0x428, 0x529, 0x63A, 0x74C, 0x86D },
    /* Scene 3: Deep Space Starfield Sky */
    { 0x001, 0x001, 0x002, 0x013, 0x014, 0x025, 0x126, 0x137, 0x249, 0x25A }
};

static const UWORD floor_tile_a[5] = { 0x103, 0x104, 0x205, 0x216, 0x317 };
static const UWORD floor_tile_b[5] = { 0x259, 0x37B, 0x49D, 0x5BE, 0x7DF };
static const UWORD scroll_grad[8]  = { 0xFFF, 0xFFE, 0xFD6, 0xFB2, 0xF81, 0xE51, 0xC31, 0x912 };

static void BuildCopperList(UWORD *cop, UBYTE *scr, UWORD scene, UWORD blind_open)
{
    UWORD *c = cop;
    UWORD p;
    UWORD y_scr;
    BOOL pal_wrapped = FALSE;
    const UWORD *sky = sky_palettes[scene];
    /* HiRes 4 bitplanes: 0xC200 (HIRES bit 15 + 4 bitplanes 0x4000 + COLOR bit 0x0200) */
    UWORD bpl_on = 0xC200;
    UWORD bpl_off = 0x8200;

    for (p = 0; p < SCREEN_PLANES; p++) {
        ULONG addr = (ULONG)(scr + (ULONG)p * SCREEN_PLANE_SZ);
        *c++ = 0x00E0 + p * 4;
        *c++ = (UWORD)(addr >> 16);
        *c++ = 0x00E2 + p * 4;
        *c++ = (UWORD)(addr & 0xFFFF);
    }

    *c++ = 0x008E; *c++ = 0x2C81; /* DIWSTRT */
    *c++ = 0x0090; *c++ = 0x2CC1; /* DIWSTOP */
    *c++ = 0x0092; *c++ = 0x003C; /* DDFSTRT (HiRes standard) */
    *c++ = 0x0094; *c++ = 0x00D4; /* DDFSTOP (HiRes standard) */
    *c++ = 0x0100; *c++ = (blind_open > 0) ? bpl_on : bpl_off;
    *c++ = 0x0102; *c++ = 0x0000;
    *c++ = 0x0104; *c++ = 0x0000;
    *c++ = 0x0108; *c++ = 0x0000; /* BPL1MOD = 0 */
    *c++ = 0x010A; *c++ = 0x0000; /* BPL2MOD = 0 */
    *c++ = 0x01FC; *c++ = 0x0000;

    for (p = 0; p < 16; p++) {
        *c++ = 0x0180 + p * 2;
        *c++ = master_palette[p];
    }

    /* Top 8-bit Copper accent bar (y = 0..3) */
    *c++ = 0x2C07; *c++ = 0xFFFE;
    *c++ = 0x0180; *c++ = 0x04CF;
    *c++ = 0x2E07; *c++ = 0xFFFE;
    *c++ = 0x0180; *c++ = 0x0002;

    /* Top scroller Copper highlight bar (y = 4..45 -> 0x30..0x59) */
    *c++ = 0x3007; *c++ = 0xFFFE;
    *c++ = 0x0100; *c++ = bpl_on;
    *c++ = 0x0180; *c++ = 0x04CF;
    *c++ = 0x3107; *c++ = 0xFFFE;
    *c++ = 0x0180; *c++ = 0x0FFF;
    *c++ = 0x3207; *c++ = 0xFFFE;
    *c++ = 0x0180; *c++ = 0x0012; /* High-contrast dark navy bar */
    *c++ = 0x0188; *c++ = scroll_grad[0];

    for (p = 0; p < 8; p++) {
        UWORD beam_y = (UWORD)(0x2C + 10 + p * 4);
        *c++ = (UWORD)((beam_y << 8) | 0x0007);
        *c++ = 0xFFFE;
        *c++ = 0x0188;
        *c++ = scroll_grad[p];
    }

    /* Bottom edge of scroller highlight bar + restore COLOR04 for 3D objects */
    *c++ = 0x5807; *c++ = 0xFFFE; /* 0x2C + 44 */
    *c++ = 0x0180; *c++ = 0x0FFF;
    *c++ = 0x5907; *c++ = 0xFFFE; /* 0x2C + 45 */
    *c++ = 0x0180; *c++ = 0x04CF;
    *c++ = 0x5A07; *c++ = 0xFFFE; /* 0x2C + 46 */
    *c++ = 0x0188; *c++ = master_palette[4];
    *c++ = 0x0180; *c++ = sky[0];
    if (blind_open == 0) {
        *c++ = 0x0100; *c++ = bpl_off;
    }

    /* Stepped Copper sky gradient + optional venetian blind slats (y = 46..165) */
    if (blind_open >= 16) {
        UWORD step;
        for (step = 0; step < 10; step++) {
            UWORD beam_y = (UWORD)(0x2C + 46 + step * 12);
            *c++ = (UWORD)((beam_y << 8) | 0x0007);
            *c++ = 0xFFFE;
            *c++ = 0x0180;
            *c++ = sky[step];
        }
    } else {
        /* Venetian blind slats (16px tall) across y = 46..219 */
        for (y_scr = 46; y_scr < 220; y_scr += 16) {
            UWORD beam_y = (UWORD)(0x2C + y_scr);
            if (blind_open > 0) {
                UWORD sky_idx = (UWORD)(((y_scr - 46) * 9) / 120);
                UWORD flr_idx = (y_scr >= 170) ? (UWORD)((y_scr - 170) / 10) : 0;
                UWORD band_col;
                UWORD close_y = (UWORD)(beam_y + blind_open);

                if (sky_idx > 9) sky_idx = 9;
                if (flr_idx > 4) flr_idx = 4;
                band_col = (y_scr < 166) ? sky[sky_idx] : floor_tile_a[flr_idx];

                *c++ = (UWORD)((beam_y << 8) | 0x0007);
                *c++ = 0xFFFE;
                *c++ = 0x0100; *c++ = bpl_on;
                *c++ = 0x0180; *c++ = band_col;
                if (y_scr >= 170) {
                    *c++ = 0x0190; *c++ = floor_tile_b[flr_idx]; /* COLOR08 = Tile B */
                }
                if (close_y < 0x2C + 220) {
                    if (close_y >= 0x100 && !pal_wrapped) {
                        *c++ = 0xFFDF;
                        *c++ = 0xFFFE;
                        pal_wrapped = TRUE;
                    }
                    *c++ = (UWORD)(((close_y & 0xFF) << 8) | 0x0007);
                    *c++ = 0xFFFE;
                    *c++ = 0x0100; *c++ = bpl_off;
                    *c++ = 0x0180; *c++ = 0x0002;
                }
            } else {
                *c++ = (UWORD)((beam_y << 8) | 0x0007);
                *c++ = 0xFFFE;
                *c++ = 0x0100; *c++ = bpl_off;
                *c++ = 0x0180; *c++ = 0x0002;
            }
        }
    }

    if (blind_open >= 16) {
        /* Crisp 8-bit Copper horizon accent bar (y = 166..169 -> 0xD2..0xD5) */
        *c++ = 0xD207; *c++ = 0xFFFE;
        *c++ = 0x0180; *c++ = 0x0FFF;
        *c++ = 0xD307; *c++ = 0xFFFE;
        *c++ = 0x0180; *c++ = 0x04CF;
        *c++ = 0xD407; *c++ = 0xFFFE;
        *c++ = 0x0180; *c++ = 0x026C;

        /* Perspective checkerboard floor depth bands (y = 170..219 -> 0xD6..0xFF) */
        for (p = 0; p < 5; p++) {
            UWORD beam_y = (UWORD)(0xD6 + p * 10);
            *c++ = (UWORD)((beam_y << 8) | 0x0007);
            *c++ = 0xFFFE;
            *c++ = 0x0180; *c++ = floor_tile_a[p];
            *c++ = 0x0190; *c++ = floor_tile_b[p]; /* COLOR08 (Bitplane 3 active) = Tile B */
        }
    }

    /* Bottom Copper divider at Y = 220 (0x2C + 220 = 0x108) */
    if (!pal_wrapped) {
        *c++ = 0xFFDF;
        *c++ = 0xFFFE;
        pal_wrapped = TRUE;
    }
    *c++ = 0x0807; *c++ = 0xFFFE;
    *c++ = 0x0180; *c++ = 0x04CF;
    *c++ = 0x0907; *c++ = 0xFFFE;
    *c++ = 0x0180; *c++ = 0x0FFF;
    *c++ = 0x0A07; *c++ = 0xFFFE;
    *c++ = 0x0180; *c++ = 0x0248;
    *c++ = 0x0B07; *c++ = 0xFFFE;
    *c++ = 0x0100; *c++ = bpl_off;
    *c++ = 0x0180; *c++ = 0x0001;

    *c++ = 0xFFFF;
    *c++ = 0xFFFE;
}

static void LoadSceneAssets(UWORD scene, UBYTE *chip_frames, UBYTE *chip_masks)
{
    if (scene == 0) {
        CopyBytes(logo_frames_data, chip_frames, LOGO_ALL_SZ);
        CopyBytes(logo_masks_data,  chip_masks,  LOGO_MASK_SZ);
    } else if (scene == 1) {
        CopyBytes(cube_frames_data, chip_frames, CUBE_ALL_SZ);
        CopyBytes(cube_masks_data,  chip_masks,  CUBE_MASK_SZ);
    } else {
        CopyBytes(sphere_frames_data, chip_frames, SPHERE_ALL_SZ);
        CopyBytes(sphere_masks_data,  chip_masks,  SPHERE_MASK_SZ);
    }
}

int main(void)
{
    struct View *oldview = NULL;
    UWORD old_dmacon = 0;

    UBYTE *screen[2] = { NULL, NULL };
    UBYTE *chip_scene_frames = NULL;
    UBYTE *chip_scene_masks = NULL;
    UBYTE *chip_floor = NULL;
    UBYTE *chip_parade_frames = NULL;
    UBYTE *chip_parade_masks = NULL;
    UBYTE *chip_mod = NULL;
    UWORD *chip_copper[2] = { NULL, NULL };

    UWORD front = 0;
    UWORD tick = 0;
    UWORD scene = 0;
    UWORD scene_timer = 0;
    UBYTE prev_rmb = 0;

    /* Scene 1 bounce physics (below top scroller y = 46) */
    WORD logo_y_fp = 10 << 4;
    WORD logo_vy = 0;
    UWORD impact_timer = 0;

    /* Parade X positions across 640px screen */
    WORD parade_x[SPR_CONSOLES] = { 20, 150, 280, 410, 540 };

    ULONG max_frames_sz = LOGO_ALL_SZ;
    ULONG max_masks_sz  = LOGO_MASK_SZ;

    if (CUBE_ALL_SZ > max_frames_sz)   max_frames_sz = CUBE_ALL_SZ;
    if (SPHERE_ALL_SZ > max_frames_sz) max_frames_sz = SPHERE_ALL_SZ;
    if (CUBE_MASK_SZ > max_masks_sz)   max_masks_sz  = CUBE_MASK_SZ;
    if (SPHERE_MASK_SZ > max_masks_sz) max_masks_sz  = SPHERE_MASK_SZ;

    GfxBase = (struct GfxBase *)OpenLibrary((CONST_STRPTR)"graphics.library", 0);
    IntuitionBase = (struct IntuitionBase *)OpenLibrary((CONST_STRPTR)"intuition.library", 0);
    if (!GfxBase || !IntuitionBase) {
        goto cleanup;
    }

    screen[0]           = (UBYTE *)AllocMem(SCREEN_TOTAL_SZ, MEMF_CHIP | MEMF_CLEAR);
    screen[1]           = (UBYTE *)AllocMem(SCREEN_TOTAL_SZ, MEMF_CHIP | MEMF_CLEAR);
    chip_scene_frames   = (UBYTE *)AllocMem(max_frames_sz,   MEMF_CHIP | MEMF_CLEAR);
    chip_scene_masks    = (UBYTE *)AllocMem(max_masks_sz,    MEMF_CHIP | MEMF_CLEAR);
    chip_floor          = (UBYTE *)AllocMem(FLOOR_ALL_SZ,    MEMF_CHIP | MEMF_CLEAR);
    chip_parade_frames  = (UBYTE *)AllocMem(SPR_ALL_SZ,      MEMF_CHIP | MEMF_CLEAR);
    chip_parade_masks   = (UBYTE *)AllocMem(SPR_MASK_SZ,     MEMF_CHIP | MEMF_CLEAR);
    chip_mod            = (UBYTE *)AllocMem(MOD_TOTAL_SIZE,  MEMF_CHIP | MEMF_CLEAR);
    chip_copper[0]      = (UWORD *)AllocMem(COPPER_MAX_BYTES,MEMF_CHIP | MEMF_CLEAR);
    chip_copper[1]      = (UWORD *)AllocMem(COPPER_MAX_BYTES,MEMF_CHIP | MEMF_CLEAR);

    if (!screen[0] || !screen[1] || !chip_scene_frames || !chip_scene_masks ||
        !chip_floor || !chip_parade_frames || !chip_parade_masks ||
        !chip_mod || !chip_copper[0] || !chip_copper[1]) {
        goto cleanup;
    }

    CopyBytes(floor_phases_data,  chip_floor,         FLOOR_ALL_SZ);
    CopyBytes(parade_frames_data, chip_parade_frames, SPR_ALL_SZ);
    CopyBytes(parade_masks_data,  chip_parade_masks,  SPR_MASK_SZ);
    CopyBytes(mod_song_data,      chip_mod,           MOD_SONG_SIZE);
    CopyBytes(mod_sample_data,    chip_mod + MOD_SONG_SIZE, MOD_SAMPLE_SIZE);
    LoadSceneAssets(0, chip_scene_frames, chip_scene_masks);

    InitStars();

    oldview = GfxBase->ActiView;
    old_dmacon = custom->dmaconr;

    LoadView(NULL);
    WaitTOF();
    WaitTOF();
    OwnBlitter();
    WaitBlit();

    custom->dmacon = 0x07FF;
    custom->dmacon = DMAF_SETCLR | DMAF_MASTER | DMAF_RASTER | DMAF_COPPER | DMAF_BLITTER;

    if (!mt_install()) { goto cleanup; }
    mt_init((void *)custom, chip_mod, NULL, 0);
    mt_Enable = 1;

    BuildCopperList(chip_copper[front], screen[front], 0, 0);
    custom->cop1lc = (ULONG)chip_copper[front];
    custom->copjmp1 = 0;

    /* Main 50fps demo loop - LMB exits cleanly, RMB skips to next scene */
    while ((ciaa->ciapra & 0x40) != 0) {
        UWORD back = (UWORD)(front ^ 1);
        UWORD blind_open = 16;
        UWORD floor_phase = (UWORD)((tick >> 1) & (FLOOR_PHASES - 1));
        UBYTE rmb_now;

        /* Enable RMB pull-up and read port 1 RMB (bit 10, active low) */
        custom->potgo = 0xFF00;
        rmb_now = ((custom->potinp & 0x0400) == 0) ? 1 : 0;
        if (rmb_now && !prev_rmb && scene_timer < SCENE_FRAMES - TRANS_FRAMES) {
            scene_timer = SCENE_FRAMES - TRANS_FRAMES;
        }
        prev_rmb = rmb_now;

        /* Venetian-blind open/close timing */
        if (scene_timer < TRANS_FRAMES) {
            blind_open = (UWORD)((scene_timer * 16) / TRANS_FRAMES);
        } else if (scene_timer >= SCENE_FRAMES - TRANS_FRAMES) {
            UWORD rem = (UWORD)(SCENE_FRAMES - scene_timer);
            blind_open = (UWORD)((rem * 16) / TRANS_FRAMES);
        }

        /* Clear sky and floor planes 0..2 (plane 3 overwritten by floor) */
        BlitClearBand(screen[back], 0, SKY_H, 0x0F);
        BlitClearBand(screen[back], FLOOR_Y, FLOOR_H, 0x07);

        /* Perspective checkerboard floor (bitplane 3) */
        BlitCopyFloor(screen[back], chip_floor, floor_phase);

        /* Render active scene */
        if (scene == 0) {
            UWORD logo_frame = (UWORD)((tick >> 1) % LOGO_FRAMES);
            UWORD dst_h = LOGO_H;
            WORD draw_y;
            UWORD i;

            /* Gravity bounce physics with squash-and-stretch */
            logo_vy += 2;
            logo_y_fp += logo_vy;
            if (logo_y_fp >= ((SKY_H - LOGO_H - 12) << 4)) {
                logo_y_fp = (SKY_H - LOGO_H - 12) << 4;
                logo_vy = -42;
                impact_timer = 8;
            }
            if (impact_timer > 0) {
                dst_h = (UWORD)(LOGO_H - 12 + (8 - impact_timer));
                impact_timer--;
            } else if (logo_vy < -28 || logo_vy > 28) {
                dst_h = LOGO_H + 6;
            }
            draw_y = (WORD)((logo_y_fp >> 4) + (WORD)(LOGO_H - dst_h));

            BlitLogoBounce(screen[back], chip_scene_frames, chip_scene_masks,
                           logo_frame, draw_y, dst_h);

            /* Cel-animated Retro Hardware Parade on the checkerboard floor */
            for (i = 0; i < SPR_CONSOLES; i++) {
                UWORD anim = (UWORD)(((tick >> 2) + i) & 3);
                WORD hop = (WORD)((sin64[((tick * 3) + i * 13) & 63] > 0) ?
                                  -(sin64[((tick * 3) + i * 13) & 63] >> 2) : 0);
                DrawParadeSprite(screen[back], chip_parade_frames, chip_parade_masks,
                                 i, anim, parade_x[i], (WORD)(184 + hop));
                parade_x[i] -= 2; /* 2 pixels/frame across 640 width */
                if (parade_x[i] < -SPR_W) {
                    parade_x[i] = SCREEN_W;
                }
            }
        } else if (scene == 1) {
            UWORD cube_frame = (UWORD)((tick >> 1) % CUBE_FRAMES);
            UWORD pair = (UWORD)((scene_timer / 140) % 5);
            UWORD left_m = pair;
            UWORD right_m = (UWORD)((pair + 1) % 5);
            UBYTE ay = (UBYTE)((tick * 3) & 255);
            UBYTE ax = (UBYTE)(20 + (sin64[tick & 63] >> 1));

            /* Flanking cel-shaded 3D vector console models scaled for 640px */
            DrawModel3D(screen[back], (UBYTE)left_m,  112, 108, ay, ax);
            DrawModel3D(screen[back], (UBYTE)right_m, 528, 108, (UBYTE)(255 - ay), ax);

            /* Central rotating 3D textured Cube */
            BlitCookieCut(screen[back],
                          chip_scene_frames + (ULONG)cube_frame * CUBE_FRAME_SZ,
                          chip_scene_masks  + (ULONG)cube_frame * CUBE_PLANE_SZ,
                          CUBE_ROW_BYTES, CUBE_H, CUBE_PLANES,
                          (SCREEN_W - CUBE_W) / 2 / 8, 72);
        } else {
            UWORD sph_frame = (UWORD)((tick >> 1) % SPHERE_FRAMES);
            WORD sph_x_byte = (WORD)(30 + (sin64[(tick >> 1) & 63] >> 1)); /* word-aligned byte */
            WORD sph_y = (WORD)(68 + sin64[tick & 63]);

            UpdateAndDrawStars(screen[back]);
            BlitCookieCut(screen[back],
                          chip_scene_frames + (ULONG)sph_frame * SPHERE_FRAME_SZ,
                          chip_scene_masks  + (ULONG)sph_frame * SPHERE_PLANE_SZ,
                          SPHERE_ROW_BYTES, SPHERE_H, SPHERE_PLANES,
                          (WORD)(sph_x_byte & ~1), sph_y);
        }

        UpdateAndDrawScroller(screen[back], tick);
        BuildCopperList(chip_copper[back], screen[back], scene, blind_open);

        WaitVBlank();

        custom->cop1lc = (ULONG)chip_copper[back];
        front = back;

        tick++;
        scene_timer++;
        if (scene_timer >= SCENE_FRAMES) {
            scene_timer = 0;
            scene = (UWORD)((scene + 1) % NUM_SCENES);
            LoadSceneAssets(scene, chip_scene_frames, chip_scene_masks);
        }
    }

    mt_end((void *)custom);
    mt_remove();
    WaitBlit();
    DisownBlitter();

    custom->dmacon = 0x7FFF;
    custom->dmacon = old_dmacon | DMAF_SETCLR;
    custom->cop1lc = (ULONG)GfxBase->copinit;
    custom->copjmp1 = 0;

    LoadView(oldview);
    WaitTOF();
    WaitTOF();
    RethinkDisplay();

cleanup:
    if (chip_copper[1])      FreeMem(chip_copper[1], COPPER_MAX_BYTES);
    if (chip_copper[0])      FreeMem(chip_copper[0], COPPER_MAX_BYTES);
    if (chip_mod)            FreeMem(chip_mod, MOD_TOTAL_SIZE);
    if (chip_parade_masks)   FreeMem(chip_parade_masks, SPR_MASK_SZ);
    if (chip_parade_frames)  FreeMem(chip_parade_frames, SPR_ALL_SZ);
    if (chip_floor)          FreeMem(chip_floor, FLOOR_ALL_SZ);
    if (chip_scene_masks)    FreeMem(chip_scene_masks, max_masks_sz);
    if (chip_scene_frames)   FreeMem(chip_scene_frames, max_frames_sz);
    if (screen[1])           FreeMem(screen[1], SCREEN_TOTAL_SZ);
    if (screen[0])           FreeMem(screen[0], SCREEN_TOTAL_SZ);

    if (IntuitionBase) CloseLibrary((struct Library *)IntuitionBase);
    if (GfxBase)       CloseLibrary((struct Library *)GfxBase);
    return 0;
}
