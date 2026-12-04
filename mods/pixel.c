/* PIXEL modes: low-bit-depth looks on saved photos and the live view, on top of any film.
 *
 *   pixel = 0..6 in HACK.INI, or the PLAY menu's PIXEL row:
 *     0 OFF
 *     1 BW       two tones, black / white
 *     2 RED      two tones, black / red
 *     3 BLUE     two tones, navy / cream
 *     4 AMBER    two tones, brown / amber
 *     5 DITHER   black / white with a 4x4 ordered (Bayer) dither
 *     6 GB GREEN four shades of green, dithered, in 8x8 blocks (about 180x135 "pixels" on a
 *                1440x1080 photo): a handheld-console look
 *
 * The threshold follows the picture: it is the mean brightness of the photo (or live-view frame),
 * so dark and bright scenes both split into two tones. Chroma in GP420 is one U,V per 2x2 block;
 * for two-tone modes it is mixed from the block's light/dark count, so edges stay clean.
 */
#include "fw.h"
#include "mods.h"

typedef unsigned char u8;

#define PIXEL_MODES 7
static int mode;

static const char names[PIXEL_MODES][10] = { "OFF", "BW", "RED", "BLUE", "AMBER", "DITHER", "GB GREEN" };

/* Palette per mode: up to 4 RGB colours, dark to light, and how many are used. */
static const u8 pal_rgb[PIXEL_MODES][4][3] = {
    { { 0 } },
    { { 0, 0, 0 }, { 255, 255, 255 } },
    { { 0, 0, 0 }, { 214, 32, 40 } },
    { { 24, 32, 84 }, { 246, 236, 200 } },
    { { 40, 20, 8 }, { 255, 176, 0 } },
    { { 0, 0, 0 }, { 255, 255, 255 } },
    { { 15, 56, 15 }, { 48, 98, 48 }, { 139, 172, 15 }, { 155, 188, 15 } },
};
static const u8 pal_n[PIXEL_MODES] = { 0, 2, 2, 2, 2, 2, 4 };

/* 4x4 Bayer matrix, 0..15 */
static const u8 bayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };

static u8 py[4], pu[4], pv[4];        /* palette in YUV (U, V offset by 128) */
static unsigned short p565[4];

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static void palette_load(void)
{
    int i;
    for (i = 0; i < pal_n[mode]; i++) {
        int r = pal_rgb[mode][i][0], g = pal_rgb[mode][i][1], b = pal_rgb[mode][i][2];
        int y = (77 * r + 150 * g + 29 * b) >> 8;
        py[i] = (u8)y;
        pu[i] = (u8)clampi(128 + (((b - y) * 144) >> 8), 0, 255);
        pv[i] = (u8)clampi(128 + (((r - y) * 183) >> 8), 0, 255);
        p565[i] = (unsigned short)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
    }
}

int pixel_mode(void) { return mode; }
const char *pixel_name(void) { return names[mode]; }

void pixel_set_mode(int m)
{
    mode = (m % PIXEL_MODES + PIXEL_MODES) % PIXEL_MODES;
    palette_load();
}

void pixel_apply(void)
{
    pixel_set_mode(clampi(cfg_int("pixel", 0), 0, PIXEL_MODES - 1));
    if (mode) log_printf("pixel: %s\r\n", (u32)names[mode]);
}

/* Mean luma of the photo, sampled on every 4th pair of lines and every 4th pixel. */
static int mean_luma(const u8 *buf, int w, int h)
{
    u32 sum = 0, n = 0;
    int pair, x;
    for (pair = 0; pair < h / 2; pair += 4) {
        const u8 *ye = buf + pair * 3 * w;
        for (x = 0; x < w; x += 4) { sum += ye[x]; n++; }
    }
    return n ? (int)(sum / n) : 128;
}

