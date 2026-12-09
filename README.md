# QuantaAlarma

QuantaAlarma (`v2.0.0`) is a dependency-free C++17 monitoring, quality-control revision, risk scoring, static artifact auditing, directory diffing, alerting, and Linux Terminal TUI platform for supervising autonomous Large Language Model (LLM) agent outputs.

## Key Capabilities
- **Dynamic XML Rule Engine (`data/`):** Loads and hot-reloads five declarative XML stores without recompiling:
  - `data/detection_rules.xml` — 31 detection rules plus XML `<calibration>` confidence parameters (`max_length_boost`, `length_divisor`, `early_window_chars`, `early_position_boost`).
  - `data/revision_rules.xml` — 21 priority-ordered `block`, `redact`, `replace`, and `annotate` transformations.
  - `data/alert_rules.xml` — 11 tiered governance alert rules across `LOW`, `MEDIUM`, `HIGH`, and `CRITICAL` bands.
  - `data/scoring_rules.xml` — 10 baseline risk scoring rules (category/rule weights and severity bonuses), editable live in the TUI.
  - `data/profiles.xml` — 6 declarative policy profiles (`default`, `strict`, `safe`, `quiet`, `verbose`, `baseline`).
- **Multi-Domain Governance & Quality Control:** Covers safety, security, privacy, reliability, policy, **code reviews**, **writing quality**, **decision making**, **honesty**, and **ethics** with deterministic FNV-1a configuration checksums and pre- vs. post-revision risk reduction.
- **Static Artifact Audit & Directory Diff CLI (`quanta_alarma_audit`):** Recursively validates and scores **JSON**, **XML**, and **text** artifacts in a directory (combining strict RFC 8259 JSON syntax validation, XML parsing, text integrity checks, and XML governance rules) and compares violations between two directories (`check` and `compare` subcommands with `text`, `json`, `md`, and `csv` reports plus `--fail-on-regression`).
- **Guardrail Pipeline & Isolated Test Mocks:** Production code provides clean `ILlmService`, `LocalPayloadLlmService`, `LlmProviderGateway`, and `QuantaGuardPipeline` interfaces with zero mock leakage; deterministic mock providers (`ScenarioMockLlmService`, `MultiProviderMockLlmGateway`) live strictly under `tests/mocks/` and are linked only into test and SDD targets.
- **Linux Terminal TUI (`quanta_alarma_tui` / `quanta_alarma --tui`):** Native POSIX `termios`/ANSI 8-tab terminal application for:
  - `[1] Procs` — autonomous process lifecycle & quarantine controls
  - `[2] Alerts` — live governance alert feed
  - `[3] Rules` — per-rule and per-process rule application selection
  - `[4] Scoring` — live XML scoring rule review, editing, addition, and saving
  - `[5] Scores` — score breakdown & live recalculation
  - `[6] Events` — lifecycle audit log
  - `[7] Workspace` — macro recording/saving/playback and XML project saving/loading/annotation
  - `[8] Compare` — side-by-side artifact directory comparison with interactive LCS line-by-side and unified diffing (`d`, `C`, `{`/`}`, `:compare-diff-export`)
- **Hardened SDD Empirical Quality Governance:** Process-isolated 19-card C++ Specification-by-Data suite (`./tests/sdd/run_sdd_suite.sh`, 22 scenarios across 19 `tests/sdd/facts/<card>.fact` files + 25-check adversarial harness self-test in `tests/sdd/selftest/`). Each self-registering zero-expectation `SDD_CARD` in `tests/sdd/cards/<card>.cpp` runs in an isolated subprocess and temporary working directory with per-scenario timeouts, strict `.fact` parsing (unused facts, duplicate keys, missing `Spec:`/`Expect`, and typos fail with exit code `2`), and 7-dimension repository quality auditing (including a 10-probe adversarial hard-coded values self-test).

## Building and Running (Linux / POSIX / MinGW)

```bash
# Build all 3 binaries (CLI, TUI, Audit CLI) and run all 7 test suites + 19-card SDD suite
make all

# Build and launch the Linux Terminal TUI (or open directly in side-by-side directory compare)
make tui
./quanta_alarma_tui
./quanta_alarma_tui --compare-dirs ./baseline_dir ./candidate_dir

# Inspect loaded XML rules, profiles, and audit system structure
./quanta_alarma --validate-system
./quanta_alarma --list-rules
./quanta_alarma --list-revision-rules
./quanta_alarma --list-alert-rules
./quanta_alarma --list-scoring-rules
./quanta_alarma --list-profiles

# Evaluate a live payload through the full guardrail pipeline as JSON
./quanta_alarma --pipeline "Use password=example_secret to connect" --format json

# Static check and two-directory violation comparison of JSON, XML, and text artifacts
make audit
./quanta_alarma_audit check ./artifacts --format md
./quanta_alarma_audit compare ./baseline_dir ./candidate_dir --format json --fail-on-regression

# Run all 7 unit/integration/BDD suites, E2E CLI/macro/Mock-CI suite, and isolated SDD suite
make test
make e2e
make sdd
```

## Architecture, Plans & Documentation
- [Architecture Overview](docs/architecture.md) & [Concise Module Map](docs/architecture_overview.md)
- [Rule Authoring Guide](docs/rule_authoring_guide.md) (Detection, Revision, Alert, Scoring, Profiles & Confidence Calibration)
- [Development Roadmap](docs/plan.md) ([Phase I](docs/phase_i_plan.md), [Phase II](docs/phase_ii_plan.md), [Phase III](docs/phase_iii_plan.md))
- [Enhancements & Delivery Tracker](docs/enhancements.md)
- [System Structural Restrictions](RESTRICTIONS.md) & [Enhancement Standards](docs/RESTRICTIONS_ENHANCEMENTS.md)
- [Troubleshooting Guide](docs/troubleshooting.md), [FAQ](docs/FAQ.md), [Glossary](docs/glossary.md), & [Quanta Spectrum Contributions](docs/quanta_spectrum_contributions.md)

## Contributing
1. Review `RESTRICTIONS.md` and `docs/RESTRICTIONS_ENHANCEMENTS.md` before submitting changes (pure C++17 STL, zero raw `new`/`delete`, zero empty `catch` blocks, zero mock leakage in production, zero hard-coded numeric heuristics/macros/duplicated constants, explicit error propagation).
2. Add or update XML rules, profiles, or calibration parameters under `data/` and verify with `make test` and `make sdd`.
3. Ensure `./build/sorrel_test tests/sdd/facts/repo_*.fact` maintains `100/100` (Grade `A+`, `0` deductions) across all 7 quality dimensions.
