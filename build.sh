#!/bin/sh
# Test build with the local gcc 10 (the repo's -Werror trips on gcc 10 in ui.c, so that one warning is off).
cd "$(dirname "$0")/fw" && rm -f dt/*.o *.o *.elf *.bin
export CCACHE_DIR=${TMPDIR:-/tmp}/ccache
make CFLAGS="-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard -O2 -ffreestanding -nostdlib -Wall -Wextra -Wno-missing-field-initializers -fno-builtin -fsingle-precision-constant -DGIT_VERSION='\"test\"'" 2>&1 | grep -E "error|warning:" | grep -v xcrun_db
ls -l belfpv_vna64.bin 2>/dev/null | awk '{print "bin bytes:", $5, "(limit 245760: image must end by 0x08040000)"}'
