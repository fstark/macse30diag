# macse30diag

A diagnostic ROM for the Macintosh SE/30: it tests the logic board and writes what is wrong on the Mac's own screen. What it does and why, the ladder of tests, the report and the milestones are in [docs/SPEC.md](docs/SPEC.md). Read it before any work.

## Build and test

- `make`: `build/macse30diag.rom`, 262 144 bytes, with its CRC-32 in the last 4 bytes.
- `make test`: the ROM set in `build/roms/`, the CRC check, then every case of `tests/cases/` in MAME, headless and in parallel, against its expected report. About 25 s. `tools/bench.py NAME…` runs only the cases named (after `make roms`).
- `make run`: the ROM in MAME's window. MAME shows a red box about the checksums: press a key. `make run MAMEFLAGS="-str 3"` ends by itself after 3 s.

MAME needs two Apple ROMs besides ours: the video ROM and the ADB controller's firmware. MAME runs that firmware, so `make test` needs Fred's `342s0440-b.bin` in `apple/` (ignored by git, never committed; `ADBROM=path` names another). The video ROM is our stand-in (`tools/vrom.py`); Fred's `apple/se30vrom.uk6`, when there, serves the `vrom-real` case.

The last milestone brings `make simm`: the four chip files for a flash.

Tools, from Homebrew: `m68k-elf-binutils`, `m68k-elf-gcc`, `mame` (0.289, the tag the sources are cited at). Host scripts are Python 3, standard library only.

The agent can't see the Mac's screen: the bench saves MAME's picture, `tools/screen.py` turns it back into text, and a case compares that with its expected report. A case is `fault:` lines (calls to `tests/bench.lua`: `rom_flip`, `rom_long`, the `vram_*`, `via_*`, `ram_*`, `scc_*`, `scsi_*`, `asc_*`, `swim_*`, `vrom_*` faults (`ram_cell` and `via_force_first` among them), `adb_absent` and `press_at(t)` (a press of the interrupt button at t seconds); `in_pass(a, b, function() … end)` limits the faults inside to passes a to b, `in_code(lo, hi, …)` to the code between two addresses; `{SYM name}` is a symbol's address in the image), at most one each of `ram:` (MAME's RAM size, 8M by default), `rtc:` (the clock chip's time), `mame:` (more MAME options), `vrom: real` and `passes:` (the picture at the end of that pass, 1 by default: the ROM loops until power off), `---`, then the 34 rows of the screen. Each case leaves `build/cases/NAME/screen.png` and `screen.txt`. An expected report is written from the design, before the code.

Code conventions: [docs/STYLE.md](docs/STYLE.md).

## The user first

Two kinds of user, and both come before the code:

- **Who reads the Mac's screen**: someone repairing an SE/30, the board in front of them, a meter in hand, and Apple's documents not at hand.
  - Every line the ROM prints must make sense to them.
  - Name things as they are printed on the board (socket labels, chip positions) or on the chip (pin names), never by an internal name: no "bank A", no register numbers, no bare count without its unit.
  - A number on the screen carries its unit and says what it measures.
  - When the board's name for something is not known yet, say so in the design and settle it on the real SE/30.
- **Fred, in the conversation**: say what he would see and do, in his words. Leave out the inner workings (taps, register bits, internal names) unless he asks.

The independent review reads every report line as the first user would.

## Hardware facts

- Every address, register and chip behaviour is cited: a datasheet page, a schematic sheet, a MAME source line, or a dated reading on the real SE/30. Facts written from memory have already been wrong on this project.
- The record is the "Hardware facts used" table and the "Open points" list of docs/SPEC.md. A change that checks or corrects a fact updates them in the same commit.

## Real hardware

- One healthy SE/30, two flights of stairs from the computer, and a ROM-inator as the ROM SIMM, flashed as four chips, which is slow.
- The runs are Fred's and are all in the last milestone, close together. No earlier milestone has a flash phase or waits for a run.
- What only a run can settle goes to "For the real SE/30" in docs/SPEC.md, with what to look at and what each outcome means.
- There is no broken board. Faults are injected in MAME: docs/SPEC.md, "What the tests can show".

## Implementing a milestone

"Implement M2" (a row of the Milestones table of docs/SPEC.md) means the whole of this, without being asked for each part:

1. **Ask first.** Read the row, the spec and the code it builds on, then ask the user the choices that are theirs, each with a recommended option (skill `grilling`). Settle them before writing.
2. **Spec, design, plan** in `docs/mN-name/`, named after the milestone (`HELLO.md`, `HELLO_DESIGN.md`, `HELLO_PLAN.md`):
   - spec: what the milestone adds and why, the user's decisions with the date, what the tests show;
   - design: skill `feature-design`;
   - plan: skill `feature-planning`.
3. **Independent review.** A fresh sub-agent gets only the paths of the three docs. It checks the plan against the design and the spec, and both against the sources: each hardware fact against its citation, each test using only what an earlier ladder step proved, each report line within the 60 columns of the frame and clear to someone with the board in front of them ("The user first"), each MAME option and script function existing. Fix every must-fix in the docs, then commit the docs.
4. **Implement in one go** (skill `execute-plan`): every phase in order, one commit per phase, the plan's status table and implementation notes updated as you go. In the last milestone only, stop at the runs: run `make simm`, say what to look at on the screen and what each outcome means, and wait.
5. **Finish.** `make test` green and the picture viewed, MAME's picture of the case with no fault saved in `docs/mN-name/` and shown to the user, the hardware facts, the open points and the "For the real SE/30" list of docs/SPEC.md updated, the milestone marked done with the date, the plan cut down to its status table and notes.

## Skills

When a step names a skill, read `.claude/skills/<name>/SKILL.md` and follow it.

- `grilling`, `grill-with-docs`: settle decisions with the user, a round of questions at a time.
- `domain-modeling`: the glossary, as terms are settled.
- `feature-design`, `feature-planning`, `execute-plan`: design, plan, implementation of a milestone.
- `handoff`: pass a conversation to a fresh session.

## Docs

- `docs/SPEC.md`: the project. It holds the decisions with their dates.
- `GLOSSARY.md` at the repo root: the words used in the docs, in the code and on the Mac's screen.
- `docs/STYLE.md`: the code conventions.
- `docs/mN-name/` of a finished milestone is history: the code is the truth.
- The user edits docs in parallel: commit only your own paths.
