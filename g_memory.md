# QuantaAlarma Project Memory

## Current Assignment
- **Completed:** Implemented targeted TUI keybinding/hotkey/compare-guard tests (`tests/TuiWorkspaceTests.cpp`) and programmatic/negative-validation tests (`tests/AnalysisEngineTests.cpp`), pushing verified `gcov` production line coverage from **84.27%** to **92.41%** (`4,565 / 4,940` lines across all 26 production `.cpp` files).
- **Status:** COMPLETE & VERIFIED (`100 / 100`, Grade `A+`, `0` deductions, `92.41%` line coverage).

## Verified Baseline (v2.0.0 / 92.41% Coverage)
- **Production Binaries (zero mock linkage, zero compiler warnings):** `quanta_alarma`, `quanta_alarma_tui`, `quanta_alarma_audit`.
- **Empirical `gcov` Line Coverage (26 production `.cpp` files):** **92.41%** (`4,565 / 4,940`) — `scoring` `96.9%`, `alerting` `95.8%`, `analysis` `92.7%`, `app` `91.8%` (20 of 26 files >= 90%, lowest file `80.9%`).
- **End-to-End Suite (`e2e_test` / `make e2e`):** `4/4` suites PASSED (real subprocess CLI flags, audit regression gating, cross-process TUI macro persistence/replay, and failing + clean Mock CI pipelines).
- **Test Suites (7/7 PASSED, 0 warnings):** `unit_test`, `qc_test`, `tui_test`, `artifact_test`, `bdd_test`, `runner_test`, `engine_test`.
- **Process-Isolated SDD Suite (`sorrel_test`):** `25/25` harness self-test checks PASSED; `19` C++ cards (`tests/sdd/cards/*.cpp`) paired 1:1 with `19` `.fact` files (`tests/sdd/facts/*.fact`), `22/22` isolated scenarios PASSED (`121` expectations verified), **100 / 100 (Grade: A+)** with **0** deductions over 40 audited production files.
