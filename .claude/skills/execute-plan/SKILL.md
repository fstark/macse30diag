---
name: execute-plan
description: "Execute a *_PLAN.md file phase by phase with build-and-test gates. Use when: a milestone plan exists and is to be implemented. Handles build, test, git commit per phase, stops at the runs on the real SE/30 in the last milestone, and prunes completed work from the plan."
argument-hint: "Path to a *_PLAN.md file, or enough info to fint it (ie: implementetion plan for FEATURE_X)"
---

# Execute Plan

Run a `*_PLAN.md` file phase by phase with automated build, test, and
commit gates. The agent works unattended after an initial clarification
round.

## When to Use

- A `*_PLAN.md` document exists with numbered phases/tasks
- Each phase names its files, its MAME cases and its fence
- You want one git commit per phase with automatic testing

## Procedure

### Step 0 — Read and Clarify

1. Read the entire `*_PLAN.md` file.
2. Read the docs it references: the design, the milestone spec, `docs/SPEC.md`.
3. Identify phases and their tasks.
4. If necessary, **Ask the user ONE round of questions**, for instance if the plan has ambiguities, references files that don't exist, or depends on external information. Or if the plan is too large and you suggest implementing some phases.
5. After the implemenation starts, **do not ask further questions**. Run to
   completion unattended.

### Step 1 — Execute Each Phase

For each phase (in order), repeat the following loop.

A phase whose status is `Fred` is the user's: the runs on the real
SE/30, which need a flash. Only the plan of the last milestone has
one. Stop before it and go to Step 2, leaving that phase in the plan.

#### 1a. Announce

Log which phase and task number you are starting. Use the todo list
tool to track progress across phases. Set the phase's status to
**In progress** in the plan's table.

#### 1b. Implement

Apply the code changes described in the task. Use search-and-replace,
multi-file edits, or terminal commands as appropriate. Follow these
rules:

- **Read before writing.** Always read files before modifying them.
- **Grep to find all sites.** Before renaming a symbol, `grep -rn` to
  find every occurrence. After renaming, grep again to confirm zero
  residual references.
- **Respect exclusions.** If the plan says "skip src/cpu/", do not
  touch files in that directory.
- **One phase = one logical unit.** Do not mix changes from different
  phases in the same commit.

#### 1c. Build

Run the plan's build gate (default: `make`). If the build fails:

1. Read the error output.
2. Diagnose: usually a missed rename site or typo.
3. Fix the issue.
4. Rebuild. Repeat up to 3 times.
5. If still failing after 3 attempts, **revert the phase** (see below),
   mark it as skipped with a reason, and move to the next phase.

To revert a phase, restore the files it changed
(`git checkout -- <those files>`) and delete the files it created.
Leave every other path alone: the user edits docs in parallel.

#### 1d. Test

Run the plan's test gate (default: `make test`).

If tests fail:

1. Read the test output.
2. Diagnose and fix the ROM or the harness. An expected report is
   right unless the design says otherwise.
3. Rebuild and retest. Repeat up to 3 times.
4. If still failing after 3 attempts, **revert the phase** (as in 1c),
   mark it as skipped with a reason, and move to the next phase.

#### 1e. Commit

Set the phase's status to **Done** in the plan's table. If the phase
differed from the plan, say how and why under the plan's
implementation notes. Then commit the phase's own paths, plan included:

```sh
git add <the files this phase created or changed>
git commit -m "m1: phase N — <brief description>"
```

Use the commit message of the phase's fence. Do not use `--no-verify`.

### Step 2 — Update the Plan

After all phases are attempted, or on reaching a `Fred` phase:

1. Read the `*_PLAN.md` file again.
2. **Remove the sections of completed phases.** Keep the status table
   and the implementation notes.
3. **Keep skipped/deferred phases** with a note explaining why they
   were skipped (e.g., "Skipped: build failed due to X", "Deferred:
   task definition was ambiguous"). Keep a `Fred` phase as written.
4. If every phase was completed, the plan is its status table, its
   implementation notes, the completion date and the commit range.
5. `git add` and `git commit` the updated plan file.

### Step 3 — Summary

Report to the user:

- How many phases were completed
- How many were skipped (with reasons)
- The git commit range (first..last)
- MAME's picture of the case with no fault: show it
- What the milestone added to "For the real SE/30" in SPEC.md
- If the plan stopped at a `Fred` phase: the files to flash, what to
  look at on the Mac's screen, and what each outcome means

## Error Handling

| Situation | Action |
|-----------|--------|
| Build fails after 3 fix attempts | Revert phase, mark skipped, continue |
| Test fails after 3 fix attempts | Revert phase, mark skipped, continue |
| Plan task is ambiguous or incoherent | Skip with note, continue |
| Plan references files that don't exist | Skip task, note in plan |
| A phase depends on a skipped phase | Skip dependent phase too |
| A phase's status is `Fred` | Stop before it, go to Step 2 |

## Constraints

- **Do not ask questions after Step 0.** Run unattended.
- **Do not push.** Only local commits. The user pushes when ready.
- **Do not use `--force` or `--no-verify`.** Safety first.
- **Do not modify files outside the plan's scope.** If the plan says
  "skip src/cpu/", honor that even if grep finds matches there.
- **Preserve the test suite.** Never modify test golden files (the
  expected reports) or test scripts to make tests pass.
