/* Shared definitions for the cartridge sensor test ROMs. */
#ifndef GBA_H
#define GBA_H

typedef unsigned char  u8;
typedef unsigned short u16;
typedef unsigned int   u32;
typedef signed int     s32;

#define REG8(a)  (*(volatile u8 *)(a))
#define REG16(a) (*(volatile u16 *)(a))

/* ---- Console hardware -------------------------------------------------- */

#define REG_DISPCNT  REG16(0x04000000)
#define REG_VCOUNT   REG16(0x04000006)
#define REG_BG0CNT   REG16(0x04000008)
#define REG_BG0VOFS  REG16(0x04000012)
#define REG_KEYINPUT REG16(0x04000130)

#define KEY_A      0x001
#define KEY_B      0x002
#define KEY_SELECT 0x004
#define KEY_START  0x008
#define KEY_RIGHT  0x010
#define KEY_LEFT   0x020
#define KEY_UP     0x040
#define KEY_DOWN   0x080
#define KEY_R      0x100
#define KEY_L      0x200

/* ---- Cartridge GPIO port ----------------------------------------------- */
/* Four pins, mapped over the ROM at 0x080000C4. Used by the RTC, the solar
 * sensor, the gyro and the rumble motor. */

#define GPIO_DATA REG16(0x080000C4) /* pin levels, bits 0-3            */
#define GPIO_DIR  REG16(0x080000C6) /* 1 = pin driven by the GBA       */
#define GPIO_CTRL REG16(0x080000C8) /* 1 = registers can be read back  */

/* Returns 1 if something answers on the GPIO port (direction register reads
 * back what was written). Leaves all pins as inputs, read-back enabled. */
int gpio_detect(void);

/* ---- Text console (30 x 20 characters) --------------------------------- */

enum { WHITE, GREEN, RED, YELLOW, CYAN, GRAY };

void con_init(void);
/* Prints at column x, row y, then blanks the rest of the row.
 * Format: %s %c %d %u %x, with optional zero flag and width (e.g. %03x). */
void con_printf(int x, int y, int color, const char *fmt, ...);
/* Draws a bar 'len' cells long in a field 'width' cells wide. */
void con_bar(int x, int y, int color, int len, int width);
/* Shows a sprite dot at pixel position (px, py); used by the tilt test. */
void con_dot(int px, int py);

/* ---- Timing and input -------------------------------------------------- */

void vsync(void);            /* wait for the start of the next frame   */
void keys_poll(void);        /* call once per frame                    */
extern u16 keys_held;        /* buttons currently down                 */
extern u16 keys_pressed;     /* buttons that went down this frame      */

/* ---- Emulator debug log ------------------------------------------------ */
/* Uses mGBA's debug-print registers. Other emulators ignore the writes. */

int  dbg_init(void);         /* returns 1 if the log is available      */
void dbg_printf(const char *fmt, ...);

#endif
