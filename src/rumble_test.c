/* Rumble motor test, as found on the Drill Dozer cartridge.
 *
 * Pin: bit 3 of the GPIO port drives the motor (1 = on).
 * Software cannot sense the motor itself, so this test only checks that the
 * pin can be driven and read back. Whether anything shakes is up to you.
 */
#include "gba.h"

#define MOTOR 8

int main(void)
{
    con_init();
    dbg_init();

    con_printf(0, 0, CYAN, "RUMBLE TEST");
    con_printf(0, 17, GRAY, "A: RUMBLE WHILE HELD");
    con_printf(0, 18, GRAY, "B: PULSE MODE ON/OFF");

    int gpio = gpio_detect();
    con_printf(0, 2, WHITE, "GPIO PORT : %s", gpio ? "FOUND" : "NOT FOUND");

    GPIO_DIR = MOTOR;

    int pulse = 0, frame = 0, seen_on = 0, seen_off = 0, bad = 0;
    int last_on = -1, last_state = -1;

    for (;;) {
        vsync();
        keys_poll();
        frame++;

        if (keys_pressed & KEY_B) pulse = !pulse;

        /* Pulse mode: 8 frames on, 8 frames off. */
        int on = (keys_held & KEY_A) || (pulse && (frame & 8));
        GPIO_DATA = on ? MOTOR : 0;
        int readback = (GPIO_DATA & MOTOR) != 0;

        if (readback != on) bad = 1;
        else if (on) seen_on = 1;
        else seen_off = 1;

        con_printf(0, 4, WHITE, "MOTOR PIN : %s", on ? "ON" : "OFF");
        con_printf(0, 5, WHITE, "READ BACK : %d", readback);
        con_printf(0, 6, WHITE, "PULSE MODE: %s", pulse ? "ON" : "OFF");
        con_bar(0, 8, YELLOW, on ? 30 : 0, 30);

        int state = !gpio ? 0 : bad ? 1 : !(seen_on && seen_off) ? 2 : 3;
        if (state == 0)
            con_printf(0, 14, RED, "RESULT: FAIL - NO GPIO PORT");
        else if (state == 1)
            con_printf(0, 14, RED, "RESULT: FAIL - PIN READ BACK");
        else if (state == 2)
            con_printf(0, 14, YELLOW, "RESULT: PRESS A TO RUMBLE");
        else
            con_printf(0, 14, GREEN, "RESULT: PASS (PIN WORKS)");

        if (state != last_state || on != last_on) {
            dbg_printf("RUMBLE state=%d gpio=%d on=%d readback=%d",
                       state, gpio, on, readback);
            last_state = state;
            last_on = on;
        }
    }
}
