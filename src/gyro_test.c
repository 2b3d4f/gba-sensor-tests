/* Gyro sensor test, as found on the WarioWare: Twisted! cartridge (which
 * also has a rumble motor on the same port).
 *
 * Pins: bit 0 = START (begin conversion), bit 1 = CLK, bit 2 = DATA (input),
 *       bit 3 = rumble motor.
 * Raise START, then read 16 bits from DATA, MSB first, one per falling edge
 * of CLK. The low 12 bits are the rotation speed. The resting value varies
 * (about 0x6C0 on real cartridges), so it is calibrated at start-up.
 */
#include "gba.h"

#define START  1
#define CLK    2
#define DATA   4
#define MOTOR  8

static u16 motor; /* 0 or MOTOR; kept in every write so rumble stays put */

static int gyro_read(void)
{
    GPIO_DIR = START | CLK | MOTOR;
    GPIO_DATA = motor | START | CLK;
    GPIO_DATA = motor | CLK;

    u16 value = 0;
    for (int i = 0; i < 16; i++) {
        value = (value << 1) | ((GPIO_DATA & DATA) ? 1 : 0);
        GPIO_DATA = motor;
        GPIO_DATA = motor | CLK;
    }
    return value & 0x0FFF;
}

int main(void)
{
    con_init();
    dbg_init();

    con_printf(0, 0, CYAN, "GYRO SENSOR TEST");
    con_printf(0, 17, GRAY, "A: RUMBLE WHILE HELD");
    con_printf(0, 18, GRAY, "B: RE-CENTER");

    int gpio = gpio_detect();
    con_printf(0, 2, WHITE, "GPIO PORT : %s", gpio ? "FOUND" : "NOT FOUND");

    int center = -1, moved = 0, angle = 0, last_raw = -1, last_state = -1;
    u16 last_motor = 0;

    for (;;) {
        vsync();
        keys_poll();

        motor = (keys_held & KEY_A) ? MOTOR : 0;
        int raw = gyro_read();

        if (center < 0 || (keys_pressed & KEY_B)) {
            center = raw;
            angle = 0;
        }
        int delta = raw - center;
        angle += delta;
        if (delta > 16 || delta < -16) moved = 1;

        con_printf(0, 4, WHITE, "RAW       : %03x", raw);
        con_printf(0, 5, WHITE, "CENTER    : %03x", center);
        con_printf(0, 6, WHITE, "SPEED     : %d", delta);
        con_printf(0, 7, WHITE, "ANGLE SUM : %d", angle);
        con_printf(0, 8, WHITE, "RUMBLE    : %s", motor ? "ON" : "OFF");

        /* Bar grows left or right of the middle of the screen. */
        int cells = delta / 16; /* power of two: no library call needed */
        if (cells > 14) cells = 14;
        if (cells < -14) cells = -14;
        con_printf(0, 10, GRAY, "LEFT           |         RIGHT");
        con_bar(0, 11, YELLOW, 0, 30);
        if (cells >= 0) con_bar(15, 11, YELLOW, cells, 15);
        else            con_bar(15 + cells, 11, YELLOW, -cells, -cells);

        int state = !gpio ? 0 : raw == 0 ? 1 : !moved ? 2 : 3;
        if (state == 0)
            con_printf(0, 14, RED, "RESULT: FAIL - NO GPIO PORT");
        else if (state == 1)
            con_printf(0, 14, RED, "RESULT: FAIL - NO GYRO DATA");
        else if (state == 2)
            con_printf(0, 14, YELLOW, "RESULT: READING, ROTATE NOW");
        else
            con_printf(0, 14, GREEN, "RESULT: PASS");

        if (state != last_state || raw != last_raw || motor != last_motor) {
            dbg_printf("GYRO state=%d gpio=%d raw=%03x center=%03x speed=%d rumble=%d",
                       state, gpio, raw, center, delta, motor ? 1 : 0);
            last_state = state;
            last_raw = raw;
            last_motor = motor;
        }
    }
}
