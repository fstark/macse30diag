# macse30diag

A diagnostic ROM for the Macintosh SE/30. These are the words used in the docs, in the code and on the Mac's screen.

## Language

**Test**:
What the ROM does to one part of the logic board to give it a verdict. One test gives one line of the report.
_Avoid_: case, run

**Case**:
One execution of the ROM in MAME, with no fault or with injected faults, compared with an expected report.
_Avoid_: test, MAME test

**Run**:
One flash of the ROM SIMM followed by one reading of the screen on the real SE/30.
_Avoid_: test, burn

**Pass**:
One round of the tests that repeat until power off. The screen counts them.
_Avoid_: loop, cycle, iteration

**Cell test**:
The long RAM test: every cell of main RAM written and read back, going up the addresses and back down, with two patterns. It runs in slices between the passes and is reported under Main RAM.
_Avoid_: memory test, march (on the screen)

**RAM pass**:
One round of the cell test over all of main RAM. It spreads over several passes and has its own count, on the RAM zone's line, apart from the title's PASS.
_Avoid_: RAM loop, memory pass

**Slice**:
The part of the cell test run after one pass: 4 MB, in four parts of 1 MB that alternate between the two banks. A word for the docs.
_Avoid_: chunk, block

**Came and went**:
Said of a fault seen in some passes and not in others. Its line gets ~ (M7; the cross before) and says how often it failed.
_Avoid_: intermittent (on the screen), flaky

**Frame**:
The border of box characters around the report.
_Avoid_: border, box

**Workspace**:
The memory the ROM keeps for itself: its stack and its variables. It is in page 1 of video RAM, never in main RAM.
_Avoid_: RAM, scratch memory

**Register walk**:
The one test that checks a chip through its registers: data lines, register lines, clock, interrupt. Each chip is an entry of its table.
_Avoid_: chip test, register test

**Register line**:
One of a chip's register-select pins (RS0 to RS3 on a VIA), named as on the chip.
_Avoid_: address line, when the chip's pin is meant

**SIMM**:
A RAM module of the SE/30. On the Mac's screen the word always has this meaning.
_Avoid_: RAM stick, module

**Bank**:
Four SIMMs that the CPU sees as one 32-bit wide block of main RAM. Bank A (sockets SIMM3 and SIMM4) starts at address 0; bank B (SIMM1 and SIMM2) follows it, or is empty. A word for the docs: on the screen a bank is named by its labels, SIMM3+4 or SIMM1+2.
_Avoid_: row, group; "bank A" on the screen

**Socket**:
One SIMM's place on the board, named as on the schematic: SIMM3A, SIMM3B and so on. The board prints one label (SIMM3) for each pair.
_Avoid_: slot

**Position**:
Where the board prints a chip: a letter and a number on the grid printed along its edges (UK12: column K, row 12). The report names chips by it.
_Avoid_: U-number, reference designator, location

**Verdict**:
The first column of a test's line (M7; the last before): ✓ passed, × failed or no answer, – not tested, ~ came and went.
_Avoid_: result, status

**Terminated**:
Said of the SCSI bus when its lines are pulled to "off" by terminators: the internal drive, or a terminator plug. The SE/30 board has none of its own. Shorts between SCSI lines can only be tested on a terminated bus.
_Avoid_: closed, ended

**Drive**:
A floppy drive, on the internal connector J8 or the external J6. The ROM only asks whether one is there; a missing drive is not a fault.
_Avoid_: disk, floppy (for the drive itself)

**Tone**:
The short beep the ROM plays once the sound chip has passed, for the person at the board to hear the amplifier and the speaker.
_Avoid_: beep, sound test

**Overlay**:
The state after reset in which the ROM also answers at address 0 and main RAM cannot be reached. Step 5 switches it off.
_Avoid_: ROM mirror, boot map

**ROM SIMM**:
The programmable module that carries this ROM in place of the stock ROM.
_Avoid_: SIMM alone, the chip

**Interrupt button**:
The button of the SE/30's programmer's switch that raises a level-7 interrupt (which of the two is to settle on the board). From M7 each press shows the next screen pattern.
_Avoid_: NMI, programmer's key (on the screen)

**Screen pattern**:
One of the five pictures the interrupt button shows: a grid, circles, fine dots and white for adjusting the monitor, and a staircase of 1-pixel lines for the video shift register (the 74LS166), one step per input pin.
_Avoid_: calibration pattern, test pattern (a test is something else)
