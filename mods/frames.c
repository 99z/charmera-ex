/* Stock photo frames: the four frames of the stock firmware's filter modes 4-7, as border
 * choices for any film.
 *
 * The frames are in the resource pack (both builds carry the same pack):
 *   F_<f>_<band>.GPZP  f = 0..3, band = 0..2: an 800x600 GP420 frame in three bands of 800x200
 *                      (240,000 bytes each once unpacked). Luma 140 marks the see-through part.
 *   PV0<f>.GPZP        the matching 112x80 RGB565 live-view overlay; 0x8C71 (140,140,140) is
 *                      see-through.
 * They are loaded the way the stock frame code does it (0xeab4): open by name (0x1310), size
 * (0x173c), read into a buffer (0x1520), unpack with the image decoder (0xfb8, the data starts
 * after the 4-byte "GPZP" tag). The stock code drew the 800x600 frame on an 800x600 photo; here
 * it is scaled (nearest pixel) to the photo's size, band by band, so one 240 KB buffer is enough.
 *
 *   0 STRIP     dark film strip, "CHARMERA 3 KODAK" along the top
 *   1 DESKTOP   a retro Kodak paint-program window
 *   2 STICKERS  pixel-art stickers: hearts, film cans, sparkles, a Charmera
 *   3 1987      a yellow Kodak camera and rainbow stripes
 */
#include "fw.h"
#include "mods.h"

typedef unsigned char u8;

#define res_open  ((int (*)(const char *name))FW_RES_OPEN)          /* index, 0xffff = missing */
#define res_size  ((int (*)(int id))FW_RES_SIZE)
#define res_read  ((int (*)(int id, void *dst, int len))FW_RES_READ) /* 0 = done */
#define fw_decode ((int (*)(const void *src, void *dst))FW_IMG_DECODE)
#define fw_free   ((void (*)(void *p))FW_FREE)

#define SRC_W      800
#define SRC_H      600
#define BAND_H     200
#define BAND_BYTES (SRC_W * BAND_H * 3 / 2)
#define KEY_Y      140
#define PV_W       112
#define PV_BYTES   (PV_W * PREVIEW_H * 2)
#define PV_KEY     0x8C71

static const char names[FRAMES][9] = { "STRIP", "DESKTOP", "STICKERS", "1987" };

const char *frames_name(int f) { return names[f]; }

/* Unpacks a resource into dst; returns the unpacked size, or -1. */
static int load(const char *name, void *dst)
{
    int id = res_open(name), size, n = -1;
    u8 *src;
    if ((id & 0xFFFF) == 0xFFFF) return -1;
    id = (short)id;
    size = res_size(id);
    if (size < 8) return -1;
    src = fw_malloc((u32)size);
    if (!src) return -1;
    if (res_read(id, src, size) == 0) n = fw_decode(src + 4, dst);
    fw_free(src);
    return n;
}

/* Draws frame f (0..FRAMES-1) into the GP420 photo; returns 1 if it was drawn. */
int frames_capture(u8 *buf, int w, int h, int f)
{
    u8 *band;
    int b, y, x, step = (SRC_W << 16) / w;
    char name[20];

    band = fw_malloc(BAND_BYTES);
    if (!band) {
        log_printf("frames: no memory for frame %d\r\n", f);
        return 0;
    }
    for (b = 0; b < 3; b++) {
        int y0 = (b * h / 3) & ~1, y1 = b == 2 ? h : ((b + 1) * h / 3) & ~1;
        fw_sprintf(name, "F_%d_%03d.GPZP", f, b);
        if (load(name, band) != BAND_BYTES) {
            log_printf("frames: %s did not load\r\n", (u32)name);
            break;
        }
        for (y = y0; y < y1; y++) {
            int sy = y * SRC_H / h - b * BAND_H, fx;
            const u8 *srow, *sl, *sc;
            u8 *trip = buf + 3 * w * (y >> 1), *dl = trip + ((y & 1) ? 2 * w : 0), *dc = trip + w;
            if (sy < 0) sy = 0;
            if (sy >= BAND_H) sy = BAND_H - 1;
            srow = band + 3 * SRC_W * (sy >> 1);
            sl = srow + ((sy & 1) ? 2 * SRC_W : 0);
            sc = srow + SRC_W;
            for (x = 0, fx = 0; x < w; x++, fx += step) {
                int sx = fx >> 16;
                u8 l = sl[sx];
                if (l == KEY_Y) continue;
                dl[x] = l;
                if (!(y & 1) && !(x & 1)) {
                    dc[x] = sc[sx & ~1];
                    dc[x + 1] = sc[(sx & ~1) + 1];
                }
            }
        }
    }
    fw_free(band);
    return b == 3;
}

/* Live view: the frame's own small overlay on the visible 112x80. It is loaded when the frame
   changes and kept. */
static unsigned short *pv;
static int pv_frame = -1, pv_ok;

void frames_preview(unsigned short *frame, int f)
{
    int x, y;
    if (f != pv_frame) {
        char name[16];
        pv_frame = f;
        pv_ok = 0;
        if (!pv) pv = fw_malloc(PV_BYTES);
        if (!pv) return;
        fw_sprintf(name, "PV0%02d.GPZP", f);
        pv_ok = load(name, pv) == PV_BYTES;
    }
    if (!pv_ok) return;
    for (y = 0; y < PREVIEW_H; y++) {
        const unsigned short *s = pv + y * PV_W;
        unsigned short *d = frame + y * PREVIEW_W + PREVIEW_X0;
        for (x = 0; x < PV_W; x++)
            if (s[x] != PV_KEY) d[x] = s[x];
    }
}
