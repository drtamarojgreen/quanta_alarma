# Development Plan & Roadmap for QuantaAlarma (`v2.0.0`)

This document tracks the completed engineering phases (`v1.0.0` through `v2.0.0`) and the next-phase roadmap for QuantaAlarma, adhering strictly to the dependency-free C++17 architecture and SDD empirical verification standards.

## Phase I: Core Detection, XML Rule Engine, Scoring & Alerting — **Completed (`v1.0.0`–`v1.2.0`)**
See [docs/phase_i_plan.md](phase_i_plan.md) for task-level deliverables.
- Pure C++17 project scaffolding (`Makefile`, `include/`, `src/`, `data/`, `tests/`).
- Dependency-free XML parser (`XmlParser`), schema validator & FNV-1a checksummer (`XmlRuleLoader`), and externalized XML stores (`detection_rules.xml` with `<calibration>`, `revision_rules.xml`, `alert_rules.xml`, `scoring_rules.xml`, `profiles.xml`).
- `AnalysisEngine` (ECMAScript regex scanning, XML-calibrated / statistical confidence, inline suppressions), `RiskScorer` (normalized `0`-`100` weighted scoring), `AlertingSystem` (tiered `LOW`-`CRITICAL` template interpolation), `ConfigManager` (two-pass CLI precedence & `--validate-system`), and `Reporter` (`text`, `json`, `md`, `csv`).

## Phase II: Guardrail Pipeline, Multi-Domain QC & Static Artifact Auditing — **Completed (`v1.3.0`–`v1.9.0`)**
See [docs/phase_ii_plan.md](phase_ii_plan.md) for task-level deliverables.
- `ResponseReviser` (`block`, `redact`, `replace`, `annotate`) with idempotent pre- vs. post-revision risk reduction across 31 detection rules, 21 revision rules, and 11 alert rules covering safety, security, privacy, reliability, policy, code reviews, writing quality, decision making, honesty, and ethics.
- Clean production guardrail pipeline (`ILlmService`, `LocalPayloadLlmService`, `LlmProviderGateway`, `QuantaGuardPipeline`) with zero mock leakage; deterministic mock providers isolated strictly in `tests/mocks/`.
- Standalone `quanta_alarma_audit` CLI (`ArtifactAuditor`) performing recursive static validation and scoring of JSON (RFC 8259), XML, and text artifacts plus two-directory violation regression comparison (`check` / `compare` with `--fail-on-regression`).

## Phase III: Interactive Linux Terminal TUI, Side-by-Side Diffing & Hardened SDD Governance — **Completed (`v1.4.0`–`v2.0.0`)**
See [docs/phase_iii_plan.md](phase_iii_plan.md) for task-level deliverables.
- Native POSIX `termios`/ANSI 8-tab Linux Terminal TUI (`quanta_alarma_tui` & `quanta_alarma --tui`) supervising autonomous processes (`[1] Procs`), live alerts (`[2] Alerts`), per-rule/per-process rule selection (`[3] Rules`), live XML scoring rule workbench (`[4] Scoring`), score breakdown & recalculation (`[5] Scores`), audit events (`[6] Events`), macro recording/playback & XML project persistence/annotation (`[7] Workspace`), and side-by-side directory comparison (`[8] Compare`).
- Pure C++17 LCS line-by-line and unified diff engine (`ArtifactDiff`) integrated into `[8] Compare` (`d` mode cycling, `C` changes-only filter, `{`/`}` scrolling, `:compare-diff-export`).
- Hardened 19-card / 7-dimension SDD audit suite (`tests/sdd/`, 73 verified metrics, 100/100 Grade `A+`, `0` deductions) with a 10-probe adversarial hard-coded values self-test (`repo_hardcoded_auditor_self_test_percent = 100`).

## Phase IV: Live Provider Adapters, SARIF Export & Continuous Governance — **Planned (`v2.1+`)**
- **Task 4.1: Live External Provider Adapters**: Add optional stdio/JSON-RPC and POSIX socket adapter implementations behind `quanta::ILlmService` while keeping core binaries dependency-free.
- **Task 4.2: SARIF 2.1.0 Export**: Extend `Reporter` and `quanta_alarma_audit` with `--format sarif` for native GitHub Code Scanning and IDE diagnostics integration.
- **Task 4.3: Continuous Directory Watch Mode**: Add polling-based `--watch` support to `quanta_alarma_audit` and TUI `[8] Compare` auto-refresh for live artifact supervision.
- **Task 4.4: Signed XML Rule Bundle Attestation**: Extend `XmlRuleBundle` FNV-1a checksums with detached policy manifest verification for enterprise audit trails.
