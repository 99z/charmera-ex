/* UI colour themes: solid colours and patterns for the camera's yellow UI.
 *
 * The camera's UI is yellow (0xF609 = 247,195,74) with orange selection bars (0xFBE4). The colour
 * comes from two places:
 *   - images in the resource pack ("GPZP": raw deflate of RGB565), unpacked by the decoder at
 *     FW_IMG_DECODE every time a screen is drawn (they are read from flash, not from RAM). Four UI
 *     call sites are redirected to theme_decode(), which recolours the unpacked pixels;
 *   - the background of the settings-style screens and the date screen: 160x80 filled with the
 *     word 0xF609F609 (literals at FW_UI_FILL_1/2) by the word-fill routine 0x4ac, from seven
 *     call sites. They are redirected to theme_fill(), which paints the theme (patterns
 *     included). The two literals are also set to the theme's main colour, so a fill from a path
 *     not hooked still gets the theme's colour.
 *
 * Recolouring: a pixel is themed if it is saturated yellow/orange (hue 20..65 degrees); greys,
 * black, white and other colours (icons, photos, text) are left alone. Orange pixels (hue below
 * 33: selection bars) take the theme's accent colour, the rest its "paint", which may depend on
 * the pixel's position (patterns). Each pixel keeps its hue, saturation and brightness relative
 * to the stock yellow (or orange), so edges and shading survive.
 *
 * Positions are known for images whose size identifies their width (full-screen 160x80 ones,
 * the 320x240 browse background, ...); elsewhere patterns use their main colour.
 *
 * HACK.INI:  theme = stock | azure | mint | sakura | grape | cherry | silver | gb-green |
 *                    rainbow | sunset | candy | polka | gingham     (or its number)
 *            ui_hue = 0..359  without theme: one solid colour at that hue (older setting)
 * THEME on the Settings page (in place of FORMAT, see below) switches to the next theme on each
 * press; settings_theme = off keeps FORMAT there instead.
 *
 * Screens drawn before the card is read (boot logo) or with no card (the webcam screen) are not
 * recoloured: the payload is not loaded yet / at all.
 */
#include "fw.h"
#include "mods.h"

typedef unsigned char u8;

#define fw_decode ((int (*)(const void *src, void *dst))FW_IMG_DECODE)
#define fw_fill   ((void (*)(void *dst, u32 word, int bytes))FW_WORD_FILL)

#define HUE_UNIT  256                     /* 256 per 60 degrees, 1536 per turn */
#define TURN      (6 * HUE_UNIT)
#define BAND_LO   (20 * TURN / 360)
#define BAND_HI   (65 * TURN / 360)
#define SPLIT     (33 * TURN / 360)       /* below: orange accent */
/* HSV of the stock colours (h in hue units, s and v 0..255) */
#define YEL_H 179
#define YEL_S 178
#define YEL_V 247
#define ORA_H 106
#define ORA_S 222
#define ORA_V 255
#define SCREEN_W 160
#define SCREEN_H 80

enum { K_STOCK, K_SOLID, K_RAINBOW, K_GRADIENT, K_STRIPES, K_DOTS, K_GINGHAM };

struct theme {
    char name[9];
    u8 kind;
    u8 c1[3], c2[3], acc[3];    /* main colour, second colour (patterns), selection accent */
};

