# GBA cartridge sensor test ROMs

Five small homebrew ROMs that exercise the extra hardware found in special
Game Boy Advance cartridges. They are written from scratch, contain no data
from any commercial ROM, and are meant for emulators only.

Prebuilt ROMs are on the
[Releases page](https://github.com/2b3d4f/gba-sensor-tests/releases/latest).

| ROM | Hardware | Where it lives | Game code |
|---|---|---|---|
| `rtc_test.gba` | Real-time clock (S-3511) | GPIO port | `AXPE` |
| `solar_test.gba` | Solar / light sensor | GPIO port | `U3IE` |
| `gyro_test.gba` | Gyro sensor, plus rumble | GPIO port | `RZWE` |
| `tilt_test.gba` | 2-axis tilt sensor | Save-memory area (`0x0E008000`) | `KYGE` |
| `rumble_test.gba` | Rumble motor | GPIO port | `V49E` |

## How emulators know which hardware to emulate

A ROM cannot ask for cartridge hardware; the emulator has to decide. Most
emulators (mGBA, NanoBoyAdvance, VisualBoyAdvance-M) look up the 4-letter
**game code** at header offset `0xAC` in a built-in table. Each test
therefore carries the code of a cartridge type with the matching hardware.

`rtc_test.gba` also contains the text `SIIRTC_V001`, which
VisualBoyAdvance-M searches for when deciding whether to enable the clock.

If you would rather not use those codes, change `CODE_*` in the `Makefile`
and switch the hardware on by hand in the emulator instead (in mGBA:
Tools > Game overrides). For the tilt sensor in mGBA, also set the save type
to EEPROM; with SRAM or Flash the tilt registers are hidden behind the save
memory.

## Running

Load the ROM directly. **Do not boot through a real BIOS image**: the logo
block in the header is intentionally blank, so the BIOS start-up check would
stop. mGBA's default settings (no BIOS, or "skip BIOS intro") are fine.

Each screen shows the raw readings and a `RESULT` line:

- red `FAIL`: the hardware did not answer (the emulator is not emulating it)
- yellow: readings arrive, waiting for you to change the input
- green `PASS`: readings arrived and changed as expected

| ROM | What to do | Controls |
|---|---|---|
| RTC | Wait one second for the clock to tick | A: toggle 12h/24h mode |
| Solar | Change the light level in the emulator | |
| Gyro | Rotate (or move the mapped axis) | A: rumble while held, B: re-center |
| Tilt | Tilt (or move the mapped axes) | B: re-center |
| Rumble | Press A and feel for the motor | A: rumble while held, B: pulse mode |

In mGBA the sensor inputs are under Tools > Game Pak sensors.

The rumble test can only confirm that the motor pin can be driven and read
back. Whether the controller actually shakes is something you have to feel.

### Debug log

Every ROM also reports its readings through mGBA's debug-print registers
(`0x04FFF600`). In mGBA they appear under Tools > View logs, at the "Info"
level, in the "GBA Debug" category. Lines look like:

    RTC state=3 gpio=1 status=40 dt=26 12 24 04 08 40 16 tm=08 40 16
    SOLAR state=3 gpio=1 count=72 light=160
    GYRO state=3 gpio=1 raw=800 center=700 speed=256 rumble=0
    TILT state=2 ready=1 x=2D8 y=404 dx=-200 dy=100
    RUMBLE state=3 gpio=1 on=1 readback=1

The highest `state` value for each test means PASS. Other emulators ignore
these writes.

## Building

Needs `arm-none-eabi-gcc` (devkitARM, or the `gcc-arm-none-eabi` package)
and `python3`.

    make

Output goes to `build/`.

Do not run `gbafix` on the results: it would write the boot logo into the
header. `tools/gbahdr.py` sets the title, game code and header checksum and
leaves the logo block empty.

## Layout

    common/crt0.s     header and start-up code
    common/gba.ld     linker script
    common/gba.h      register definitions and helper API
    common/common.c   text console, input, timing, debug log
    common/font.c     8x8 font
    src/*_test.c      one file per test; the protocol is described at the top
    tools/gbahdr.py   header tool
    test/harness.c    optional headless runner built against libmgba

To add a test, copy one of the files in `src/`, add its name to `TESTS` and
a `CODE_name` line in the `Makefile`.

## What was verified

All five ROMs were tested on the mGBA core (git `d77f1f6`) using
`test/harness.c`. Other emulators are untested.

Not covered: the e-Reader, Game Boy Player rumble, and setting the clock
(mGBA ignores clock writes).

## Credits

Font glyphs: font8x8 by Daniel Hepper, public domain
(https://github.com/dhepper/font8x8). Hardware behaviour was checked against
the mGBA source code. Everything else here is released under CC0 (see
`LICENSE`); use it however you like.
