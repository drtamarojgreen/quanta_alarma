# QuantaAlarma Architecture Overview (`v2.0.0`)

QuantaAlarma is a dependency-free, modular C++17 platform for monitoring, scoring, revising, statically auditing, diffing, and alerting on LLM agent outputs and artifacts using dynamically loaded XML rule definitions.

## Production Binaries

- **`quanta_alarma` (`src/app/main.cpp`)**: Primary CLI for single-payload analysis, `--revise` sanitization, `--pipeline` end-to-end guardrail evaluation, `--validate-system` structural auditing, XML rule/profile listing, and `--tui` launcher.
- **`quanta_alarma_tui` (`src/app/tui_main.cpp`)**: Standalone POSIX `termios`/ANSI 8-tab Linux Terminal TUI with scripted verification (`--script`), `--no-color`, and direct `--compare-dirs <base> <cand>` startup.
- **`quanta_alarma_audit` (`src/app/audit_main.cpp`)**: Standalone static artifact auditor (`check`) and two-directory violation comparator (`compare`) supporting JSON, XML, and text artifacts with `text`, `json`, `md`, and `csv` reports and `--fail-on-regression`.

## Core Modules

- **XML Rule & Policy Store (`data/*.xml`)**: Declarative XML stores loaded dynamically without recompiling:
  - `data/detection_rules.xml`: 31 regex detection rules plus `<calibration>` confidence scoring parameters.
  - `data/revision_rules.xml`: 21 priority-ordered `block`, `redact`, `replace`, and `annotate` transformations.
  - `data/alert_rules.xml`: 11 tiered governance alerting rules across `LOW`, `MEDIUM`, `HIGH`, and `CRITICAL` bands.
  - `data/scoring_rules.xml`: 10 risk scoring weight/bonus rules with live TUI persistence.
  - `data/profiles.xml`: 6 policy profiles (`default`, `strict`, `safe`, `quiet`, `verbose`, `baseline`) with category weights and rule overrides.
- **XmlParser & XmlRuleLoader (`quanta::XmlParser`, `quanta::XmlRuleLoader`)**: Pure C++17 XML parser, schema validator, and FNV-1a rule bundle checksummer that discovers and validates all 5 XML stores in a rules directory (`DEFAULT_RULES_DIR = "data"`).
- **AnalysisEngine (`quanta::AnalysisEngine`)**: Scans LLM outputs and artifacts via ECMAScript regex patterns, applies XML-configured `<calibration>` (or pure statistical match-length density when uncalibrated), enforces inline suppressions, and emits deterministic `Finding` records.
- **ResponseReviser (`quanta::ResponseReviser`)**: Applies priority-ordered XML revision rules (`block`, `redact`, `replace`, `annotate`) to sanitize or annotate risky LLM responses and records `RevisionResult` audit notes.
- **RiskScorer (`quanta::RiskScorer`)**: Computes normalized numeric risk scores (`0`-`100`) weighted by rule severity, statistical confidence, category weights, and XML scoring rules (`data/scoring_rules.xml`).
- **AlertingSystem (`quanta::AlertingSystem`)**: Dynamically evaluates XML alert rules across score bands and trigger categories, interpolates message templates, and records prioritized governance alerts.
- **ArtifactAuditor & ArtifactDiff (`quanta::ArtifactAuditor`, `quanta::ArtifactDiff`)**: Recursively validates and scores JSON (RFC 8259 syntax check), XML (well-formedness check), and text artifacts against XML governance rules, compares baseline vs. candidate directories (`NEW`, `RESOLVED`, `UNCHANGED`, `SCORE_INCREASED`, `SCORE_DECREASED`), and computes pure C++17 LCS line-by-line and unified `.diff` hunks.
- **Production LLM Guardrail Pipeline (`quanta::ILlmService`, `quanta::LocalPayloadLlmService`, `quanta::LlmProviderGateway`, `quanta::QuantaGuardPipeline`)**: Clean production abstractions for registering provider backends, evaluating payloads pre- and post-revision, and measuring risk reduction with zero mock code in `include/` or `src/`.
- **Isolated Test Mocks (`tests/mocks/MockLlmService.h/.cpp`)**: Deterministic multi-provider mock adapters (`ScenarioMockLlmService`, `MultiProviderMockLlmGateway`) and mock process fixtures linked exclusively into test suites and SDD cards.
- **Autonomous Process Manager, Linux Terminal TUI & Workspace Store (`quanta::AutonomousProcessManager`, `quanta::TerminalTui`, `quanta::TuiWorkspaceStore`)**: Supervises autonomous worker processes, live XML scoring rules, score breakdowns, per-rule/per-process rule applications, macro recording/saving/playback, XML project saving/loading/annotation, and side-by-side directory comparison with interactive LCS/unified diffing across 8 views (`[1] Procs` through `[8] Compare`), using a single centralized ANSI color palette (`quanta::ansi` in `include/app/TerminalTui.h`).
- **ConfigManager (`quanta::ConfigManager`)**: Loads `.conf` files and XML profiles (`data/profiles.xml`), enforces two-pass CLI flag precedence, computes FNV-1a configuration checksums, and runs `--validate-system` structural audits.
- **Reporter (`quanta::Reporter`)**: Formats findings, revisions, alerts, guardrail pipeline summaries, and artifact audit/comparison reports into escaped JSON, CSV, Markdown, and plain-text outputs.

## Data Flow

### Runtime Guardrail Pipeline (`quanta_alarma`)
1. Input text arrives via CLI argument, `--stdin`, or `--pipeline <payload>`.
2. `ConfigManager` resolves `--config`, `--profile` (from `data/profiles.xml`), `--rules-dir` (default `data/`), and explicit CLI overrides.
3. `XmlRuleLoader` parses and validates detection rules (plus `<calibration>`), revision rules, alert rules, scoring rules, and profiles.
4. `AnalysisEngine` scans the payload and produces `Finding` objects.
5. `RiskScorer` calculates the pre-revision risk score (`0`-`100`).
6. `ResponseReviser` applies XML revision rules (under `--revise` or `--pipeline`) and `AnalysisEngine` + `RiskScorer` re-score the revised payload to measure risk reduction.
7. `AlertingSystem` evaluates XML alert rules against the score and findings, triggering prioritized alerts.
8. `Reporter` outputs structured `text`, `json`, `md`, or `csv` reports; the CLI returns exit code `1` when the threshold is met or exceeded (`2` on configuration/XML/runtime errors).

### Static Artifact Audit & Directory Diff (`quanta_alarma_audit` & TUI `[8] Compare`)
1. Target directory (or baseline + candidate directory pair) is traversed recursively for `.json`, `.xml`, and text artifacts.
2. `ArtifactAuditor` runs format-specific syntax/integrity validation alongside `AnalysisEngine` and `RiskScorer` per file.
3. For two-directory comparison, `ArtifactAuditor` aligns relative paths, classifies violation deltas (`NEW`, `RESOLVED`, `UNCHANGED`), and computes directory-level risk delta.
4. `ArtifactDiff` computes LCS line-by-line alignments and unified diff hunks on demand for interactive TUI inspection (`[8] Compare`, `d`/`C`/`{`/`}`) or `.diff` patch export.
