# macse30diag: the ROM image, the ROM set for MAME, the cases.
# See docs/m1-hello/HELLO_DESIGN.md, section 8.

CROSS   ?= m68k-elf-
CC      := $(CROSS)gcc
LD      := $(CROSS)ld
OBJCOPY := $(CROSS)objcopy
MAME    ?= mame
PYTHON  ?= $(if $(wildcard venv/bin/python3),venv/bin/python3,python3)

# The two Apple ROMs MAME asks for, never committed. MAME runs the ADB
# controller's own firmware (342s0440-b.bin): the tests need it, from apple/
# or ADBROM=. The video ROM is our stand-in (tools/vrom.py) unless VROM= names
# another; Fred's apple/se30vrom.uk6 is used by the vrom-real case only.
# docs/m5-rest/REST_DESIGN.md, section 8.
APPLE    := apple
VROM     ?=
ADBROM   ?= $(wildcard $(APPLE)/342s0440-b.bin)
REALVROM := $(wildcard $(APPLE)/se30vrom.uk6)
# Extra options for make run, such as -str 3.
MAMEFLAGS ?=

B       := build
IMAGE   := $(B)/macse30diag.rom
ROMDIR  := $(B)/roms/macse30
REALDIR := $(B)/roms-real/macse30

SRCS    := src/start.S src/crc.S src/vram.S src/text.S src/report.S src/crt.S src/fpu.S src/vcheck.S
CSRCS   := src/main.c src/keep.c src/text.c src/lib.c src/walk.c src/via.c src/ram.c src/scc.c src/scsi.c src/sound.c src/swim.c src/rtc.c src/adb.c src/fpu.c src/vrom.c src/vcheck.c src/cells.c
GEN     := $(B)/font.S $(B)/crc_table.S
OBJS    := $(SRCS:src/%.S=$(B)/%.o) $(CSRCS:src/%.c=$(B)/%_c.o) $(GEN:$(B)/%.S=$(B)/%.o)
INCS    := $(wildcard src/*.inc)

ASFLAGS := -m68030 -c -Isrc -Wa,--fatal-warnings
CFLAGS  := -m68030 -Os -std=c11 -ffreestanding -fno-builtin -fno-common \
           -Wall -Wextra -Werror -Isrc -c
LIBGCC  := $(shell $(CC) -m68030 -print-libgcc-file-name)

.PHONY: all roms roms-real simm probe test run clean

all: $(IMAGE)

$(B):
	mkdir -p $@

$(B)/%.o: src/%.S $(INCS) | $(B)
	$(CC) $(ASFLAGS) -o $@ $<

$(B)/%.o: $(B)/%.S | $(B)
	$(CC) $(ASFLAGS) -o $@ $<

# Only fpu.S holds FPU instructions.
$(B)/fpu.o: ASFLAGS += -Wa,-m68882
# The cell test's sweeps: -O2 keeps each loop's values in registers, which
# -Os spills to the stack (docs/m6-passes/PASSES_PLAN.md, phase 4 notes).
$(B)/cells_c.o: CFLAGS += -O2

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

# The ROM set MAME loads: our image, the video ROM (the stand-in), and the ADB
# controller's firmware (zeros when absent: ADB then does not answer, and only
# make run works).
roms: $(IMAGE) tools/vrom.py
	mkdir -p $(ROMDIR)
	cp $(IMAGE) $(ROMDIR)/97221136.rom
ifneq ($(VROM),)
	cp "$(VROM)" $(ROMDIR)/se30vrom.uk6
else
	$(PYTHON) tools/vrom.py $(ROMDIR)/se30vrom.uk6
endif
ifneq ($(ADBROM),)
	cp "$(ADBROM)" $(ROMDIR)/342s0440-b.bin
else
	head -c 1024 /dev/zero > $(ROMDIR)/342s0440-b.bin
endif

# The same set with Fred's real video ROM, for the vrom-real case.
roms-real: roms
ifneq ($(REALVROM),)
	mkdir -p $(REALDIR)
	cp $(ROMDIR)/97221136.rom $(ROMDIR)/342s0440-b.bin $(REALDIR)/
	cp "$(REALVROM)" $(REALDIR)/se30vrom.uk6
endif

# The ROM SIMM's four chip files, uc1.bin to uc4.bin, for the flash.
simm: $(IMAGE) tools/simm.py
	$(PYTHON) tools/simm.py split $(IMAGE) $(B)/simm

# The investigation ROM (docs/probe/PROBE.md): main.c with PROBE, plus
# probe.c; its chip files in build/probe-simm, its MAME set in build/roms-probe.
PROBE_IMAGE := $(B)/probe.rom
PROBE_OBJS  := $(filter-out $(B)/main_c.o,$(OBJS)) $(B)/main_probe_c.o $(B)/probe_c.o

$(B)/main_probe_c.o: src/main.c src/diag.h | $(B)
	$(CC) $(CFLAGS) -DPROBE -o $@ $<

$(B)/probe.elf: $(PROBE_OBJS) src/rom.ld
	$(LD) -T src/rom.ld -o $@ $(PROBE_OBJS) $(LIBGCC)

$(PROBE_IMAGE): $(B)/probe.elf tools/crc.py
	$(OBJCOPY) -O binary --gap-fill 0xFF --pad-to 0x40040000 $< $@
	$(PYTHON) tools/crc.py stamp $@

probe: $(PROBE_IMAGE) roms tools/simm.py
	$(PYTHON) tools/simm.py split $(PROBE_IMAGE) $(B)/probe-simm
	mkdir -p $(B)/roms-probe/macse30
	cp $(ROMDIR)/se30vrom.uk6 $(ROMDIR)/342s0440-b.bin $(B)/roms-probe/macse30/
	cp $(PROBE_IMAGE) $(B)/roms-probe/macse30/97221136.rom

test: all roms roms-real
ifeq ($(ADBROM),)
	$(error MAME runs the ADB controller's own firmware: put 342s0440-b.bin in $(APPLE)/)
endif
	$(PYTHON) tools/crc.py check $(IMAGE)
	MAME=$(MAME) $(PYTHON) tools/bench.py

run: all roms
	mkdir -p $(B)/run
	$(MAME) macse30 -rompath $(CURDIR)/$(B)/roms -window -skip_gameinfo -noreadconfig \
	    -cfg_directory $(CURDIR)/$(B)/run -nvram_directory $(CURDIR)/$(B)/run \
	    -snapshot_directory $(CURDIR)/$(B)/run $(MAMEFLAGS)

clean:
	rm -rf $(B)
