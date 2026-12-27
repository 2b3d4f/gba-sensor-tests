/* Text console, input, timing and debug log shared by all test ROMs.
 * Self-contained: no C library and no compiler support library needed. */
#include <stdarg.h>
#include "gba.h"

extern const u8 font8x8[96][8];

#define BG_PALETTE  ((volatile u16 *)0x05000000)
#define OBJ_PALETTE ((volatile u16 *)0x05000200)
#define BG_TILES    ((volatile u16 *)0x06000000)
#define BG_MAP      ((volatile u16 *)0x0600F800) /* screenblock 31 */
#define OBJ_TILES   ((volatile u16 *)0x06010000)
#define OAM         ((volatile u16 *)0x07000000)

#define COLS 30
#define ROWS 20

/* The compiler may emit calls to these even without a C library. */
void *memset(void *dst, int c, unsigned int n)
{
    u8 *d = dst;
    while (n--) *d++ = (u8)c;
    return dst;
}

void *memcpy(void *dst, const void *src, unsigned int n)
{
    u8 *d = dst;
    const u8 *s = src;
    while (n--) *d++ = *s++;
    return dst;
}

/* ---- Formatting -------------------------------------------------------- */

static int format(char *out, int max, const char *f, va_list ap)
{
    static const u32 pow10[10] = { 1000000000, 100000000, 10000000, 1000000,
                                   100000, 10000, 1000, 100, 10, 1 };
    int n = 0;
#define PUT(ch) do { if (n < max - 1) out[n++] = (ch); } while (0)

    while (*f) {
        if (*f != '%') { PUT(*f++); continue; }
        f++;
        char pad = ' ';
        int width = 0;
        if (*f == '0') { pad = '0'; f++; }
        while (*f >= '0' && *f <= '9') width = width * 10 + (*f++ - '0');

        char tmp[12];
        int len = 0, neg = 0;
        char c = *f++;
        if (c == 's') {
            const char *s = va_arg(ap, const char *);
            int l = 0;
            while (s[l]) l++;
            for (int i = l; i < width; i++) PUT(' ');
            while (*s) PUT(*s++);
            continue;
        } else if (c == 'c') {
            PUT((char)va_arg(ap, int));
            continue;
        } else if (c == 'x') {
            u32 v = va_arg(ap, u32);
            do { tmp[len++] = "0123456789ABCDEF"[v & 15]; v >>= 4; } while (v);
        } else if (c == 'd' || c == 'u') {
            u32 v = va_arg(ap, u32);
            if (c == 'd' && (s32)v < 0) { neg = 1; v = -v; }
            /* Decimal without division: subtract powers of ten. */
            char digits[10];
            int nd = 0, started = 0;
            for (int i = 0; i < 10; i++) {
                int d = 0;
                while (v >= pow10[i]) { v -= pow10[i]; d++; }
                if (d || started || i == 9) { digits[nd++] = '0' + d; started = 1; }
            }
            while (nd) tmp[len++] = digits[--nd];
        } else {
            if (c) PUT(c); else break;
            continue;
        }
        if (neg && pad == '0') PUT('-');
        for (int i = len + neg; i < width; i++) PUT(pad);
        if (neg && pad != '0') PUT('-');
        while (len) PUT(tmp[--len]);
    }
#undef PUT
    out[n] = 0;
    return n;
}

/* ---- Console ----------------------------------------------------------- */

