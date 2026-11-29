# M7 Real SE/30 — fixes from the first runs

The first runs on Fred's healthy SE/30 (2026-11-29: one run of the diagnostic ROM, two of the investigation ROM, [docs/probe/PROBE.md](../probe/PROBE.md)) showed false alarms, a screen hard to read, and missing features. Fred listed them in `TODO.md`. This round of M7 makes the "final" ROM out of them: every line ✓ on the healthy board, easier to read, and the monitor test patterns. The sound chip's speed is left for later.

Already done before this round: `make simm` (the four chip files) and the SWIM fix (the real chip answers one access later than MAME's), both on the board.

## Decisions (Fred, 2026-11-29)

- **No more investigation rounds**: a run costs about 20 minutes. What is still unknown stays in `TODO.md`.
- **Sound**: the beep always plays, timed by the ROM itself; the line gets ✓ when the chip's memory passes. The chip's sample rate and its interrupt are not checked: on the board, neither its status nor its interrupt ever moved (probe rounds 1 and 2). Later: `TODO.md` item 4.
- **Text**: rows of 10 pixel lines, 34 rows on the screen in place of 42. The font becomes 8×10: a letter has a blank line above and below it, and the frame's and the bar's characters are drawn on all 10 lines, so the frame has no gap.
- **The verdict comes first**, at the left of the line, next to the test's name.
- **A fault that came and went** gets `~` in place of `×`, with its line saying how often it failed.
- **The interrupt button** (the programmer's switch on the left side): each press shows the next monitor test pattern: a grid with the border (size, centring), circles (shape), fine dots (focus), all white (brightness); then (Fred, 2026-11-29, after the run) a staircase for the video shift register, the 74LS166: one step per input pin, black on white above for a pin stuck white, white on black below for a pin stuck black, each label placed so that a stuck pin falls between its letters; the sixth press goes back to the tests, which carry on where they were.
- **The long RAM test covers all of the RAM**, also the data bits the quick test found bad.
- **Process**: as AGENTS.md, docs and an independent review before the code.

## Also in this round

From the runs, with no choice to make:

- **ADB**: the controller holds a reply it collected on its own (a Talk register 3 always gets one) and turns its interrupt line on. The ROM takes that line on at its start for a fault. It now collects the held reply and goes on; a line still on after three collections is the fault, as before.
- **The clock chip**: a date before 1989 printed "battery BT1 may be flat" on a board whose battery is fine and whose date was only set to 1983. The line now says what the ROM knows: the date is before 1989; set it, and if it is lost again, the battery.
- **The title**: `SE/30 DIAG 0.7`, with `Interrupt button: screen patterns` beside it, so the patterns can be found from the screen.
- **`make probe` retired**: the investigation ROM did its job; its code stays in git (commit `d9364ef`) and [docs/probe/PROBE.md](../probe/PROBE.md).
- **The build on Fred's Linux machine**: `make` and `make test` find Ubuntu's cross tools by themselves, and a `local.mk` (not committed) names the MAME to use. `altrom/` goes in `.gitignore`.
- **The `scc-clock` case** reads `4.29 MHz` against `4.28` when built with Ubuntu's gcc 13: its fault sits on the edge of the last digit. It gets a fault whose clock is far from an edge.

## Not in this round

`TODO.md` keeps: the sound chip's speed and interrupt (4); whether a SIMM line came once or every time once the cell test found a fault (6); the VIA clock read as `787 kHz` on the board (10); the bench's 4.28/4.29 is fixed here, the rest of 12 stays.

## What the tests show

- MAME, every case: the new layout (34 rows, verdict first, `~`), the sound line, the clock line.
- MAME, new cases: an ADB reply held at the start (✓, no fault); the cell test finding a bad bit the quick test had already found; the interrupt button pressed four times (pattern 4 on the screen), and five times during the passes (the same report as with no press).
- MAME, pictures: the four patterns, saved in `docs/m7-real/` for Fred to see before the flash.
- The healthy SE/30: every line ✓; the beep heard once; the four patterns and the way back; the ADB line ✓ on every pass.
