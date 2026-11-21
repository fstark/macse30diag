# macse30diag: the ROM image, the ROM set for MAME, the cases.
# See docs/m1-hello/HELLO_DESIGN.md, section 8.

CROSS   ?= m68k-elf-
CC      := $(CROSS)gcc
LD      := $(CROSS)ld
OBJCOPY := $(CROSS)objcopy
MAME    ?= mame
PYTHON  ?= $(if $(wildcard venv/bin/python3),venv/bin/python3,python3)

# Fallbacks for the two Apple ROMs MAME asks for but M1 never needs: paths to
# Fred's own se30vrom.uk6 (video ROM) and 342s0440-b.bin (ADB modem firmware).
VROM     ?=
ADBROM   ?=
# Extra options for make run, such as -str 3.
MAMEFLAGS ?=

B       := build
IMAGE   := $(B)/macse30diag.rom
ROMDIR  := $(B)/roms/macse30

SRCS    := src/start.S src/crc.S src/vram.S src/text.S src/report.S src/crt.S
CSRCS   := src/main.c src/text.c src/lib.c src/walk.c src/via.c src/ram.c src/scc.c src/scsi.c
GEN     := $(B)/font.S $(B)/crc_table.S
OBJS    := $(SRCS:src/%.S=$(B)/%.o) $(CSRCS:src/%.c=$(B)/%_c.o) $(GEN:$(B)/%.S=$(B)/%.o)
INCS    := $(wildcard src/*.inc)

ASFLAGS := -m68030 -c -Isrc -Wa,--fatal-warnings
CFLAGS  := -m68030 -Os -std=c11 -ffreestanding -fno-builtin -fno-common \
           -Wall -Wextra -Werror -Isrc -c
LIBGCC  := $(shell $(CC) -m68030 -print-libgcc-file-name)

.PHONY: all roms test run clean

all: $(IMAGE)

$(B):
	mkdir -p $@

$(B)/%.o: src/%.S $(INCS) | $(B)
	$(CC) $(ASFLAGS) -o $@ $<

$(B)/%.o: $(B)/%.S | $(B)
	$(CC) $(ASFLAGS) -o $@ $<

# C objects are NAME_c.o: text.c and text.S both exist.
$(B)/%_c.o: src/%.c src/diag.h | $(B)
	$(CC) $(CFLAGS) -o $@ $<

$(B)/font.S: tools/font.py font/unscii-8.hex | $(B)
	$(PYTHON) tools/font.py $@

$(B)/crc_table.S: tools/crc.py | $(B)
	$(PYTHON) tools/crc.py table $@

$(B)/macse30diag.elf: $(OBJS) src/rom.ld
	$(LD) -T src/rom.ld -o $@ $(OBJS) $(LIBGCC)

$(IMAGE): $(B)/macse30diag.elf tools/crc.py
	$(OBJCOPY) -O binary --gap-fill 0xFF --pad-to 0x40040000 $< $@
	$(PYTHON) tools/crc.py stamp $@

# The ROM set MAME loads: our image, a video ROM that MAME never reads, and
# the ADB modem firmware, which runs NOPs from zeros and touches nothing M1 uses.
roms: $(IMAGE)
	mkdir -p $(ROMDIR)
	cp $(IMAGE) $(ROMDIR)/97221136.rom
ifneq ($(VROM),)
	cp "$(VROM)" $(ROMDIR)/se30vrom.uk6
else
	head -c 8192 /dev/zero > $(ROMDIR)/se30vrom.uk6
endif
ifneq ($(ADBROM),)
	cp "$(ADBROM)" $(ROMDIR)/342s0440-b.bin
else
	head -c 1024 /dev/zero > $(ROMDIR)/342s0440-b.bin
endif

test: all roms
	$(PYTHON) tools/crc.py check $(IMAGE)
	MAME=$(MAME) $(PYTHON) tools/bench.py

run: all roms
	mkdir -p $(B)/run
	$(MAME) macse30 -rompath $(CURDIR)/$(B)/roms -window -skip_gameinfo -noreadconfig \
	    -cfg_directory $(CURDIR)/$(B)/run -nvram_directory $(CURDIR)/$(B)/run \
	    -snapshot_directory $(CURDIR)/$(B)/run $(MAMEFLAGS)

clean:
	rm -rf $(B)