void con_init(void)
{
    static const u16 colors[] = {
        0x7FFF, /* WHITE  */
        0x2BEA, /* GREEN  */
        0x295F, /* RED    */
        0x03FF, /* YELLOW */
        0x7FE0, /* CYAN   */
        0x4210, /* GRAY   */
    };

    REG_DISPCNT = 0x0080; /* blank the screen while setting up */

    BG_PALETTE[0] = 0x1400; /* backdrop: dark blue */
    for (int i = 0; i < 6; i++) BG_PALETTE[i * 16 + 1] = colors[i];
    OBJ_PALETTE[1] = 0x03FF;

    /* Expand the 1-bit font to 4-bit tiles; tile n is character n + 0x20. */
    for (int t = 0; t < 96; t++) {
        for (int row = 0; row < 8; row++) {
            u8 bits = font8x8[t][row];
            u16 lo = 0, hi = 0;
            for (int x = 0; x < 4; x++) {
                lo |= ((bits >> x) & 1) << (x * 4);
                hi |= ((bits >> (x + 4)) & 1) << (x * 4);
            }
            BG_TILES[t * 16 + row * 2] = lo;
            BG_TILES[t * 16 + row * 2 + 1] = hi;
        }
    }
    for (int i = 0; i < 32 * 32; i++) BG_MAP[i] = 0;

    /* One round sprite tile for con_dot(); hide all sprites for now. */
    static const u8 dot[8] = { 0x3C, 0x7E, 0xFF, 0xFF, 0xFF, 0xFF, 0x7E, 0x3C };
    for (int row = 0; row < 8; row++) {
        u16 lo = 0, hi = 0;
        for (int x = 0; x < 4; x++) {
            lo |= ((dot[row] >> x) & 1) << (x * 4);
            hi |= ((dot[row] >> (x + 4)) & 1) << (x * 4);
        }
        OBJ_TILES[row * 2] = lo;
        OBJ_TILES[row * 2 + 1] = hi;
    }
    for (int i = 0; i < 128; i++) OAM[i * 4] = 0x0200;

    REG_BG0CNT = 31 << 8;           /* tiles at block 0, map at block 31 */
    REG_BG0VOFS = 0x1FC;            /* shift text down 4 px: top margin  */
    REG_DISPCNT = 0x0100 | 0x1000 | 0x0040; /* mode 0, BG0 + sprites    */
}

void con_printf(int x, int y, int color, const char *fmt, ...)
{
    char buf[64];
    va_list ap;
    va_start(ap, fmt);
    format(buf, sizeof buf, fmt, ap);
    va_end(ap);

    if (y < 0 || y >= ROWS) return;
    const char *s = buf;
    for (; x < COLS; x++) {
        u16 tile = 0;
        if (*s) {
            u8 c = (u8)*s++;
            if (c >= 0x20 && c < 0x80) tile = c - 0x20;
        }
        BG_MAP[y * 32 + x] = tile | (color << 12);
    }
}

void con_bar(int x, int y, int color, int len, int width)
{
    if (len < 0) len = 0;
    if (len > width) len = width;
    for (int i = 0; i < width && x + i < COLS; i++)
        BG_MAP[y * 32 + x + i] = (i < len ? 0x7F - 0x20 : 0) | (color << 12);
}

void con_dot(int px, int py)
{
    OAM[0] = (py - 4) & 0xFF;
    OAM[1] = (px - 4) & 0x1FF;
    OAM[2] = 0;
}

/* ---- Timing and input -------------------------------------------------- */

void vsync(void)
{
    while (REG_VCOUNT >= 160) {}
    while (REG_VCOUNT < 160) {}
}

u16 keys_held;
u16 keys_pressed;

void keys_poll(void)
{
    u16 now = ~REG_KEYINPUT & 0x03FF;
    keys_pressed = now & ~keys_held;
    keys_held = now;
}

/* ---- Cartridge GPIO ---------------------------------------------------- */

int gpio_detect(void)
{
    GPIO_DATA = 0;
    GPIO_CTRL = 1;
    GPIO_DIR = 0xA;
    u16 a = GPIO_DIR & 0xF;
    GPIO_DIR = 0x5;
    u16 b = GPIO_DIR & 0xF;
    GPIO_DIR = 0;
    return a == 0xA && b == 0x5;
}

/* ---- Emulator debug log ------------------------------------------------ */

#define REG_DEBUG_ENABLE REG16(0x04FFF780)
#define REG_DEBUG_FLAGS  REG16(0x04FFF700)
#define DEBUG_STRING     ((volatile char *)0x04FFF600)

static int dbg_ok;

int dbg_init(void)
{
    REG_DEBUG_ENABLE = 0xC0DE;
    dbg_ok = (REG_DEBUG_ENABLE == 0x1DEA);
    return dbg_ok;
}

void dbg_printf(const char *fmt, ...)
{
    if (!dbg_ok) return;
    char buf[128];
    va_list ap;
    va_start(ap, fmt);
    int n = format(buf, sizeof buf, fmt, ap);
    va_end(ap);
    for (int i = 0; i <= n; i++) DEBUG_STRING[i] = buf[i];
    REG_DEBUG_FLAGS = 0x100 | 3; /* send, level = info */
}
