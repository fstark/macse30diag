# M4 SCC and SCSI — Spec

The fourth milestone of [SPEC.md](../SPEC.md): two more chips of step 6, the serial chip (SCC, UG12) and the SCSI chip (UI12), as two more entries of the register walk, each with what only it needs.

## What it adds

- **The serial chip (SCC, UG12)**: reset by the ROM, then its data and register lines, its interrupt, its clock, and an internal loopback: bytes sent to itself must come back. Nothing leaves the serial ports.
- **The SCSI chip (UI12)**: its data and register lines, then its bus side, the chip talking to itself: each bus line it drives must read back, and, on a terminated bus, no two may move together and none may be on when nothing drives it.
- **Two lines in the report**, after Main RAM, with their evidence lines.
- **The title** is `SE/30 DIAG 0.4`.

## Decisions

Decided by Fred on 2026-11-21:

- **One SCSI test, the full one.** A board with this ROM in it is a board under repair; its drive, if any, is not the point. The test drives the bus lines and reads them back, which catches the chip's bus side and shorts or stuck lines on the traces to the connectors: the "no SCSI" fault of leaking capacitors. It still never writes to a drive:
  - it never asserts select together with any device's address bit, so no device is ever addressed;
  - it never sends a command;
  - it pulses the bus reset once, at the start of the test, to check that line. A drive drops what it was doing, which at power on is nothing.
- **Shorts are tested only on a terminated bus** (decided 2026-11-21, after the research). The SE/30 board has no SCSI terminators: the internal drive or a terminator plug provides them. With nothing plugged in, a line nobody drives floats and reads at random. The ROM first reads the bus with nothing driven: if every line reads off, the full test runs; if not, it checks only that each line can be driven, and says so:

  ```
  SCSI UI12         registers, bus lines driven              ✓
    bus: BSY, DB3 on with nothing driving them
    plug in a drive or a terminator: if they stay on, they
    are stuck on; then the shorts are tested too
  ```

  A line stuck on looks the same as a bus with no terminator: the ROM cannot tell them apart, the person at the board can, by plugging one in.

- **No SCSI interrupt and no parity line in M4** (decided 2026-11-21): MAME cannot raise the interrupt by loopback, has no parity line, and the schematic and MAME disagree on the interrupt wire's polarity. Neither could be checked before a run; they can be added in M7, at the board.
- **The serial test stays inside the chip.** The ports' line drivers stay off and the handshake lines unchanged: nothing reaches a modem or a printer. The chip's internal loopback tests its transmitter, receiver and clock. Testing the ports themselves needs a loopback plug: a later option.
- **The ROM resets the serial chip first**: it has no reset line on the SE/30. Both ports' handshake lines go to their "off" state, as at a normal power on, and the chip cannot raise a stray interrupt.
- **The lines**:

  ```
  SCC UG12          registers, interrupt, clock 3.67 MHz     ✓
  SCSI UI12         registers, bus lines                     ✓
  ```

  The serial clock is checked within ±5% against the VIAs' clock, which step 4 measured. (MAME's serial clock is 3.6864 MHz, the board's 3.672 MHz.)
- **Every line is read as by someone with the board in front of them** (AGENTS.md, "The user first"): chips by their position, pins by the chip's own names, numbers with their unit.

## What the tests show

| Case | Fault | Shows |
|---|---|---|
| clean | none | both lines ✓ |
| a data line | stuck, on either chip | its evidence line |
| a register line | on either chip | its evidence line |
| silent | a chip that reads the same whatever is written | `no answer` |
| serial clock | too fast or too slow | the clock line |
| serial loopback | bytes come back wrong | the loopback line |
| serial interrupt | never arrives | its line |
| SCSI bus line | a line that stays off when driven, or two lines shorted | its line |
| SCSI bus not terminated, or a line stuck on | lines on with nothing driving them | the lines named, the advice, and ✓ if every line can be driven |

For the real SE/30, M4 adds rows to the list of SPEC.md: the chips' real addresses, the serial clock on the board, what an unterminated bus reads, and a connected drive noticing nothing but the reset.

## Done when

- `make test` passes, with every case of the design.
- The clean case reads as above, and MAME's picture of it is saved here and has been looked at.
- SPEC.md's hardware facts, open points and "For the real SE/30" carry what M4 learned.
