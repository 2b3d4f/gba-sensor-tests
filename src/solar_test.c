/* Solar (light) sensor test, as found on the Boktai cartridges.
 *
 * Pins: bit 0 = CLK, bit 1 = RST, bit 2 = CS (keep low), bit 3 = FLAG (input).
 * Pulsing RST clears an 8-bit counter; each CLK pulse increments it. FLAG
 * goes high once the counter passes the light level, so the number of
 * pulses needed is the reading. Fewer pulses = brighter light. On real
 * cartridges about 0xE8 is darkness and about 0x50 is strong sunlight.
 */
#include "gba.h"

#define CLK  1
#define RST  2
#define FLAG 8

#define DARK 0xE8

/* Returns the pulse count (0-255), or -1 if FLAG never went high. */
static int solar_read(void)
{
    GPIO_DIR = 7;
    GPIO_DATA = RST;
    GPIO_DATA = 0;
    for (int count = 0; count < 256; count++) {
        if (GPIO_DATA & FLAG) return count;
        GPIO_DATA = CLK;
        GPIO_DATA = 0;
    }
    return -1;
}

int main(void)
{
    con_init();
    dbg_init();

    con_printf(0, 0, CYAN, "SOLAR SENSOR TEST");
    con_printf(0, 18, GRAY, "CHANGE THE LIGHT LEVEL");

    int gpio = gpio_detect();
    con_printf(0, 2, WHITE, "GPIO PORT : %s", gpio ? "FOUND" : "NOT FOUND");

    int lo = 999, hi = -1, last_count = -2, last_state = -1;

    for (;;) {
        vsync();
        keys_poll();

        int count = solar_read();
        int light = 0;
        if (count >= 0) {
            light = DARK - count;
            if (light < 0) light = 0;
            if (count < lo) lo = count;
            if (count > hi) hi = count;
        }

        if (count >= 0) {
            con_printf(0, 4, WHITE, "COUNT     : %02x (%d)", count, count);
            con_printf(0, 5, WHITE, "LIGHT     : %d", light);
            con_printf(0, 6, GRAY, "MIN / MAX : %02x / %02x", lo, hi);
        } else {
            con_printf(0, 4, WHITE, "COUNT     : --");
            con_printf(0, 5, WHITE, "LIGHT     : --");
        }
        con_printf(0, 8, GRAY, "DARK                    BRIGHT");
        con_bar(0, 9, YELLOW, light >> 3, 30);

        int state = !gpio ? 0 : count < 0 ? 1 : lo == hi ? 2 : 3;
        if (state == 0)
            con_printf(0, 15, RED, "RESULT: FAIL - NO GPIO PORT");
        else if (state == 1)
            con_printf(0, 15, RED, "RESULT: FAIL - NO RESPONSE");
        else if (state == 2)
            con_printf(0, 15, YELLOW, "RESULT: READING, NO CHANGE YET");
        else
            con_printf(0, 15, GREEN, "RESULT: PASS");

        if (state != last_state || count != last_count) {
            dbg_printf("SOLAR state=%d gpio=%d count=%d light=%d",
                       state, gpio, count, light);
            last_state = state;
            last_count = count;
        }
    }
}
