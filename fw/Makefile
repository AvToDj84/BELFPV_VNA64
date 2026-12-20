# AetherVNA firmware. SPDX-License-Identifier: GPL-3.0-or-later
# Modified 2026-12 by BUSHA for MafiaVNA64.
CC = arm-none-eabi-gcc
.DEFAULT_GOAL := all
GIT_VERSION := $(shell git describe --always --dirty --tags 2>/dev/null || echo unknown)
CFLAGS = -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard -O2 -ffreestanding -nostdlib \
         -Wall -Wextra -Werror -fno-builtin -fsingle-precision-constant -DGIT_VERSION='"$(GIT_VERSION)"'
SRC = main.c gpio.c usb.c vna.c lcd.c sd.c store.c rtc.c fonts.c font5x7.c
# The image must end by 0x08040000 (link.ld): 240 KB. Code that is neither the sweep nor the drawing is
# built for size: the AetherVNA screen, the console and the FPV screens' logic (-Os, about 22 KB less).
SMALL = ui.o console.o
DT = dt/dt_port.o dt/dt_screens.o dt/dt_gfx.o dt/dt_fonts.o dt/dt_cyr.o dt/dt_qr.o
OPT =
dt/dt_port.o dt/dt_screens.o: OPT = -Os
dt/dt_port.o: dt/dt_cable.inc dt/dt_loss.inc
dt/%.o: dt/%.c
	$(CC) $(filter-out -Werror -nostdlib -fno-builtin -fsingle-precision-constant,$(CFLAGS)) $(OPT) -ffunction-sections -fdata-sections -fno-math-errno -fbuiltin -c -o $@ $<
$(SMALL): %.o: %.c hw.h vna.h ui.h lcd.h fonts.h
	$(CC) $(CFLAGS) -Os -c -o $@ $<
all: mafiavna64.bin
mafiavna64.bin: mafiavna64.elf
	arm-none-eabi-objcopy -O binary $< $@
	arm-none-eabi-size $<
mafiavna64.elf: $(SRC) $(SMALL) $(DT) hw.h vna.h ui.h lcd.h fonts.h link.ld
	$(CC) $(CFLAGS) -T link.ld -o $@ $(SRC) $(SMALL) $(DT) -Wl,--gc-sections -lm -lc -lgcc
clean:
	rm -f mafiavna64.elf mafiavna64.bin dt/*.o $(SMALL)