/* Two tones (with optional dither) on the full-resolution GP420 photo. */
static void two_tone(u8 *buf, int w, int h, int thr, int dither)
{
    int pair, x;
    for (pair = 0; pair < h / 2; pair++) {
        u8 *ye = buf + pair * 3 * w, *c = ye + w, *yo = c + w;
        const u8 *be = bayer[(2 * pair) & 3], *bo = bayer[(2 * pair + 1) & 3];
        for (x = 0; x < w; x += 2) {
            int t0 = thr, t1 = thr, t2 = thr, t3 = thr, n;
            if (dither) {
                t0 += (be[x & 3] - 8) * 8;  t1 += (be[(x + 1) & 3] - 8) * 8;
                t2 += (bo[x & 3] - 8) * 8;  t3 += (bo[(x + 1) & 3] - 8) * 8;
            }
            n = (ye[x] >= t0) + (ye[x + 1] >= t1) + (yo[x] >= t2) + (yo[x + 1] >= t3);
            ye[x]     = py[ye[x] >= t0];
            ye[x + 1] = py[ye[x + 1] >= t1];
            yo[x]     = py[yo[x] >= t2];
            yo[x + 1] = py[yo[x + 1] >= t3];
            c[x]     = (u8)((pu[0] * (4 - n) + pu[1] * n) >> 2);
            c[x + 1] = (u8)((pv[0] * (4 - n) + pv[1] * n) >> 2);
        }
    }
}

/* Four shades in BxB blocks, dithered by block position, levels spread around the mean. */
static void blocks4(u8 *buf, int w, int h, int mean, int bs)
{
    int by, bx, pair, x;
    for (by = 0; by + bs <= h; by += bs) {
        for (bx = 0; bx + bs <= w; bx += bs) {
            u32 sum = 0;
            int lvl, avg;
            for (pair = by / 2; pair < (by + bs) / 2; pair++) {
                const u8 *ye = buf + pair * 3 * w, *yo = ye + 2 * w;
                for (x = bx; x < bx + bs; x++) sum += ye[x] + yo[x];
            }
            avg = (int)(sum / (u32)(bs * bs));
            /* level 0..3 in 1/32 steps: the mean maps to 1.5, one level per 48 of brightness,
               +/- half a level of ordered dither by block position */
            lvl = clampi(((avg - mean) * 32 / 48 + 48 + (bayer[(by / bs) & 3][(bx / bs) & 3] - 8) * 2) >> 5, 0, 3);
            for (pair = by / 2; pair < (by + bs) / 2; pair++) {
                u8 *ye = buf + pair * 3 * w, *c = ye + w, *yo = c + w;
                for (x = bx; x < bx + bs; x += 2) {
                    ye[x] = ye[x + 1] = yo[x] = yo[x + 1] = py[lvl];
                    c[x] = pu[lvl];
                    c[x + 1] = pv[lvl];
                }
            }
        }
    }
}

/* Called from film_capture() before the border; returns 1 if it changed the photo. */
int pixel_capture(u8 *buf, int w, int h)
{
    int mean;
    if (!mode) return 0;
    mean = mean_luma(buf, w, h);
    if (pal_n[mode] == 4) blocks4(buf, w, h, mean, 8);
    else two_tone(buf, w, h, mean, mode == 5);
    return 1;
}

/* Live view: the same look on the visible 112x80 of the RGB565 preview. */
void pixel_preview(unsigned short *frame)
{
    int y, x, mean;
    u32 sum = 0;
    if (!mode) return;
    for (y = 0; y < 80; y += 2)
        for (x = 24; x < 136; x += 2) {
            unsigned p = frame[y * 160 + x];
            sum += (77 * ((p >> 8) & 0xF8) + 150 * ((p >> 3) & 0xFC) + 29 * ((p << 3) & 0xF8)) >> 8;
        }
    mean = (int)(sum / (40 * 56));
    for (y = 0; y < 80; y++) {
        unsigned short *row = frame + y * 160;
        for (x = 24; x < 136; x++) {
            unsigned p = row[x];
            int l = (77 * ((p >> 8) & 0xF8) + 150 * ((p >> 3) & 0xFC) + 29 * ((p << 3) & 0xF8)) >> 8;
            int d = bayer[y & 3][x & 3] - 8;
            if (pal_n[mode] == 4) {
                int lvl = clampi(((l - mean) * 32 / 48 + 48 + d * 2) >> 5, 0, 3);
                row[x] = p565[lvl];
            } else {
                row[x] = p565[l >= mean + (mode == 5 ? d * 8 : 0)];
            }
        }
    }
}
