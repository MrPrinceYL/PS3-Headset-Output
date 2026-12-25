# hsne.bin: the PS2 emulator part, linked at HSNE_BASE (hsne.ld), PSL1GHT.
PREFIX ?= $(PS3DEV)/ppu/bin/ppu-
CC := $(PREFIX)gcc
OBJCOPY := $(PREFIX)objcopy
OBJDUMP := $(PREFIX)objdump
CFLAGS := -O2 -fno-unroll-loops -fno-peel-loops -fno-tree-vectorize -fno-align-functions -fno-align-loops -fno-align-jumps -fno-align-labels -mcpu=cell -m64 -ffreestanding -fno-builtin -nostdlib -fno-jump-tables -fno-tree-loop-distribute-patterns \
          -fno-asynchronous-unwind-tables -fno-stack-protector -mtraceback=no -Wall -Wextra -Werror -I../../src

all: ../hsne.bin check

hsne.elf: hsnestart.S hsne.c hsne.ld ../../src/rgb_file.h
	$(CC) $(CFLAGS) -T hsne.ld -Wl,--no-dynamic-linker -o $@ hsnestart.S hsne.c

../hsne.bin: hsne.elf
	$(OBJCOPY) -O binary -j .text $< $@

# r2 is the emulator's TOC at run time: no TOC, .rodata or .data of our own (.opd is not
# in hsne.bin: nothing takes a C function's address, the callbacks use hsnestart.S OPDs)
check: hsne.elf
	@$(OBJDUMP) -h $< | awk '$$2 ~ /^\.(rodata|toc|got|data|bss)$$/ && strtonum("0x"$$3) > 0 {print "non-empty section " $$2; bad=1} END {exit bad}'
	@! $(OBJDUMP) -d $< | grep -E '\(r2\)' || { echo "uses r2 (TOC)"; exit 1; }
	@echo "hsne check OK"

clean:
	rm -f hsne.elf ../hsne.bin
