# macse30diag

A diagnostic ROM for the Macintosh SE/30. These are the words used in the docs, in the code and on the Mac's screen.

## Language

**Test**:
What the ROM does to one part of the logic board to give it a verdict. One test gives one line of the report.
_Avoid_: case, run

**Case**:
One execution of the ROM in MAME, with no fault or with one injected fault, compared with an expected report.
_Avoid_: test, MAME test

**Run**:
One flash of the ROM SIMM followed by one reading of the screen on the real SE/30.
_Avoid_: test, burn

**Pass**:
One round of the tests that repeat until power off. The screen counts them.
_Avoid_: loop, cycle, iteration

**Frame**:
The border of box characters around the report.
_Avoid_: border, box

**SIMM**:
A RAM module of the SE/30. On the Mac's screen the word always has this meaning.
_Avoid_: RAM stick, module

**ROM SIMM**:
The programmable module that carries this ROM in place of the stock ROM.
_Avoid_: SIMM alone, the chip