static const struct theme themes[THEMES] = {
    { "STOCK",    K_STOCK,    {   0,   0,   0 }, {   0,   0,   0 }, {   0,   0,   0 } },
    { "AZURE",    K_SOLID,    {  74, 175, 247 }, {   0,   0,   0 }, {  33, 226, 255 } },
    { "MINT",     K_SOLID,    { 120, 220, 170 }, {   0,   0,   0 }, {  40, 160, 120 } },
    { "SAKURA",   K_SOLID,    { 245, 172, 198 }, {   0,   0,   0 }, { 230,  90, 140 } },
    { "GRAPE",    K_SOLID,    { 190, 160, 240 }, {   0,   0,   0 }, { 130,  80, 210 } },
    { "CHERRY",   K_SOLID,    { 240, 100, 110 }, {   0,   0,   0 }, { 170,  30,  60 } },
    { "SILVER",   K_SOLID,    { 185, 188, 196 }, {   0,   0,   0 }, { 120, 150, 200 } },
    { "GB GREEN", K_SOLID,    { 155, 188,  15 }, {   0,   0,   0 }, {  90, 140,  40 } },
    { "RAINBOW",  K_RAINBOW,  { 250, 170, 200 }, {   0,   0,   0 }, { 150, 140, 250 } },
    { "SUNSET",   K_GRADIENT, { 255, 190,  90 }, { 230, 120, 200 }, { 150,  90, 220 } },
    { "CANDY",    K_STRIPES,  { 250, 150, 190 }, { 255, 215, 230 }, { 220,  60, 120 } },
    { "POLKA",    K_DOTS,     { 110, 200, 220 }, { 255, 255, 255 }, { 240, 120, 150 } },
    { "GINGHAM",  K_GINGHAM,  { 230,  95,  95 }, { 255, 225, 220 }, { 200,  40,  50 } },
};
static const char theme_words[THEMES][9] = {
    "stock", "azure", "mint", "sakura", "grape", "cherry", "silver", "gb-green",
    "rainbow", "sunset", "candy", "polka", "gingham",
};

static int current;                 /* index into themes */
static int custom_hue = -1;         /* ui_hue without a theme */
static struct theme custom;         /* the solid theme made from ui_hue */
static const struct theme *th;      /* active theme, 0 = stock */
static int acc_h, acc_s, acc_v;     /* accent in HSV */

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static void to_hsv(int R, int G, int B, int *h, int *s, int *v)
{
    int mx = R > G ? (R > B ? R : B) : (G > B ? G : B);
    int mn = R < G ? (R < B ? R : B) : (G < B ? G : B);
    int c = mx - mn, hh;
    *v = mx;
    *s = mx ? c * 255 / mx : 0;
    if (!c) { *h = 0; return; }
    if (mx == R) hh = (G - B) * HUE_UNIT / c;
    else if (mx == G) hh = 2 * HUE_UNIT + (B - R) * HUE_UNIT / c;
    else hh = 4 * HUE_UNIT + (R - G) * HUE_UNIT / c;
    *h = hh < 0 ? hh + TURN : hh;
}

static unsigned short from_hsv(int h, int s, int v)
{
    int c = v * s / 255, mx = v, mn = v - c, f = h & (HUE_UNIT - 1);
    int rise = mn + c * f / HUE_UNIT, fall = mx - c * f / HUE_UNIT, R, G, B;
    switch (h / HUE_UNIT) {
    case 0:  R = mx;   G = rise; B = mn;   break;
    case 1:  R = fall; G = mx;   B = mn;   break;
    case 2:  R = mn;   G = mx;   B = rise; break;
    case 3:  R = mn;   G = fall; B = mx;   break;
    case 4:  R = rise; G = mn;   B = mx;   break;
    default: R = mx;   G = mn;   B = fall; break;
    }
    return (unsigned short)(((R & 0xF8) << 8) | ((G & 0xFC) << 3) | (B >> 3));
}

/* Patterns are a palette of up to PAL paints (HSV), made when the theme is chosen, and an index
   per position; recoloured pixels are cached per palette entry, so a screen costs a few dozen
   colour conversions, not one per pixel. */
#define PAL 48
static u8 pal_n;
static short pal_h[PAL];
static u8 pal_s[PAL], pal_v[PAL];
static unsigned short fill_out[PAL];   /* 0xF609 recoloured per entry, 0 = not yet */
static u8 fill_ok[PAL];

static void pal_add(int R, int G, int B)
{
    int h, s, v;
    to_hsv(R, G, B, &h, &s, &v);
    pal_h[pal_n] = (short)h; pal_s[pal_n] = (u8)s; pal_v[pal_n] = (u8)v;
    pal_n++;
}

