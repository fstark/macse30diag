---
name: feature-design
description: "Turn a milestone spec (NAME.md) into a design document (NAME_DESIGN.md): hardware used with its sources, memory layout, routines, report lines, MAME cases. Use when: a milestone spec exists and needs a design; reviewing or extending an existing design document."
argument-hint: "Path to the milestone spec, e.g. docs/m1-hello/HELLO.md"
---

# Feature Design

Turn a milestone spec into an implementation-ready design.  The input
is `docs/mN-name/NAME.md` (what the milestone adds); the output is
`NAME_DESIGN.md` beside it (how it is built).

The ROM is 68030 assembly and freestanding C with nothing under it.
The ground truth of a design is the hardware, where another project
would read its codebase.

## Ground Rules

- **The user first.**  Every line the ROM prints is read by someone
  with the board in front of them and no Apple document at hand (see
  AGENTS.md, "The user first").  Name things as the board or the chip
  prints them, give every number its unit, and use no internal name.
  Before writing the Report section, read each line as that person:
  could they act on it?
- **Vocabulary.**  Read `GLOSSARY.md` at the repo root if it exists.
  Use its terms in the design and in every line the ROM prints.
- **Spec.**  Read the milestone spec and `docs/SPEC.md` in full.  The
  Rules and the ladder of SPEC.md bind every design.
- **Cited.**  Every address, register, bit and chip behaviour the
  design relies on carries its source: a datasheet page, a schematic
  sheet, a MAME source line, or a dated reading on the real SE/30.
  Start from the "Hardware facts used" table of SPEC.md.  A fact with
  no source goes in the design's list of unverified facts, with the
  check that will settle it.
- **Proved before used.**  For each test, name what it uses (a chip,
  a bus, an interrupt, memory) and the ladder step that proved it.
- **Bounded.**  Every wait has a stated bound, and a stated outcome
  when the bound is reached.
- **Reuse.**  One text routine, one register walk, one chip table.  A
  new chip is a table entry plus what only that chip needs.  Name
  what is reused.
- **Conventions.**  Follow `docs/STYLE.md`.  While it does not exist,
  the design proposes the code conventions it needs (register use,
  naming, file layout) in its section 4, for the user to confirm.
- **Only what will be built.**  A rejected idea appears only when it
  is a likely trap.
- **Order of work** belongs in `NAME_PLAN.md`.

## Procedure

### Step 1 — Read the Spec

1. Read `NAME.md` and `docs/SPEC.md`.
2. List the tests the milestone adds, the lines they print, its
   "done when", and the open points of SPEC.md it touches.
3. Ask the user, in one round, about any ambiguity that changes the
   design.

Done when every "done when" of the milestone and every open point it
touches is on the list.

### Step 2 — Read the Hardware and the Code

For each chip or memory the milestone touches, find and cite:

- **Registers**: address, read or write, which ones hold a written
  value, what a read changes.
- **Reset state**: what the chip does before the ROM touches it.
- **Interrupt and clock**: the path of its interrupt to the CPU, the
  clock its timers count.
- **MAME**: what its source does for the same accesses, and where
  that differs from the datasheet.

In the code, find the routines, tables and harness pieces to reuse,
by file and label.

Use subagents for the digging.  Give them the question and the
documents, without the answer you expect.

Done when every hardware access the design will make is in the
hardware table with a source, or in the unverified list.

### Step 3 — Write the Design Document

Create `NAME_DESIGN.md` beside `NAME.md`.  Follow this structure
(skip sections that don't apply):

```markdown
# Milestone Name — Detailed Design

Implements the specification in [NAME.md](NAME.md).

---

## 1. Files
The tree of new and changed files, and why the split.

## 2. Hardware Used
A table: what, value, source.  Then the unverified facts, each with
the check that will settle it (a MAME case, a datasheet or schematic
to read, a run in the last milestone).

## 3. Memory Layout
The image: sections, fixed offsets, checksum.  The workspace:
addresses and sizes of the stack and of each variable.

## 4. Conventions and Interfaces
Assembly: for each routine, the registers it takes, returns and
destroys, and how it returns while there is no stack.
C: the header, with signatures.

## 5. Routines
Pseudocode, one subsection per test: the values written, the values
expected, the bound of each wait.

## 6. Report
Every line the milestone can print, as exact text: the test's line
with each verdict, and each evidence line with the condition that
prints it.

## 7. Proved Before Used
A table: test, what it uses, the ladder step that proved it.

## 8. Build
Makefile targets, linker script.  In the last milestone: what
`make simm` writes.

## 9. Tests
The MAME cases.  For each: the injected fault (the tap's range, read
or write, the change it makes) and the expected report in full.
Then what only the real SE/30 can show: the rows this milestone adds
to "For the real SE/30" in SPEC.md, each with what to look at and
what each outcome means.
```

### Step 4 — Verify Consistency

Check, line by line:

- Every behaviour in `NAME.md` has a design element.
- Every hardware access is cited, or in the unverified list.
- Every test uses only what an earlier ladder step proved.
- Every wait is bounded.
- Every report line reads clearly to someone with the board in front of
  them, names things as the board or the chip prints them, fits the 60
  columns inside the frame, and uses
  glossary terms.
- Every evidence line is printed by one MAME case, or the design says
  why no tap can inject it.
- Writes go only to RAM, video RAM and chip registers: a SCSI drive,
  a floppy and the clock chip's settings stay as they were
  (SPEC.md, rule 4).

### Step 5 — Present to the User

Write the file.  In the chat, give the key design decisions and the
unverified facts.

## Style Guidelines for the Design Document

- **Be concrete.**  Tables, code and pseudocode in place of prose
  about what the code might look like.
- **Keep sections short.**  One question per section; past about 40
  lines, split it.
- **Fenced code blocks** with the language (`asm`, `c`, `make`, none
  for pseudocode).
- **Cross-reference the spec.**  Name the section of `NAME.md` or
  SPEC.md a design element implements.
