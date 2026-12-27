/* Tilt sensor (2-axis accelerometer) test, as found on the Yoshi
 * Topsy-Turvy and Koro Koro Puzzle cartridges.
 *
 * This one is not on the GPIO port. It sits in the save-memory area:
 *   0x0E008000  write 0x55 \ together these start a measurement
 *   0x0E008100  write 0xAA /
 *   0x0E008200  read X, low 8 bits
 *   0x0E008300  read X, high 4 bits; bit 7 = measurement ready
 *   0x0E008400  read Y, low 8 bits
 *   0x0E008500  read Y, high 4 bits
 * Level is about 0x3A0 on both axes.
 */
#include "gba.h"

#define TILT(offset) REG8(0x0E008000 + (offset))

#define LEVEL 0x3A0

/* Returns 1 if the sensor reported a finished measurement. */
static int tilt_read(int *x, int *y)
{
    TILT(0x000) = 0x55;
    TILT(0x100) = 0xAA;

    int ready = 0;
    for (int i = 0; i < 1000 && !ready; i++) ready = TILT(0x300) & 0x80;

    *x = TILT(0x200) | ((TILT(0x300) & 0x0F) << 8);
    *y = TILT(0x400) | ((TILT(0x500) & 0x0F) << 8);
    return ready != 0;
}

static int clamp(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

int main(void)
{
    con_init();
    dbg_init();

    con_printf(0, 0, CYAN, "TILT SENSOR TEST");
    con_printf(0, 18, GRAY, "B: RE-CENTER");
    con_printf(14, 12, GRAY, "+");

    int cx = LEVEL, cy = LEVEL, moved = 0;
    int last_x = -1, last_y = -1, last_state = -1;

    for (;;) {
        vsync();
        keys_poll();

        int x, y;
        int ready = tilt_read(&x, &y);
        int valid = ready && x != 0xFFF && y != 0xFFF && (x || y);

        if (valid && (keys_pressed & KEY_B)) { cx = x; cy = y; }
        int dx = x - cx, dy = y - cy;
        if (valid && (dx > 16 || dx < -16 || dy > 16 || dy < -16)) moved = 1;

        con_printf(0, 2, WHITE, "X: %03x  OFFSET %d", x, valid ? dx : 0);
        con_printf(0, 3, WHITE, "Y: %03x  OFFSET %d", y, valid ? dy : 0);
        con_printf(0, 4, GRAY, "READY BIT: %d", ready);

        /* Dot moves around the "+" marker; hidden off-screen if no data. */
        if (valid)
            con_dot(clamp(116 - dx / 4, 4, 236), clamp(104 - dy / 4, 64, 152));
        else
            con_dot(-16, 200);

        int state = !valid ? 0 : !moved ? 1 : 2;
        if (state == 0)
            con_printf(0, 6, RED, "RESULT: FAIL - NO TILT DATA");
        else if (state == 1)
            con_printf(0, 6, YELLOW, "RESULT: READING, TILT NOW");
        else
            con_printf(0, 6, GREEN, "RESULT: PASS");

        if (state != last_state || x != last_x || y != last_y) {
            dbg_printf("TILT state=%d ready=%d x=%03x y=%03x dx=%d dy=%d",
                       state, ready, x, y, dx, dy);
            last_state = state;
            last_x = x;
            last_y = y;
        }
    }
}
