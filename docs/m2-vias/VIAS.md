# M2 VIAs — Spec

The second milestone of [SPEC.md](../SPEC.md): the C runtime (the workspace, the stack, the exception vectors), the register walk, and step 4 of the ladder, VIA1 and VIA2.

## What it adds

- **The workspace**: once video RAM has passed, the stack and the variables go in page 1 of video RAM, and the code goes on in C. Steps 1 to 3 stay as they are, in assembly with no workspace.
- **The exception vectors**: every vector of the image leads to one handler. An exception nobody expected stops the ROM and says so on the summary row.
- **The register walk**: one routine, driven by a table per chip, that checks the data lines, the register lines, the timers' clock and the interrupt of a chip. VIA1 and VIA2 are its first two table entries; the SCC and SCSI join in M4.
- **Step 4, VIA1 and VIA2**: one line each in the report, with their evidence lines when they fail.
- **The summary** counts the faults of every step, and says "Nothing more is tested in this version." until main RAM comes (M3).
- **The title** is `SE/30 DIAG 0.2`.

M2 does not switch the overlay off and does not touch main RAM.

## Decisions

Decided by Fred on 2026-11-21:

- **One milestone**: the C runtime and the VIAs together. The runtime has no report line of its own, so on its own it would have no fence.
- **The walk writes only the registers that drive no pin**: the timer latches, the shift register (shifting off), the interrupt enable register (the CPU masked). The port direction registers and the control registers drive pins: the overlay, the screen page, the clock chip, the ADB lines. They are only read. A register line that the safe registers cannot reach is listed as not tested, in the design.
- **An 8-bit chip's bits and lines are named by the chip's own pins**: `data bit 5` is the VIA's D5, `register line RS2` its RS2. The CPU's lines for them are in the design.
- **The timers are checked for their rate against a CPU busy loop**, within ±25%, and the count per loop is shown on the VIA's line. MAME's loop speed can differ from the board's (ROM wait states), so the expected count is MAME's until a run in M7 calibrates it. The two VIAs count the same clock, so their counts over the same loop must also agree with each other. A video interrupt reference was dropped: MAME raises it every second frame, so its real rate is not known; the clock chip's one-second tick was dropped for its 1 to 2 s at power on and its dependence on a chip tested later.
- **An exception nobody expected** puts `Stopped: exception N at XXXX XXXX` (the vector number and the PC) on the summary row, and the CPU stops. A bus error from a chip that does not answer is expected: the test catches it and the chip's verdict is NO ANSWER.
- **The title carries the version**, raised once per milestone: 0.2 now.

Settled in the design on 2026-11-21, told to Fred:

- **The register lines are checked before the data lines.** With a broken register line, the data walk's many writes could land on a port direction register and drive the clock chip's pins. The register line check makes few writes, with the clock chip's bits at 0, and the data walk runs only once the register lines passed. A data line fault can then show as a register line fault: the verdict is right, the evidence line may be wrong.
- **NO ANSWER** is a bus error on the first access, or no bit following a write: a floating bus that holds the last value written is caught too. A broken register line RS1 can also show as NO ANSWER: every register the walk may write has RS1 set.
- **What depends on a failed check is not tested**, and the report says so in one line: `not tested: timers, interrupt`.
- **The VIA lines are drawn once both VIAs are tested**, because the timers of the two are compared. That is about 30 ms after the first VIA test begins.

## The screens

With no fault:

```
╔══════════════════════════════════════════════════════════════╗
║ SE/30 DIAG 0.2                                               ║
╟──────────────────────────────────────────────────────────────╢
║ CPU and ROM       code is running                         OK ║
║ ROM checksum      3A7F19C2                                OK ║
║ Video RAM         64K                                     OK ║
║ VIA1              registers, interrupt, timer 7834        OK ║
║ VIA2              registers, interrupt, timer 7833        OK ║
║                                                              ║
  ... rows 9 to 38 empty inside the frame ...
╟──────────────────────────────────────────────────────────────╢
║ No fault. Nothing more is tested in this version.            ║
╚══════════════════════════════════════════════════════════════╝
```

A VIA fault, for example:

```
║ VIA1              registers, timers, interrupt          FAIL ║
║   data bit 5 reads 0 whatever is written                     ║
║   not tested: timers, interrupt                              ║
║ VIA2              registers, interrupt, timer 7833        OK ║
...
║ 1 fault. Nothing more is tested in this version.             ║
```

The counts (7834) are illustrations: the real ones are MAME's, measured in the implementation. The design gives every line the milestone can print.

## What the tests show

| Case | Fault | Shows |
|---|---|---|
| clean | none | both VIA lines OK |
| VIA data bit | one data bit of one VIA stuck, inverted, or following another | its evidence line |
| VIA register line | a register line with no effect | its evidence line |
| VIA timer | a timer that does not count, or counts at the wrong rate | its evidence line |
| VIA interrupt | the interrupt never reaching the CPU, or stuck on | its evidence line |
| VIA silent | every register of one VIA reads the same, whatever is written | NO ANSWER |
| both VIAs, ROM | faults in several steps | the summary counts them |
| unexpected exception | an exception forced in C | the `Stopped:` summary |

Faults are injected with read and write taps on the VIA's addresses (SPEC.md, "Cases"). What no tap can inject is listed in the design, with why.

For the real SE/30, M2 adds rows to the list of SPEC.md: the VIAs' facts the design could only take from MAME (the design lists them).

## Done when

- `make test` passes, with every case of the design.
- The clean case reads as above, and MAME's picture of it is saved here and has been looked at.
- SPEC.md's hardware facts, open points and "For the real SE/30" carry what M2 learned.