static void palette_make(void)
{
    const u8 *a = th->c1, *b = th->c2;
    int i;
    pal_n = 0;
    pal_add(a[0], a[1], a[2]);                  /* entry 0: main colour, used where x is unknown */
    switch (th->kind) {
    case K_RAINBOW:                             /* PAL - 1 pastel hues */
        for (i = 1; i < PAL; i++) {
            unsigned short p = from_hsv((i - 1) * TURN / (PAL - 1), 110, 250);
            pal_add((p >> 8) & 0xF8, (p >> 3) & 0xFC, (p << 3) & 0xF8);
        }
        break;
    case K_GRADIENT:                            /* one entry per 2 lines */
        for (i = 0; i < SCREEN_H / 2; i++) {
            int t = 2 * i, u = SCREEN_H - 2 - t;
            pal_add((a[0] * u + b[0] * t) / (SCREEN_H - 2), (a[1] * u + b[1] * t) / (SCREEN_H - 2),
                    (a[2] * u + b[2] * t) / (SCREEN_H - 2));
        }
        break;
    case K_STRIPES: case K_DOTS:
        pal_add(b[0], b[1], b[2]);
        break;
    case K_GINGHAM:
        pal_add(b[0], b[1], b[2]);
        pal_add((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, (a[2] + b[2]) / 2);
        break;
    }
    for (i = 0; i < PAL; i++) fill_ok[i] = 0;
}

/* Palette entry of the paint at (x, y); x < 0: position unknown. Shifts and multiplies only. */
static int paint_index(int x, int y)
{
    if (x < 0) return 0;
    switch (th->kind) {
    case K_RAINBOW:  return 1 + ((x * 77 >> 8) + (y * 85 >> 8)) % (PAL - 1);   /* x*0.3 + y/3 */
    case K_GRADIENT: return 1 + (y >> 1 < SCREEN_H / 2 ? y >> 1 : SCREEN_H / 2 - 1);
    case K_STRIPES:  return ((x + y) >> 3) & 1;
    case K_DOTS: {   /* dots about 7 pixels across on a 16-pixel grid, rows shifted half a cell */
        int dx = ((x + ((y >> 4) & 1) * 8) & 15) - 8, dy = (y & 15) - 8;
        return dx * dx + dy * dy <= 13;
    }
    case K_GINGHAM: {   /* 6-pixel checks: both bands = main colour, one = mix, none = second */
        int n = ((x * 43 >> 8) & 1) + ((y * 43 >> 8) & 1);
        return n == 2 ? 0 : n ? 2 : 1;
    }
    }
    return 0;
}

/* Recolours one RGB565 pixel with paint entry k. */
static unsigned short memo_p = 0xFFFF, memo_out;
static int memo_k = -1;

static unsigned short remap(unsigned short p, int k)
{
    int r = (p >> 11) & 31, g = (p >> 5) & 63, b = p & 31;
    int R = r << 3 | r >> 2, G = g << 2 | g >> 4, B = b << 3 | b >> 2;
    int h, s, v, th_h, th_s, th_v, ref_h, ref_s, ref_v;
    int mx = R > G ? (R > B ? R : B) : (G > B ? G : B);
    int mn = R < G ? (R < B ? R : B) : (G < B ? G : B);

    if (mx - mn < 40 || (mx - mn) * 4 < mx) return p;      /* grey-ish: leave alone */
    if (p == memo_p && k == memo_k) return memo_out;
    to_hsv(R, G, B, &h, &s, &v);
    memo_p = p; memo_k = k; memo_out = p;
    if (h < BAND_LO || h > BAND_HI) return p;               /* not yellow/orange */
    if (h < SPLIT) {
        th_h = acc_h; th_s = acc_s; th_v = acc_v;
        ref_h = ORA_H; ref_s = ORA_S; ref_v = ORA_V;
    } else {
        th_h = pal_h[k]; th_s = pal_s[k]; th_v = pal_v[k];
        ref_h = YEL_H; ref_s = YEL_S; ref_v = YEL_V;
    }
    h = th_h + h - ref_h;
    if (h < 0) h += TURN;
    if (h >= TURN) h -= TURN;
    memo_out = from_hsv(h, clampi(th_s * s / ref_s, 0, 255), clampi(th_v * v / ref_v, 0, 255));
    return memo_out;
}

/* Width of an unpacked image from its size in bytes, for the ones whose layout is known;
   0 = unknown. */
static int image_width(int n)
{
    switch (n) {
    case 160 * 80 * 2:  case 160 * 24 * 2: case 160 * 48 * 2: case 160 * 144 * 2: return 160;
    case 320 * 240 * 2: return 320;
    case 128 * 256 * 2: return 128;
    }
    return 0;
}

/* Replaces the UI's calls of the image decoder: unpack, then recolour the n bytes of RGB565.
   The output buffer may not be 2-byte aligned, so pixels are accessed as bytes. */

static int theme_decode(const void *src, unsigned char *dst)
{
    int n = fw_decode(src, dst), i, w, x = -1, y = 0;
    if (n <= 0 || !th) return n;
    w = th->kind == K_SOLID ? 0 : image_width(n);
    if (w) x = 0;
    for (i = 0; i + 1 < n; i += 2) {
        unsigned short p = (unsigned short)(dst[i] | dst[i + 1] << 8), q;
        q = remap(p, paint_index(x, y));
        dst[i] = (unsigned char)q;
        dst[i + 1] = (unsigned char)(q >> 8);
        if (w && ++x == w) { x = 0; y++; }
    }
    return n;
}

/* Replaces the background fills (word fill of 160x80 RGB565 with the yellow word, or the theme
   colour the literal now holds). Only those calls are redirected here, so the stock yellow is
   painted whatever the word says. */
#define STOCK_FILL 0xF609F609u
static void theme_fill(void *dst, u32 word, int bytes)
{
    unsigned short *d = dst, p = (unsigned short)STOCK_FILL;
    int i, x = 0, y = 0;
    if (!th) word = STOCK_FILL;
    if (!th || bytes != SCREEN_W * SCREEN_H * 2) {
        fw_fill(dst, word, bytes);
        return;
    }
    if (th->kind == K_SOLID) {
        p = remap(p, 0);
        fw_fill(dst, (u32)p << 16 | p, bytes);
        return;
    }
    for (i = 0; i < SCREEN_W * SCREEN_H; i++) {
        int k = paint_index(x, y);
        if (!fill_ok[k]) { fill_out[k] = remap(p, k); fill_ok[k] = 1; }
        d[i] = fill_out[k];
        if (++x == SCREEN_W) { x = 0; y++; }
    }
}

static u32 arm_bl(u32 addr, u32 target)
{
    return 0xEB000000u | (((target - (addr + 8)) >> 2) & 0x00FFFFFFu);
}

/* The yellow fill literals: the theme's main colour once the hooks are in (theme_apply). */
static int literals_on;
static void set_literals(void)
{
    u32 w = STOCK_FILL;
    if (!literals_on) return;
    if (th) {
        unsigned short p = remap((unsigned short)STOCK_FILL, 0);
        w = (u32)p << 16 | p;
    }
    RAM32(FW_UI_FILL_1) = w;
    RAM32(FW_UI_FILL_2) = w;
}

/* Makes theme t (0..THEMES-1) active; screens use it the next time they are drawn. */
void theme_set(int t)
{
    current = (t % THEMES + THEMES) % THEMES;
    th = themes[current].kind == K_STOCK ? 0 : &themes[current];
    if (th) {
        to_hsv(th->acc[0], th->acc[1], th->acc[2], &acc_h, &acc_s, &acc_v);
        palette_make();
    }
    memo_p = 0xFFFF;
    set_literals();
}

int theme_get(void) { return current; }
const char *theme_name(void) { return th == &custom ? "CUSTOM" : themes[current].name; }
const char *theme_word(void) { return theme_words[current]; }

/* Colour for the PLAY menu's text: the theme's main colour, 0 for stock. */
unsigned short theme_text_colour(void)
{
    if (!th) return 0;
    return (unsigned short)(((th->c1[0] & 0xF8) << 8) | ((th->c1[1] & 0xFC) << 3) | (th->c1[2] >> 3));
}

/* THEME on the Settings page, in place of FORMAT (setting settings_theme, on by default).
 *
 * The page (screen 0x10d) lists its rows as string ids at FW_SETTINGS_ITEMS: 0x90 PHOTO,
 * 0x91 VIDEO, 0x8d/0x8e/0x8f YMD/DMY/MDY, 0x92 SET DATE, 0x38 FORMAT (alone on page 2). Rows are
 * handled by FW_SETTINGS_HANDLER(item, phase, ...), where item[7] is the row's id and phase 1
 * is OK pressed; PHOTO and VIDEO toggle there and return 0xff, which makes the menu engine
 * (0x1a260) redraw the page. The text of an id comes from FW_STR_LOOKUP(language, id): a
 * malloc'd string, one byte per character in language 0, 16-bit otherwise; the two callers
 * (the text drawer 0x24bb8 and the width measurer 0x23900) free it.
 *
 * FORMAT's id in the list becomes THEME_ITEM, an unused id. Its text comes from theme_str();
 * OK on it switches to the next theme, saves it, and returns 0xff like PHOTO, so the page is
 * redrawn at once in the new theme. The handler's entry is hooked with a trampoline (its first
 * two instructions, then a jump back), since 28 places call it. */
#define THEME_ITEM   0x9B
#define FORMAT_ITEM  0x38
#define LDR_PC_PC_M4 0xE51FF004u          /* ldr pc, [pc, #-4] */
#define fw_str_lookup ((unsigned long long (*)(int lang, int id, u32 r2, u32 r3))FW_STR_LOOKUP)
typedef char *(*settings_fn)(unsigned short *item, int phase, char *p3, u32 r3);
static u32 settings_tramp[4];

static unsigned long long theme_str(int lang, int id, u32 r2, u32 r3)
{
    char text[24];
    int n, i;
    if (id != THEME_ITEM) return fw_str_lookup(lang, id, r2, r3);
    fw_sprintf(text, "THEME: %s", (u32)theme_name());
    for (n = 0; text[n]; n++) ;
    if (lang == 0) {
        char *b = fw_malloc((u32)n + 1);
        if (!b) return (unsigned long long)id << 32;
        for (i = 0; i <= n; i++) b[i] = text[i];
        return (unsigned long long)id << 32 | (u32)b;
    } else {
        unsigned short *b = fw_malloc(2 * ((u32)n + 1));
        if (!b) return (unsigned long long)id << 32;
        for (i = 0; i <= n; i++) b[i] = (unsigned char)text[i];
        return (unsigned long long)id << 32 | (u32)b;
    }
}

/* The page is redrawn over the screen being drawn without clearing it first (PHOTO/VIDEO never
   change their text), so the old label would show under the new one: clear it to the new
   theme's background first. */
static void clear_page(void)
{
    u32 state = RAM32(FW_UI_STATE_LIT), *buf;
    if (!state || (state & 3)) return;
    buf = (u32 *)RAM32(state + 0x18);
    if (!buf || ((u32)buf & 3) || !buf[0]) return;
    theme_fill((void *)(buf[0] + buf[1]), STOCK_FILL, SCREEN_W * SCREEN_H * 2);
}

static char *theme_settings(unsigned short *item, int phase, char *p3, u32 r3)
{
    if (item[7] == THEME_ITEM) {
        if (phase == 1) {                   /* OK: next theme, saved, page redrawn */
            theme_set(theme_get() + 1);
            cfg_set("theme", theme_word());
            clear_page();
            return (char *)0xFF;
        }
        if (phase == 0) return p3;          /* drawn by the page, as FORMAT is */
    }
    return ((settings_fn)settings_tramp)(item, phase, p3, r3);
}

static int settings_row(void)
{
    volatile unsigned char *row = (volatile unsigned char *)(FW_SETTINGS_ITEMS + 6);
    if (*row != FORMAT_ITEM || RAM32(FW_SETTINGS_HANDLER) != 0xE92D4FF0u
        || RAM32(FW_SETTINGS_HANDLER + 4) != 0xE1A04001u
        || RAM32(FW_STR_CALL_1) != FW_WORD_STR_CALL_1 || RAM32(FW_STR_CALL_2) != FW_WORD_STR_CALL_2) {
        log_printf("theme: Settings page not as expected, FORMAT kept\r\n");
        return 0;
    }
    settings_tramp[0] = 0xE92D4FF0u;        /* push {r4-r11, lr} */
    settings_tramp[1] = 0xE1A04001u;        /* mov r4, r1 */
    settings_tramp[2] = LDR_PC_PC_M4;
    settings_tramp[3] = FW_SETTINGS_HANDLER + 8;
    patch32(FW_STR_CALL_1, FW_WORD_STR_CALL_1, arm_bl(FW_STR_CALL_1, (u32)theme_str));
    patch32(FW_STR_CALL_2, FW_WORD_STR_CALL_2, arm_bl(FW_STR_CALL_2, (u32)theme_str));
    RAM32(FW_SETTINGS_HANDLER + 4) = (u32)theme_settings;
    RAM32(FW_SETTINGS_HANDLER) = LDR_PC_PC_M4;
    *row = THEME_ITEM;
    log_printf("theme: THEME replaces FORMAT on the Settings page\r\n");
    return 1;
}

void theme_apply(void)
{
    int t = cfg_word("theme", theme_words[0], sizeof theme_words[0], THEMES, -1), n = 0;
    if (t < 0 || t >= THEMES) {
        int hue = cfg_int("ui_hue", -1);
        t = 0;
        if (hue >= 0 && hue <= 359) {
            /* one solid colour: the stock yellow and orange turned to that hue */
            int shift = hue * TURN / 360 - YEL_H;
            unsigned short y = from_hsv((YEL_H + shift + TURN) % TURN, YEL_S, YEL_V);
            unsigned short o = from_hsv((ORA_H + shift + TURN) % TURN, ORA_S, ORA_V);
            custom.kind = K_SOLID;
            custom.c1[0] = (u8)((y >> 8) & 0xF8); custom.c1[1] = (u8)((y >> 3) & 0xFC); custom.c1[2] = (u8)(y << 3);
            custom.acc[0] = (u8)((o >> 8) & 0xF8); custom.acc[1] = (u8)((o >> 3) & 0xFC); custom.acc[2] = (u8)(o << 3);
            custom_hue = hue;
        }
    }
    theme_set(t);
    if (custom_hue >= 0) {      /* until the menu picks a theme */
        th = &custom;
        to_hsv(th->acc[0], th->acc[1], th->acc[2], &acc_h, &acc_s, &acc_v);
        palette_make();
    }
    /* Always hooked, so the menu can switch themes; with the stock theme they pass through. */
    n += patch32(FW_IMG_CALL_BLIT, FW_WORD_IMG_CALL_BLIT, arm_bl(FW_IMG_CALL_BLIT, (u32)theme_decode));
    n += patch32(FW_IMG_CALL_DET, FW_WORD_IMG_CALL_DET, arm_bl(FW_IMG_CALL_DET, (u32)theme_decode));
    n += patch32(FW_IMG_CALL_HOME, FW_WORD_IMG_CALL_HOME, arm_bl(FW_IMG_CALL_HOME, (u32)theme_decode));
    n += patch32(FW_IMG_CALL_PLAY, FW_WORD_IMG_CALL_PLAY, arm_bl(FW_IMG_CALL_PLAY, (u32)theme_decode));
    n += patch32(FW_UI_FILL_CALL_1, FW_WORD_UI_FILL_CALL_1, arm_bl(FW_UI_FILL_CALL_1, (u32)theme_fill));
    n += patch32(FW_UI_FILL_CALL_2, FW_WORD_UI_FILL_CALL_2, arm_bl(FW_UI_FILL_CALL_2, (u32)theme_fill));
    n += patch32(FW_UI_FILL_CALL_3, FW_WORD_UI_FILL_CALL_3, arm_bl(FW_UI_FILL_CALL_3, (u32)theme_fill));
    n += patch32(FW_UI_FILL_CALL_4, FW_WORD_UI_FILL_CALL_4, arm_bl(FW_UI_FILL_CALL_4, (u32)theme_fill));
    n += patch32(FW_UI_FILL_CALL_5, FW_WORD_UI_FILL_CALL_5, arm_bl(FW_UI_FILL_CALL_5, (u32)theme_fill));
    n += patch32(FW_UI_FILL_CALL_6, FW_WORD_UI_FILL_CALL_6, arm_bl(FW_UI_FILL_CALL_6, (u32)theme_fill));
    n += patch32(FW_UI_FILL_CALL_7, FW_WORD_UI_FILL_CALL_7, arm_bl(FW_UI_FILL_CALL_7, (u32)theme_fill));
    if (RAM32(FW_UI_FILL_1) == STOCK_FILL && RAM32(FW_UI_FILL_2) == STOCK_FILL) {
        literals_on = 1;
        set_literals();
    }
    log_printf("theme: %s, %d of 11 hooks, fill literals %s\r\n", (u32)theme_name(), n,
               (u32)(literals_on ? "set" : "not as expected"));
    if (cfg_int("settings_theme", 1)) settings_row();
}
