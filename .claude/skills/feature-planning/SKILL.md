---
name: feature-planning
description: "Turn a design document (NAME_DESIGN.md) into a phased implementation plan (NAME_PLAN.md): buildable, testable, committable phases, each ending on a fence. Only the plan of the last milestone ends on runs on the real SE/30. Use when: a design document exists and implementation is to start; reviewing or extending an existing plan."
argument-hint: "Path to the design document, e.g. docs/m1-hello/HELLO_DESIGN.md"
---

# Feature Planning

Turn a design document into a phased implementation plan.  The input
is `NAME_DESIGN.md` (how the milestone is built); the output is
`NAME_PLAN.md` beside it (the exact sequence of work).

The plan is executed by the **execute-plan** skill, which expects
numbered phases, build and test gates, and a status table.

## Ground Rules

- **Read first.**  The design, the milestone spec, `docs/SPEC.md`,
  and `GLOSSARY.md` at the repo root if it exists.
- **Check the design against the code.**  Every file, label and
  function the design builds on still exists under that name.  Flag
  what is stale to the user before planning.
- **Every phase ends green.**  The image builds and every MAME case
  written so far passes.
- **One commit per phase.**
- **The fence comes first.**  A phase is fenced by what the harness
  can check.  When the harness lacks a piece the milestone needs
  (in M1: the build, the MAME run, the picture turned into text),
  building that piece is the first phase.
- **Expected reports are written before the code.**  Each phase lists
  its MAME cases with the expected report copied from the design.
  The executor makes the ROM match the file.
- **One ladder step or one chip per phase**, with its no-fault case
  and its injected-fault cases.
- **Be maximally concrete.**  Name every file to create or change,
  every routine with its registers or its signature, every table
  entry.  The executor reads the design for the reasons, the plan for
  what to do.
- **The runs are Fred's, and all in the last milestone.**  A plan
  before it has no flash phase and runs without the user.  Its last
  phase adds what only a run can settle to "For the real SE/30" in
  `docs/SPEC.md`, and saves MAME's picture of the case with no fault
  in `docs/mN-name/`.  The plan of the last milestone ends on the
  runs, a phase with status `Fred`.

## Procedure

### Step 1 — Read Design and Spec

1. Read `NAME_DESIGN.md`, `NAME.md` and `docs/SPEC.md`.
2. Read the source files the design builds on.
3. Flag to the user anything stale in the design.

### Step 2 — Determine Phase Order

1. **Harness and build**: the pieces of the fence this milestone
   lacks.
2. **Constants and tables**: addresses, chip table entries, strings.
   The image builds and its report is unchanged.
3. **Routines that touch no new hardware**: text, formatting, the
   register walk itself.  Each with its cases.
4. **Tests, in ladder order**: one per phase, each with its cases.
5. **The whole report**: the cases that check several tests together.
6. **For the real SE/30, and the picture.**  In the last milestone:
   the runs.

Within a phase, order the sub-tasks so the image builds after each.

### Step 3 — Write the Plan Document

Create `NAME_PLAN.md` beside the design.  Follow this format exactly:
execute-plan depends on it.

````markdown
# Milestone Name — Implementation Plan

Design: [NAME_DESIGN.md](NAME_DESIGN.md)
Spec: [NAME.md](NAME.md)

| Phase | Description | Status |
|-------|-------------|--------|
| 1 | One-line summary | |
| 2 | One-line summary | |
| N | For the real SE/30, and the picture | |

Build gate: `make`
Test gate:  `make test`

## Implementation notes

(Filled in by the executor: where a phase differed from the plan,
and why.)

---

## Phase 1 — Title

One paragraph: what this phase achieves and why it comes here.

### 1.1 — Sub-task title

Which file to create or change, and what goes in it: labels, register
conventions, signatures, table entries.

```asm
; the exact interface or data
```

### 1.2 — MAME cases

For each case: its name, the injected fault, the expected report.

### Fence

- [ ] `file.s` has routines X, Y
- [ ] `make test` passes, with cases A, B
- [ ] Commit: `"m1: phase 1 — brief description"`

---

## Phase N — For the real SE/30, and the picture

- Add to "For the real SE/30" in SPEC.md: each thing only a run can
  settle, what to look at, what each outcome means.
- Save MAME's picture of the case with no fault in `docs/mN-name/`.

### Fence

- [ ] SPEC.md has the rows, the picture is saved
- [ ] Commit: `"m1: phase N — for the real SE/30"`
````

The plan of the last milestone ends on this phase instead, with
status `Fred` in the table:

````markdown
## Phase N — Runs on the real SE/30

- Flash: the files `make simm` writes, one per chip.
- Look at: what the screen must show, line by line.
- Answers: the rows of "For the real SE/30" each run settles, in
  what order, and how to read each outcome.
- Ends when: what the screen must show for the milestone to be done.
````

### Step 4 — Write Each Phase

For every phase that builds:

- **What to build**: files to create and to change (full path),
  routines by name with registers or signatures, algorithms as
  pseudocode or a pointer to the design's section.
- **MAME cases**: the case's name, its fault script, its expected
  report.
- **Fence**: the files that exist, the cases that pass, the commit
  message (`"mN: phase P — brief description"`).

For the last phase: the rows added to "For the real SE/30", each with
what to look at and how to read each outcome.  A reading the ROM
takes for the runs alone (a raw value shown on the screen) is listed
with the phase that adds it.

For the runs of the last milestone: what to flash, what to look at,
which rows of the list each run answers, what ends the loop.

### Step 5 — Verify the Plan

- **Completeness**: every file, routine, table entry and report line
  of the design is in exactly one phase.
- **Order**: each phase depends only on earlier ones.
- **Green**: after each phase the image builds and the cases pass.
- **Coverage**: every evidence line of the design's Report section is
  printed by a case in some phase, or listed as not injectable.
- **Real SE/30**: every unverified fact of the design is settled by a
  MAME case or added to "For the real SE/30".

### Step 6 — Present to the User

Write the file.  In the chat: how many phases, the progression, what
is left for the real SE/30, and any problem found in the design.

## Phase Sizing

- **30 to 90 minutes of work per phase.**  Longer: split.  Under 15
  minutes: merge with a neighbour.
- **At most 5 sub-tasks per phase.**

## Status Tracking

execute-plan sets the status column as it works:

| Status | Meaning |
|--------|---------|
| *(empty)* | Not started |
| **In progress** | Being implemented |
| **Done** | Complete and committed |
| **Skipped: reason** | Could not be completed |
| `Fred` | The user's: the runs on the real SE/30, in the last milestone |

When the plan is finished, execute-plan cuts it down to this table
and the implementation notes.
