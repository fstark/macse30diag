# M6 Passes — Implementation Plan

Design: [PASSES_DESIGN.md](PASSES_DESIGN.md)
Spec: [PASSES.md](PASSES.md)

| Phase | Description | Status |
|-------|-------------|--------|
| 1 | The pass loop, the bench's stop, whole rows, PASS n, the RAM zone's frame; every case at the end of pass 1 | Done 2026-11-21 |
| 2 | Kept captures and tallies, the merge, "came and went", the once-only actions | Done 2026-11-21 |
| 3 | Video RAM's lines in later passes | Done 2026-11-21 |
| 4 | The cell test and its RAM zone | Done 2026-11-21 |
| 5 | For the real SE/30, the docs, and the picture | Done 2026-11-21 |

Build gate: `make`
Test gate:  `make test`

## Implementation notes

- **Phase 1.** The bench's two taps on `pass_number` and `pass_limit` act only on accesses made from `c_main`'s code (`CURPC` between `c_main` and its end, from `nm -S`): step 3's video RAM test writes and reads those addresses too, and the read tap made its cell test see a bad cell. `make test` takes 26 s (the cases now end at the first summary, about 2 s emulated).
- **Phase 2.**
  - `scsi_first` is `scsi_reset_done`, starting at 0: the image has no `.data` (`rom.ld`), so no variable can start at 1.
  - **A MAME crash, fixed in the bench.** Cases of two passes or more crashed MAME before the picture, now and then (crash reports: `via2_out_a`, then the Lua change notifier, `lua_topointer`). MAME's `add_change_notifier` calls its function through the Lua thread that made it. Once the case script had run, the collector freed that thread, and the next map change crashed MAME. Before M6 the map changed only in pass 1, before any collection; now `ram_test` sets the RAM size code in every pass. `bench.start` keeps the script's thread (`coroutine.running()`).
  - The CURPC state entry is fetched once (`bench.curpc`), not at every tap call.
  - MAME still ends every run with a crash on its way out (exit code 139: `~address_space` frees a Lua reference after the Lua state is closed), as it did before M6. The picture is written by then; the bench ignores the exit code.
- **Phase 3.** As planned; both cases passed on their first run.
- **Phase 4.**
  - **Timing, in MAME:** one 1 MB part takes 5.5 s emulated (a 4 MB slice about 22 s), as the prototype measured. A case of two passes at 8 MB ends at about 26 s emulated, of three passes at about 50 s; `make test` takes 22 s for 83 cases.
  - `cells.c` is built with `-O2` (`Makefile`): under `-Os`, GCC spilled the good-bit mask and the address to the stack inside each sweep, which ran at 7 s per MB. The counting of a wrong read is out of line (`note`) for the same reason.
  - The variable for the RAM pass is `ram_pass`, and the sum that tells a slice found something is `found()`.
- **Phase 5.** `clean.png` is the `passes-3` case: three passes at 8 MB, the first RAM pass done. SPEC.md has the M6 decisions, the RAM zone in the example report, the facts (four SIMMs at once, the caches), open points 12 and 16, and five rows for the real SE/30.
