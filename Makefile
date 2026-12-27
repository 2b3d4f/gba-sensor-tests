# Builds one small test ROM per kind of special cartridge hardware.
#
#   make            build everything into build/
#   make clean
#
# Needs arm-none-eabi-gcc (devkitARM or a distro package) and python3.

CROSS   ?= arm-none-eabi-
CC      := $(CROSS)gcc
OBJCOPY := $(CROSS)objcopy
PYTHON  ?= python3

TESTS := rtc solar gyro tilt rumble

# Emulators decide which cartridge hardware to emulate from the 4-letter game
# code in the header, so each test carries the code of a cartridge type that
# has the hardware it needs. Change these (or set your emulator's per-game
# override by hand) if you want different behaviour.
CODE_rtc    := AXPE   # RTC only
CODE_solar  := U3IE   # solar sensor + RTC
CODE_gyro   := RZWE   # gyro + rumble
CODE_tilt   := KYGE   # tilt sensor
CODE_rumble := V49E   # rumble only

CFLAGS  := -mcpu=arm7tdmi -mthumb -mthumb-interwork -Os -std=gnu99 \
           -Wall -Wextra -ffreestanding -Icommon
LDFLAGS := -nostdlib -nostartfiles -Wl,-T,common/gba.ld -Wl,--gc-sections
COMMON  := common/crt0.s common/common.c common/font.c

ROMS := $(TESTS:%=build/%_test.gba)

all: $(ROMS)

build/%_test.elf: src/%_test.c $(COMMON) common/gba.h common/gba.ld
	@mkdir -p build
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(COMMON) $< -lgcc

build/%_test.gba: build/%_test.elf tools/gbahdr.py
	$(OBJCOPY) -O binary $< build/$*_test.bin
	$(PYTHON) tools/gbahdr.py build/$*_test.bin $@ "$*TEST" $(strip $(CODE_$*))
	@rm -f build/$*_test.bin

clean:
	rm -rf build

.PHONY: all clean
.SECONDARY:
