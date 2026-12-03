/* Extras (test bundle): hidden firmware features and per-photo effects.
 *
 * Settings in HACK.INI (all default to off / camera behaviour):
 *   stamp = on|off        photo date stamp: the firmware's own code (capture finish draws it when
 *                         settings byte +0x52 is set; +0x53 is the date format 0..2). The clock is
 *                         not set here, so it shows whatever the camera's clock says.
 *   stamp_format = 0..2   date order for the stamp
 *   burst = on|off        the firmware's burst shot (settings byte +0x14): after each capture photo
 *                         mode re-fires the shutter, up to 5 photos per press, card required
 *   lottery = 0..6        random exposure per photo, up to +/- this many 1/3 stops, applied to the
 *                         saved photo's luma (digital, no shutter lag); the border shows the value
 *   grain = 0..64         film grain strength on saved photos
 *   timing_log = on|off   write C:\HACKTIME.TXT with the ticks each capture spent in the mods
 *                         (ticks are about 1/100 s), written from photo mode's message loop
 *
 * Like language.c, the settings bytes are only set in RAM; nothing marks them for saving.
 */
#include "fw.h"
#include "mods.h"

#define fw_ticks ((u32 (*)(void))FW_TICKS)
#define SET(off) (*(volatile unsigned char *)(FW_SETTINGS + (off)))

typedef unsigned char u8;

static int lottery, grain, timing;
static u32 seed;

/* 2^(t/3 / 2.2) in 1/256: exposure change of t thirds of a stop, on gamma-encoded luma. */
static const unsigned short ev_gain[13] = { 136, 151, 168, 187, 208, 230, 256, 284, 316, 351, 390, 433, 481 };

static u8 lut[256];
static u8 clamp_tab[768];

/* Timing of the last captures, flushed to the card from photo mode's message loop. */
static char tlog[1600];
static int tlen, tpending, tcount;
static u32 t_fx;

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static u32 rnd(void)
{
    seed = seed * 1103515245u + 12345u;
    return seed;
}

u32 extras_ticks(void)
{
    return fw_ticks();
}

void extras_apply(void)
{
    int v, i;

    v = cfg_int("stamp", -1);
    if (v >= 0) {
        SET(0x52) = v ? 1 : 0;
        log_printf("extras: date stamp %s\r\n", v ? (u32)"on" : (u32)"off");
    }
    v = cfg_int("stamp_format", -1);
    if (v >= 0 && v <= 2) SET(0x53) = (u8)v;
    v = cfg_int("burst", -1);
    if (v >= 0) {
        SET(0x14) = v ? 1 : 0;
        log_printf("extras: burst %s\r\n", v ? (u32)"on" : (u32)"off");
    }
    lottery = clampi(cfg_int("lottery", 0), 0, 6);
    grain = clampi(cfg_int("grain", 0), 0, 64);
    timing = cfg_int("timing_log", 0);
    for (i = 0; i < 768; i++) clamp_tab[i] = (u8)clampi(i - 256, 0, 255);
    seed = fw_ticks() ^ 0x5DEECE66u;
    if (lottery) log_printf("extras: random exposure up to +/-%d/3 stop\r\n", lottery);
    if (grain) log_printf("extras: grain %d\r\n", grain);
    if (timing) log_printf("extras: timing log to HACKTIME.TXT\r\n");
}

/* "+2/3", "-1 1/3", "+2", "0" for t thirds of a stop. */
static void ev_text(char *buf, int t)
{
    int a = t < 0 ? -t : t;
    const char *sign = t < 0 ? "-" : "+";
    if (!t) fw_sprintf(buf, "0 EV");
    else if (a % 3 == 0) fw_sprintf(buf, "%s%d EV", (u32)sign, a / 3);
    else if (a < 3) fw_sprintf(buf, "%s%d/3 EV", (u32)sign, a % 3);
    else fw_sprintf(buf, "%s%d %d/3", (u32)sign, a / 3, a % 3);
}

/* Called from film_capture() with the full-size GP420 photo (3*w bytes per 2 lines:
   even luma, chroma, odd luma) before the border is drawn. note gets text for the border. */
void extras_capture(u8 *buf, int w, int h, char *note)
{
    int pair, x, t = 0;
    const u8 *cl = clamp_tab + 256;

    if (lottery) {
        u32 r = rnd() ^ fw_ticks();
        t = (int)((r >> 16) % (u32)(2 * lottery + 1)) - lottery;
        ev_text(note, t);
    }
    if (!t && !grain) {
        t_fx = 0;
        return;
    }
    if (t) {
        int g = ev_gain[t + 6], i;
        for (i = 0; i < 256; i++) lut[i] = (u8)clampi((i * g + 128) >> 8, 0, 255);
    }
    for (pair = 0; pair < h / 2; pair++) {
        u8 *ye = buf + pair * 3 * w, *yo = ye + 2 * w;
        if (t) {
            for (x = 0; x < w; x++) {
                ye[x] = lut[ye[x]];
                yo[x] = lut[yo[x]];
            }
        }
        if (grain) {
            for (x = 0; x < w; x += 2) {
                u32 s = rnd();
                ye[x]     = cl[ye[x]     + (((int)(s & 0xFF) - 128) * grain >> 7)];
                ye[x + 1] = cl[ye[x + 1] + (((int)((s >> 8) & 0xFF) - 128) * grain >> 7)];
                yo[x]     = cl[yo[x]     + (((int)((s >> 16) & 0xFF) - 128) * grain >> 7)];
                yo[x + 1] = cl[yo[x + 1] + (((int)(s >> 24) - 128) * grain >> 7)];
            }
        }
    }
    t_fx = 1;
}

/* Called at the end of film_capture() with the ticks at its start. */
void extras_capture_done(u32 t0)
{
    u32 t1 = fw_ticks();
    if (!timing || tlen > (int)sizeof(tlog) - 96) return;
    tlen += fw_sprintf(tlog + tlen, "%3d  capture hook %d ticks  effects %s  stamp font 0x%08x\r\n",
                       tcount++, t1 - t0, t_fx ? (u32)"on" : (u32)"off", RAM32(FW_STAMP_FONT_PTR));
    tpending = 1;
}

/* Called from photo mode's message loop (mods/keys.c), outside the capture path. */
void extras_idle(void)
{
    int fd;
    if (!tpending) return;
    tpending = 0;
    fd = fw_open("C:\\HACKTIME.TXT", O_CREATE_TRUNC_RW);
    if (fd < 0) return;
    fw_write(fd, tlog, tlen);
    fw_delay(5);
    fw_close(fd);
}

int extras_active(void)
{
    return timing;
}

/* Getters and setters for the PLAY menu (mods/film.c). Changes apply to the next photo; the
   menu writes them to HACK.INI when it closes. */
int extras_burst(void) { return SET(0x14) != 0; }
void extras_set_burst(int on) { SET(0x14) = on ? 1 : 0; }
int extras_lottery(void) { return lottery; }
void extras_set_lottery(int thirds) { lottery = clampi(thirds, 0, 6); }
int extras_grain(void) { return grain; }
void extras_set_grain(int strength) { grain = clampi(strength, 0, 64); }
