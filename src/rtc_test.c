/* Real-time clock test (Seiko S-3511 on the cartridge GPIO port).
 *
 * Pins: bit 0 = SCK (clock), bit 1 = SIO (data), bit 2 = CS (chip select).
 * A transfer starts when CS goes high. The command byte is sent MSB first;
 * all data bytes that follow are LSB first. Bits are latched on the rising
 * edge of SCK. Values are BCD.
 */
#include "gba.h"

#define SCK 1
#define SIO 2
#define CS  4

#define CMD_RESET     0x60
#define CMD_STATUS_W  0x62
#define CMD_STATUS_R  0x63
#define CMD_DATETIME  0x65 /* 7 bytes: year month day weekday hour min sec */
#define CMD_TIME      0x67 /* 3 bytes: hour min sec                        */

#define STATUS_24H    0x40
#define STATUS_POWER  0x80 /* set if the clock lost power */

/* Some emulators (VisualBoyAdvance-M) switch the RTC on when they find this
 * marker text anywhere in the ROM, instead of going by the game code. */
__attribute__((used)) static const char rtc_marker[] = "SIIRTC_V001";

static void rtc_begin(u8 cmd)
{
    GPIO_DATA = SCK;
    GPIO_DATA = SCK | CS;
    GPIO_DIR = SCK | SIO | CS;
    for (int i = 7; i >= 0; i--) {
        u16 bit = ((cmd >> i) & 1) ? SIO : 0;
        GPIO_DATA = CS | bit;
        GPIO_DATA = CS | bit | SCK;
    }
}

static void rtc_end(void)
{
    GPIO_DATA = SCK;
    GPIO_DATA = SCK;
}

static void rtc_read(u8 cmd, u8 *buf, int count)
{
    rtc_begin(cmd);
    GPIO_DIR = SCK | CS; /* SIO becomes an input */
    for (int n = 0; n < count; n++) {
        u8 value = 0;
        for (int i = 0; i < 8; i++) {
            GPIO_DATA = CS;
            GPIO_DATA = CS | SCK;
            value |= ((GPIO_DATA & SIO) ? 1 : 0) << i;
        }
        buf[n] = value;
    }
    rtc_end();
}

static void rtc_write(u8 cmd, const u8 *buf, int count)
{
    rtc_begin(cmd);
    for (int n = 0; n < count; n++) {
        for (int i = 0; i < 8; i++) {
            u16 bit = ((buf[n] >> i) & 1) ? SIO : 0;
            GPIO_DATA = CS | bit;
            GPIO_DATA = CS | bit | SCK;
        }
    }
    rtc_end();
}

/* True if v is valid BCD and lo <= value <= hi. */
static int bcd_ok(u8 v, int lo, int hi)
{
    if ((v & 0x0F) > 9 || (v >> 4) > 9) return 0;
    int n = (v >> 4) * 10 + (v & 0x0F);
    return n >= lo && n <= hi;
}

int main(void)
{
    static const char *const days[8] = { "SUN", "MON", "TUE", "WED",
                                         "THU", "FRI", "SAT", "???" };
    con_init();
    dbg_init();

    con_printf(0, 0, CYAN, "RTC TEST");
    con_printf(0, 18, GRAY, "A: TOGGLE 12H/24H MODE");

    int gpio = gpio_detect();
    con_printf(0, 2, WHITE, "GPIO PORT : %s", gpio ? "FOUND" : "NOT FOUND");

    int ticks = 0, last_sec = -1, last_state = -1;

    for (;;) {
        vsync();
        keys_poll();

        u8 status, dt[7], tm[3];

        if (keys_pressed & KEY_A) {
            rtc_read(CMD_STATUS_R, &status, 1);
            status ^= STATUS_24H;
            rtc_write(CMD_STATUS_W, &status, 1);
        }

        rtc_read(CMD_STATUS_R, &status, 1);
        rtc_read(CMD_DATETIME, dt, 7);
        rtc_read(CMD_TIME, tm, 3);

        int h24 = (status & STATUS_24H) != 0;
        u8 hour = dt[4] & 0x7F; /* bit 7 is the PM flag */
        int valid = bcd_ok(dt[0], 0, 99) && bcd_ok(dt[1], 1, 12) &&
                    bcd_ok(dt[2], 1, 31) && bcd_ok(dt[3], 0, 6) &&
                    bcd_ok(hour, 0, h24 ? 23 : 11) &&
                    bcd_ok(dt[5], 0, 59) && bcd_ok(dt[6], 0, 59);

        if (valid && last_sec >= 0 && dt[6] != last_sec && ticks < 9999) ticks++;
        if (valid) last_sec = dt[6];

        con_printf(0, 4, WHITE, "STATUS    : %02x  %s  %s", status,
                   h24 ? "24H" : "12H",
                   (status & STATUS_POWER) ? "POWER LOST" : "POWER OK");
        con_printf(0, 6, WHITE, "DATE      : 20%02x-%02x-%02x %s",
                   dt[0], dt[1], dt[2], days[dt[3] < 7 ? dt[3] : 7]);
        con_printf(0, 7, WHITE, "TIME      : %02x:%02x:%02x %s",
                   hour, dt[5], dt[6],
                   h24 ? "" : (dt[4] & 0x80) ? "PM" : "AM");
        con_printf(0, 9, GRAY, "RAW DATE  : %02x %02x %02x %02x",
                   dt[0], dt[1], dt[2], dt[3]);
        con_printf(0, 10, GRAY, "RAW TIME  : %02x %02x %02x",
                   dt[4], dt[5], dt[6]);
        con_printf(0, 11, GRAY, "TIME CMD  : %02x %02x %02x",
                   tm[0], tm[1], tm[2]);
        con_printf(0, 13, WHITE, "TICKS SEEN: %d", ticks);

        int state = !gpio ? 0 : !valid ? 1 : ticks == 0 ? 2 : 3;
        if (state == 0)
            con_printf(0, 15, RED, "RESULT: FAIL - NO GPIO PORT");
        else if (state == 1)
            con_printf(0, 15, RED, "RESULT: FAIL - BAD DATE/TIME");
        else if (state == 2)
            con_printf(0, 15, YELLOW, "RESULT: WAITING FOR A TICK");
        else
            con_printf(0, 15, GREEN, "RESULT: PASS");

        if (state != last_state) {
            dbg_printf("RTC state=%d gpio=%d status=%02x "
                       "dt=%02x %02x %02x %02x %02x %02x %02x tm=%02x %02x %02x",
                       state, gpio, status, dt[0], dt[1], dt[2], dt[3],
                       dt[4], dt[5], dt[6], tm[0], tm[1], tm[2]);
            last_state = state;
        }
    }
}
