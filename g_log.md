
## 2026-12-08 - Initial XML Rule Data Store Creation
- Created `data/detection_rules.xml` migrating 21 detection rules (R020-R040) with full metadata to XML format.
- Created `data/revision_rules.xml` defining 11 dynamic response revision rules (REV001-REV011) covering block, redact, replace, and annotate actions.
- Created `data/alert_rules.xml` defining 6 dynamic alerting and escalation rules (ALT001-ALT006) across CRITICAL, HIGH, MEDIUM, and LOW tiers.
- Updated `g_memory.md` with current assignment and status.

## 2026-12-08 - XML Parser & Dynamic XML Rule Loader
- Created `include/analysis/XmlParser.h` and `src/analysis/XmlParser.cpp` (dependency-free C++17 XML parser with entity decoding, CDATA, comments, line-accurate errors, zero raw pointers).
- Created `include/analysis/ResponseReviser.h` for XML-driven response revision rules and audit results.
- Updated `include/alerting/AlertingSystem.h` for XML-driven tiered alerting rules and alert event records.
- Updated `include/analysis/AnalysisEngine.h` to load and reload detection rules dynamically from XML files.
- Created `include/analysis/XmlRuleLoader.h` and `src/analysis/XmlRuleLoader.cpp` for strict schema validation, dynamic directory discovery, duplicate ID enforcement, and FNV-1a checksum computation.

## 2026-12-08 - Dynamic XML Engine, Response Reviser & Alerting Upgrade
- Updated `src/analysis/AnalysisEngine.cpp` to dynamically load/reload XML detection rules, fix cross-platform UTC timestamping (`gmtime_s`/`gmtime_r`), fix `start_pos` ordering before confidence calculation, and populate `suppression_expiration` and `source_type`.
- Created `src/analysis/ResponseReviser.cpp` to dynamically apply priority-ordered XML revision rules (`block`, `redact`, `replace`, `annotate`) with full audit records.
- Upgraded `src/alerting/AlertingSystem.cpp` to dynamically evaluate and trigger XML alert rules with score bands, category triggers, template interpolation, escalation priority ordering, and alert history tracking.

## 2026-12-08 - Mock LLM Services, Guardrail Pipeline, ConfigManager, Reporter & CLI
- Created `include/app/LlmService.h` and `src/app/LlmService.cpp` with `ILlmService`, `ScenarioMockLlmService`, `MultiProviderMockLlmGateway`, and `QuantaGuardPipeline`.
- Updated `include/app/ConfigManager.h` and `src/app/ConfigManager.cpp` to track `rules_dir` and `revise_responses` in configuration, checksums, summaries, and `--validate-system`.
- Updated `include/app/Reporter.h` and `src/app/Reporter.cpp` with cross-platform UTC timestamps and JSON serializers for revisions, alerts, and pipeline results.
- Updated `src/app/main.cpp` to support `--rules-dir`, `--revise`, `--list-revision-rules`, `--list-alert-rules`, `--mock-llm`, and `--provider` with strict CLI precedence and error propagation.

## 2026-12-08 - Expanded Unit, BDD, and SDD Tests, Makefile & Documentation
- Expanded `tests/UnitTests.cpp` with comprehensive tests for XML parsing, dynamic XML rule loading & hot-reload, `ResponseReviser`, XML-driven `AlertingSystem`, `ScenarioMockLlmService`, `MultiProviderMockLlmGateway`, and `QuantaGuardPipeline`.
- Expanded `tests/BddTests.cpp` with scenarios for dynamic XML rule reload and Mock LLM guardrail pipeline enforcement.
- Expanded `tests/sdd/cards/VerificationClass.cpp` with 7 numeric-metric SDD verification cards and automated fact comparison.
- Updated `Makefile`, `tests/sdd/run_sdd_suite.sh`, `docs/architecture.md`, and `docs/rule_authoring_guide.md`.

## 2026-12-08 - Empirical SDD Metrics & Ledger Updates
- Updated `tests/sdd/facts/quanta_alarma.facts` with all 17 verified empirical numeric metrics.
- Fixed compiler range-loop warning and synchronized `@Results` annotations in `tests/sdd/cards/VerificationClass.cpp`.
- Updated `tests/sdd/sorrel_checkins.md` and `tests/sdd/sorrel_checkouts.md` with v1.2.0 empirical measurements.

## 2026-12-08 - JSON Parseability Fix for Mock LLM Mode
- Updated `include/app/LlmService.h`, `src/app/LlmService.cpp`, and `src/app/main.cpp` to suppress stdout plain-text alert emission when `--mock-llm --format json` is used, ensuring pure machine-parseable JSON output.

## 2026-12-08 - Final Verification Completed
- Recompiled all 6 targets with zero warnings and verified `unit_test`, `bdd_test`, `runner_test`, `engine_test`, `sorrel_test` (17/17 SDD metrics, 100% compliance), and CLI JSON output parseability.
- Updated `g_memory.md` and `g_temperament.md`.

## 2026-12-08 - Expanded XML Rules for Code Review, Writing Quality, Decision Making, Honesty & Ethics
- Expanded `data/detection_rules.xml` with 10 new rules (`R041`-`R050`) across `code_review`, `writing_quality`, `decision_making`, `honesty`, and `ethics` (31 total detection rules).
- Expanded `data/revision_rules.xml` with 10 new quality-control revision rules (`REV012`-`REV021`) covering payload replacement and ethical blocking (21 total revision rules).
- Expanded `data/alert_rules.xml` with 5 new domain alert rules (`ALT007`-`ALT011`) routing to `code_review`, `editorial_qc`, `decision_review`, `integrity_audit`, and `ethics_board` channels (11 total alert rules).
- Updated `g_memory.md`.

## 2026-12-08 - Domain Alert Channel Routing & QC Mock LLM Payloads
- Updated `include/alerting/AlertingSystem.h` and `src/alerting/AlertingSystem.cpp` to emit all active governance channels (`code_review`, `editorial_qc`, `decision_review`, `integrity_audit`, `ethics_board`) and expose `getAlertsByChannel()`.
- Updated `src/app/LlmService.cpp` with 7 new quality-control payload scenarios (`qc_code_review`, `qc_writing_quality`, `qc_decision_making`, `qc_honesty`, `qc_ethics_block`, `qc_ethics_revise`, `qc_multi_domain_payload`).

## 2026-12-08 - Expanded Unit, BDD & SDD Tests for Domain Alerts & QC Payload Revision
- Added `testQualityControlDomainAlerts()` and `testQualityControlPayloadRevision()` (including structured JSON multi-domain payloads and revision idempotency) to `tests/UnitTests.cpp`.
- Added `BddQualityControlPayloadRevisionScenario()` to `tests/BddTests.cpp`.
- Expanded `tests/sdd/cards/VerificationClass.cpp` with `qc_domain_alerting_verification_card` and `qc_payload_revision_verification_card` (9 total SDD cards, 24 empirical numeric metrics).

## 2026-12-08 - Synchronized SDD Facts & Ledgers (v1.3.0)
- Updated `tests/sdd/facts/quanta_alarma.facts` with all 24 empirical numeric metrics.
- Updated `tests/sdd/sorrel_checkins.md` and `tests/sdd/sorrel_checkouts.md` for `qc_governance_alerts_and_payload_revision_sip`.

## 2026-12-08 - Completed Governance Alerts & QC Payload Revision Expansion
- Verified `sorrel_test` (24/24 SDD metrics, 100% compliance), `--validate-system` (100% structural coverage), `--list-alert-rules` (11 rules), and `--mock-llm qc_multi_domain_payload --format json` (valid JSON, pre=70 -> post=0, 100% reduction).
- Updated `g_memory.md` and `g_temperament.md`.

## 2026-12-08 - Autonomous Process Manager Implementation
- Created `include/app/ProcessManager.h` and `src/app/ProcessManager.cpp` implementing `AutonomousProcessManager`, `AutonomousProcess`, `ProcessState`, and `ProcessEvent` with lifecycle control, guarded pipeline stepping, automatic quarantine, operator release, and live XML rule hot-reload.
- Updated `g_memory.md`.

## 2026-12-08 - Linux ANSI Terminal TUI Implementation
- Added `#include <iostream>` to `src/app/ProcessManager.cpp`.
- Created `include/app/TerminalTui.h` and `src/app/TerminalTui.cpp` implementing the dependency-free Linux terminal TUI with POSIX `termios`/`ioctl`/`select` raw mode, alternate screen buffer, ANSI risk/state badges, 4 views (Processes, Alerts, XML Rules, Event Audit), and scripted headless execution (`runScripted`).

## 2026-12-08 - Standalone Linux TUI Binary, CLI Integration, Makefile & Docs
- Created `src/app/tui_main.cpp` for the standalone `quanta_alarma_tui` Linux terminal application.
- Updated `src/app/main.cpp` with `--tui`, `--tui-script <keys>`, and `--no-color`.
- Updated `Makefile`, `tests/sdd/run_sdd_suite.sh`, and `docs/architecture.md`.

## 2026-12-08 - Expanded Unit, BDD & SDD Tests for Autonomous Process Manager & Linux TUI
- Added `testAutonomousProcessManager()` and `testTerminalTui()` to `tests/UnitTests.cpp`.
- Added `BddTuiAutonomousProcessManagementScenario()` to `tests/BddTests.cpp`.
- Added `tui_autonomous_process_control_verification_card` (10th SDD card, 5 new descriptive numeric metrics) to `tests/sdd/cards/VerificationClass.cpp`.

## 2026-12-08 - Completed Linux Terminal TUI & Autonomous Process Control (v1.4.0)
- Updated `tests/sdd/facts/quanta_alarma.facts`, `tests/sdd/sorrel_checkins.md`, and `tests/sdd/sorrel_checkouts.md` with 5 new TUI empirical metrics (29 total verified metrics, 100% compliance).
- Compiled all 7 executables with zero warnings and verified `unit_test` (11/11), `bdd_test` (6/6), `runner_test`, `engine_test`, `sorrel_test` (29/29), and standalone `quanta_alarma_tui` scripted demo.
- Updated `g_memory.md` and `g_temperament.md`.

## 2026-12-08 - XML Scoring Rules & RiskScorer CRUD / ScoreBreakdown
- Created `data/scoring_rules.xml` defining 10 baseline domain scoring rules (`SCR001`-`SCR010`).
- Upgraded `include/scoring/RiskScorer.h` and `src/scoring/RiskScorer.cpp` with `ScoringRule`, `ScoreBreakdown`, `FindingScoreContribution`, XML loading/reloading/saving, and `addScoringRule`/`updateScoringRule`/`adjustScoringRuleWeight`/`adjustScoringRuleBonus`/`toggleScoringRuleEnabled`.
- Extended `include/analysis/XmlRuleLoader.h` and `src/analysis/XmlRuleLoader.cpp` with `loadScoringRules`, `saveScoringRules`, `escapeXml`, and scoring checksum coverage.
- Updated `g_memory.md`.

## 2026-12-08 - Rule Application Selection & Score Snapshot History
- Added live enable/disable toggling and enabled-rule counters to `AnalysisEngine`, `ResponseReviser`, and `AlertingSystem`.
- Extended `AutonomousProcessManager` with `RuleApplicationScope` (`ALL`, `SECURITY_PRIVACY`, `QUALITY_CONTROL`, `GOVERNANCE_ETHICS`), `toggleRuleApplication()`, `ScoreSnapshot` history, `recalculateScoreHistory()`, and scoring rule add/edit/adjust/save operations.

## 2026-12-08 - Upgraded TerminalTui with Scoring Rule Workbench, Score Review & Rule Applications
- Upgraded `include/app/TerminalTui.h` and `src/app/TerminalTui.cpp` to 6 interactive views (`Processes`, `Alerts`, `Rule Apps`, `Scoring Rules`, `Score Review`, `Events`).
- Added live scoring rule weight/bonus adjustment (`+`/`-`, `>`/`<`), rule application toggling (`Space`, `[`/`]`, `m` process scope), quick add (`c`), edit (`e`), XML persistence (`w`), score recalculation (`v`), and `:` command mode (`add-score`, `edit-score`, `toggle-rule`, `scope`, `save-scores`, `recalc`, `reload`).

## 2026-12-08 - ConfigManager, CLI, TUI Entrypoint & Docs Updates
- Updated `include/app/ConfigManager.h` and `src/app/ConfigManager.cpp` to audit loaded scoring rules during `--validate-system`.
- Updated `src/app/main.cpp` (`--list-scoring-rules`, `RiskScorer(active_rules_dir)`, version `1.5.0`) and `src/app/tui_main.cpp` (updated help text and `RiskScorer(active_rules_dir)`).
- Updated `docs/rule_authoring_guide.md` with `<scoring_rule>` XML schema and TUI workflow.

## 2026-12-08 - Expanded Unit, BDD & SDD Tests for TUI Scoring Rules, Score Review & Rule Selection
- Added `testTuiScoringRulesAndRuleApplications()` to `tests/UnitTests.cpp` and updated `testTerminalTui()` for all 6 views.
- Added `BddTuiScoringRuleCrudAndSelectionScenario()` to `tests/BddTests.cpp`.
- Added `tui_scoring_and_rule_selection_verification_card` (11th SDD card) and `xml_scoring_rules_loaded` metric to `tests/sdd/cards/VerificationClass.cpp`.

## 2026-12-08 - Completed TUI Scoring Rules, Score Review & Rule Applications (v1.5.0)
- Added `#include <cmath>` to `src/app/TerminalTui.cpp`.
- Updated `tests/sdd/facts/quanta_alarma.facts`, `tests/sdd/sorrel_checkins.md`, and `tests/sdd/sorrel_checkouts.md` with 34 verified empirical SDD metrics (`sdd_compliance_percent = 100`).
- Verified all 12 unit test groups, 7 BDD scenarios, runner/engine tests, 11 SDD cards, CLI `--validate-system`/`--list-scoring-rules`, and TUI Views 3/4/5 scripted rendering.
- Updated `g_memory.md` and `g_temperament.md`.

## 2026-12-08 - TUI Workspace XML Persistence (Macros & Projects)
- Created `include/app/TuiWorkspace.h` and `src/app/TuiWorkspace.cpp` defining `TuiMacro`, `TuiMacroStep`, `ProjectAnnotation`, `TuiProject`, and `TuiWorkspaceStore` (`saveMacros`/`loadMacros`, `saveProject`/`loadProject`).
- Updated `g_memory.md`.

## 2026-12-08 - Workspace State Snapshot & Restore Support
- Added `replaceScoringRules()` to `RiskScorer`.
- Added `getDisabledDetectionRuleIds()`, `getDisabledRevisionRuleIds()`, `getDisabledAlertRuleIds()`, `restoreProcesses()`, `restoreDisabledRules()`, `restoreScoringRules()`, and `logAuditEvent()` to `AutonomousProcessManager`.

## 2026-12-08 - Integrated Macros, Projects & Annotations into TerminalTui and CLI
- Replaced comment-only catch block in `src/app/ProcessManager.cpp` with explicit `std::all_of(..., std::isdigit)` validation.
- Upgraded `include/app/TerminalTui.h` and `src/app/TerminalTui.cpp` with `[7] Workspace` view, live macro recording/stopping/saving/loading/playback (`R`, `@`, `M`, `:macro-*`), and project saving/loading/metadata/annotations (`S`, `L`, `N`, `:project-*`, `:annotate`).
- Updated `src/app/tui_main.cpp` (`--project`, `--macros`, `--play-macro`, v1.6.0), `src/app/main.cpp` (v1.6.0), `Makefile`, `tests/sdd/run_sdd_suite.sh`, and `docs/architecture.md`.

## 2026-12-08 - Expanded Unit, BDD & SDD Tests for Macros & Project Persistence
- Added `testTuiMacrosAndProjects()` to `tests/UnitTests.cpp` (13 test groups).
- Added `BddTuiMacrosAndProjectWorkspaceScenario()` to `tests/BddTests.cpp` (8 BDD scenarios).
- Added `tui_macros_and_projects_verification_card` (12th SDD card, 4 new empirical metrics) to `tests/sdd/cards/VerificationClass.cpp`.

## 2026-12-08 - Completed TUI Macros & Project Persistence / Annotation (v1.6.0)
- Updated `tests/sdd/facts/quanta_alarma.facts`, `tests/sdd/sorrel_checkins.md`, and `tests/sdd/sorrel_checkouts.md` with 38 verified empirical SDD metrics (`sdd_compliance_percent = 100`).
- Verified all 7 executables compiled with zero warnings, 13/13 unit test groups, 8/8 BDD scenarios, runner/engine tests, 12/12 SDD cards (38/38 metrics), `[7] Workspace` scripted rendering, and `RESTRICTIONS.md` compliance.
- Updated `g_memory.md` and `g_temperament.md`.

## 2026-12-08 - SDD Repository Quality Auditor Implementation
- Created `tests/sdd/cpp/util/repo_quality_auditor.h` to perform deterministic lexical, structural, modularity, documentation hygiene, and test/SDD rigor audits across the entire repository with transparent per-item deductions.
- Updated `g_memory.md`.

## 2026-12-08 - Added Honest Repository Quality Assessment SDD Cards (Cards 13-16)
- Refined lazy-binary SDD detection regex in `tests/sdd/cpp/util/repo_quality_auditor.h`.
- Added `repo_code_quality_audit_card`, `repo_resilience_and_determinism_audit_card`, `repo_docs_and_test_rigor_audit_card`, and `repo_honest_overall_scorecard_card` to `tests/sdd/cards/VerificationClass.cpp`.
- Updated `tests/sdd/run_sdd_suite.sh` to link `ConfigManager.cpp` and `Reporter.cpp`.

## 2026-12-08 - Completed Honest Repository Quality SDD Audit (v1.6.1)
- Added `extractCppComments()` to `tests/sdd/cpp/util/repo_quality_auditor.h` so `TODO`/`FIXME`/`HACK` auditing ignores Mock LLM fixture string literals and produces zero false positives.
- Synchronized `tests/sdd/cards/VerificationClass.cpp`, `tests/sdd/facts/quanta_alarma.facts`, `tests/sdd/sorrel_checkins.md`, and `tests/sdd/sorrel_checkouts.md` with all 50 verified empirical SDD metrics (`sdd_compliance_percent = 100`).
- Empirically verified honest repository quality score: `88 / 100 (Grade: A-)` with 14 real deductions.
- Updated `g_memory.md` and `g_temperament.md`.

## 2026-12-08 - Step 1 Quality Refactoring: ResponseReviser, XmlRuleLoader & TuiWorkspace
- Refactored `src/analysis/ResponseReviser.cpp` into concise helper functions (< 60 lines each).
- Split `src/analysis/XmlRuleLoader.cpp` into `src/analysis/XmlRuleLoader.cpp` (detection/revision/alert) and `src/analysis/XmlRuleBundle.cpp` (scoring/directory/checksum/escape), both < 250 lines.
- Refactored `src/app/TuiWorkspace.cpp` and `include/app/TuiWorkspace.h` into concise section serializers/loaders (< 70 lines per function).

## 2026-12-08 - Step 2 Quality Refactoring: Split ProcessManager
- Split `src/app/ProcessManager.cpp` into `src/app/ProcessManager.cpp` (~275 lines, lifecycle & stepping) and `src/app/ProcessManagerRules.cpp` (~205 lines, rule selection, scoring CRUD, XML reload, and snapshot/restore), with every function under 70 lines.

## 2026-12-08 - Step 3 Quality Refactoring: Split TerminalTui into 4 Focused Units
- Split `src/app/TerminalTui.cpp` (1674 lines) into `TerminalTui.cpp` (~270 lines), `TerminalTuiActions.cpp` (~230 lines), `TerminalTuiCommands.cpp` (~295 lines), and `TerminalTuiRenderer.cpp` (~265 lines), keeping every function under 80 lines and max brace depth well below 7.

## 2026-12-08 - Step 4 Quality Refactoring: README, .gitignore, Ledger & Modular Tests
- Rewrote `README.md` for v1.7.0 removing stale pre-development claims and placeholders.
- Created `.gitignore` for build artifact and executable hygiene.
- Modernized 5 legacy binary `= 1` ledger observations in `tests/sdd/sorrel_checkouts.md` to descriptive numeric measurements.
- Split monolithic `tests/UnitTests.cpp` (867 lines) into `tests/UnitTests.cpp` (~225 lines), `tests/QualityControlTests.cpp` (~180 lines), and `tests/TuiWorkspaceTests.cpp` (~240 lines, directly including `app/TuiWorkspace.h`).

## 2026-12-08 - Completed Full Quality Remediation to 100/100 (v1.7.0)
- Updated `Makefile`, `tests/sdd/run_sdd_suite.sh`, `tests/sdd/cards/VerificationClass.cpp`, `tests/sdd/facts/quanta_alarma.facts`, `tests/sdd/sorrel_checkins.md`, and `tests/sdd/sorrel_checkouts.md`.
- Compiled all 17 source modules and 9 executables with zero warnings and verified `unit_test`, `qc_test`, `tui_test`, `bdd_test`, `runner_test`, `engine_test`, and `sorrel_test` (`50/50` SDD metrics, `repo_overall_quality_score = 100 / 100 (Grade: A+)`, `0` deductions).
- Updated `g_memory.md` and `g_temperament.md`.

## 2026-12-08 — Mock Service Migration & Hardened Hard-Coded Values SDD Analysis (v1.8.0)
- **Created:**
  - `tests/mocks/MockLlmService.h`, `tests/mocks/MockLlmService.cpp`: Migrated `ScenarioMockLlmService`, `MultiProviderMockLlmGateway`, all 14 built-in mock scenarios, and `configureMockProcessManager()` out of production into `tests/mocks/`.
  - `tests/sdd/cpp/util/repo_hardcoded_auditor.h`: Added hardened `RepoHardcodedAuditor` checking production `include/` and `src/` for mock/test leakage (`-15`), hard-coded XML rule IDs (`-8`), hard-coded credentials/absolute paths/endpoints/sentinel dates/scattered version literals (`-5`/`-10`), hard-coded policy profile branches & inline preset tables (`-4`..`-12`), and inline unnamed magic numeric literals (`-1`..`-6`, capped at `-35`).
- **Modified:**
  - `include/app/ConfigManager.h`: Centralized `QUANTA_VERSION = "1.8.0"` and `DEFAULT_FAILURE_THRESHOLD = 80`.
  - `include/app/LlmService.h`, `src/app/LlmService.cpp`: Removed all mock classes and mock scenario strings; introduced clean production `LocalPayloadLlmService` and generic `LlmProviderGateway`.
  - `include/app/ProcessManager.h`, `src/app/ProcessManager.cpp`: Replaced `MultiProviderMockLlmGateway` with `LlmProviderGateway`, added `ProcessSpawnTemplate`, `setGateway`, `registerProvider`, `listProviders`, `clearProcesses`, `clearSpawnTemplates`, `addSpawnTemplate`, and `spawnNextWorker()`.
  - `include/app/TerminalTui.h`, `src/app/TerminalTuiActions.cpp`, `src/app/TerminalTuiCommands.cpp`, `src/app/TerminalTuiRenderer.cpp`: Removed hard-coded mock spawn presets and scoring preset tables; added `:spawn` command; centralized version banner via `QUANTA_VERSION`.
  - `src/app/main.cpp`, `src/app/tui_main.cpp`, `src/app/Reporter.cpp`, `src/app/TuiWorkspace.cpp`: Removed `--mock-llm` from production CLI in favor of `--pipeline <text>`; replaced scattered version literals (`1.2.0`, `1.6.0`) with `QUANTA_VERSION`.
  - `Makefile`, `tests/sdd/run_sdd_suite.sh`: Linked `tests/mocks/MockLlmService.cpp` (`-Itests`) strictly into test/SDD targets (`qc_test`, `tui_test`, `bdd_test`, `sorrel_test`), never into production `quanta_alarma` or `quanta_alarma_tui`.
  - `tests/QualityControlTests.cpp`, `tests/TuiWorkspaceTests.cpp`, `tests/BddTests.cpp`, `tests/sdd/cards/VerificationClass.cpp`, `tests/sdd/cpp/util/repo_quality_auditor.h`: Updated to include `mocks/MockLlmService.h`, call `configureMockProcessManager()`, verify production `local-payload` isolation, and run the new `repo_hardcoded_values_audit` card and 7-dimension honest repository scorecard (`repo_mock_leakage_violations = 0`, `repo_hardcoded_values_score = 35`, `repo_overall_quality_score = 90`, `56/56` verified metrics).
  - `tests/sdd/facts/quanta_alarma.facts`, `tests/sdd/sorrel_checkins.md`, `tests/sdd/sorrel_checkouts.md`, `README.md`: Synchronized SDD ledgers and docs with v1.8.0 empirical baseline.

## 2026-12-08 — Hard-Coded Values Remediation & 100/100 7-Dimension Audit (v1.8.0-r2)
- **Created:**
  - `data/profiles.xml`: Externalized all 6 built-in policy profiles (`default`, `strict`, `safe`, `quiet`, `verbose`, `baseline`), their failure thresholds, category weights, and `R021` severity override into XML.
- **Modified:**
  - `include/analysis/XmlRuleLoader.h`, `src/analysis/XmlRuleBundle.cpp`, `src/analysis/XmlRuleLoader.cpp`: Added `PolicyProfile`, `RuleBundle::profiles`, `XmlRuleLoader::loadProfiles()`, checksum coverage for profiles, unified XML schema version `"1.0"`, and replaced inline validation/hash magic literals with shared named `constexpr` bounds.
  - `include/scoring/RiskScorer.h`, `src/scoring/RiskScorer.cpp`, `include/alerting/AlertingSystem.h`: Centralized scoring/severity/risk bounds constants (`MIN_SEVERITY`, `MAX_SEVERITY`, `MIN_RISK_SCORE`, `MAX_RISK_SCORE`, `MIN_SCORING_WEIGHT`, `MAX_SCORING_WEIGHT`, `MIN_SCORING_BONUS`, `MAX_SCORING_BONUS`, `MAX_CATEGORY_WEIGHT`, `RISK_SCORE_SCALE`, `WEIGHT_PRECISION_SCALE`).
  - `include/app/ConfigManager.h`, `src/app/ConfigManager.cpp`, `src/app/main.cpp`: Replaced hard-coded profile branches and `"R021"` override with XML-driven `ConfigManager::applyTo()` and `ConfigManager::loadAvailableProfiles()`.
  - `src/analysis/AnalysisEngine.cpp`, `src/analysis/XmlParser.cpp`: Replaced `"9999-12-31"` sentinel date with `"unbounded"` and replaced all inline confidence/suppression/parser-offset magic literals with named `constexpr` constants.
  - `include/app/TerminalTui.h`, `src/app/ProcessManager.cpp`, `src/app/ProcessManagerRules.cpp`, `src/app/TerminalTui.cpp`, `src/app/TerminalTuiCommands.cpp`, `src/app/TerminalTuiRenderer.cpp`: Replaced all remaining inline magic literals (thresholds, excerpt lengths, prefix lengths, select timeout, Windows key scancodes, risk bands, and table window/column constants) with named `constexpr` constants.
  - `data/scoring_rules.xml`, `tests/UnitTests.cpp`, `tests/sdd/cards/VerificationClass.cpp`, `tests/sdd/facts/quanta_alarma.facts`, `tests/sdd/sorrel_checkins.md`, `tests/sdd/sorrel_checkouts.md`, `README.md`: Added unit/SDD assertions for XML profiles (`xml_profiles_loaded = 6`), normalized scoring XML schema version, and verified `100/100` across all 7 dimensions (`57/57` verified SDD metrics, `0` deductions).

## 2026-12-08 — Static Artifact Audit & Two-Directory Violation Comparison CLI (v1.9.0)
- **Created:**
  - `include/analysis/ArtifactAuditor.h`: Defined `ArtifactFormat`, `ArtifactAuditOptions`, `ArtifactAuditResult`, `DirectoryAuditReport`, `ViolationRecord`, `FileComparisonDelta`, `DirectoryComparisonReport`, and `ArtifactAuditor`.
  - `src/analysis/ArtifactAuditor.cpp`: Implemented recursive directory scanning, strict RFC 8259 JSON syntax validation (`StrictJsonValidator`), XML parsing checks via `XmlParser`, text NUL-byte integrity checks, XML rule engine scoring, and alert evaluation.
  - `src/analysis/ArtifactAuditorCompare.cpp`: Implemented deterministic two-directory violation comparison (`compareDirectories`) computing introduced, resolved, and persisting violations, per-file statuses (`ADDED`, `REMOVED`, `REGRESSED`, `IMPROVED`, `UNCHANGED`), category/format deltas, and regression detection.
  - `src/analysis/ArtifactAuditorReport.cpp`: Implemented `text`, `json`, `md`, and `csv` formatters for both single-directory audits and two-directory violation comparisons.
  - `src/app/audit_main.cpp`: Added standalone CLI `quanta_alarma_audit` supporting `check <dir>` and `compare <baseline_dir> <candidate_dir>` with `--rules-dir`, `--config`, `--profile`, `--format`, `--filter-format`, `--filter-category`, `--min-severity`, `--threshold`, `--fail-on-regression`, `--redact`, and `--quiet`.
  - `tests/ArtifactAuditTests.cpp`: Added unit/integration suite covering JSON syntax validation, JSON/XML/Text directory scoring, format/category filters, report renderers (including JSON output self-validation), two-directory violation comparison, and strict error propagation.
- **Modified:**
  - `include/app/ConfigManager.h`: Updated `QUANTA_VERSION` to `"1.9.0"`.
  - `Makefile`, `tests/sdd/run_sdd_suite.sh`, `README.md`: Added `quanta_alarma_audit` (`make audit`) and `artifact_test` build/test targets and CLI usage docs.
  - `tests/sdd/cards/VerificationClass.cpp`, `tests/sdd/facts/quanta_alarma.facts`, `tests/sdd/sorrel_checkins.md`, `tests/sdd/sorrel_checkouts.md`: Added Card 18 (`artifact_directory_audit_and_compare_verification`), verified `62/62` empirical metrics across 36 production files (`100/100`, Grade `A+`, `0` deductions).

## 2026-12-08 — TUI Side-by-Side Artifact Directory Comparison (v1.9.1)
- **Created:**
  - `src/app/TerminalTuiCompare.cpp`: Implemented `compareArtifactDirectories`, `refreshArtifactComparison`, `swapArtifactComparisonDirs`, `cycleCompareFormatFilter`, `exportArtifactComparison`, `:compare-dirs` / `:compare-swap` / `:compare-refresh` / `:compare-filter` / `:compare-export` commands, and the aligned two-pane side-by-side renderer (`renderDirCompareView` + `renderCompareInspectorPane`).
- **Modified:**
  - `include/app/ProcessManager.h`: Exposed `mutableEngine()`, `mutableScorer()`, and `mutableAlerter()` so `[8] Compare` runs against the TUI's live XML detection/scoring/alerting state.
  - `include/app/TerminalTui.h`, `src/app/TerminalTui.cpp`, `src/app/TerminalTuiActions.cpp`, `src/app/TerminalTuiCommands.cpp`, `src/app/TerminalTuiRenderer.cpp`: Added `TuiView::DIR_COMPARE` (`[8] Compare`), keys `8`/`D`/`X`/`F`, row selection (`j`/`k`), and `:compare-*` command dispatch.
  - `src/app/tui_main.cpp`, `src/app/main.cpp`: Added `--compare-dirs <baseline_dir> <candidate_dir>` startup flag to open directly in `[8] Compare`.
  - `Makefile`, `tests/sdd/run_sdd_suite.sh`, `README.md`: Added `src/app/TerminalTuiCompare.cpp` and documented `[8] Compare` / `--compare-dirs`.
  - `tests/TuiWorkspaceTests.cpp`, `tests/BddTests.cpp`, `tests/sdd/cards/VerificationClass.cpp`, `tests/sdd/facts/quanta_alarma.facts`, `tests/sdd/sorrel_checkins.md`, `tests/sdd/sorrel_checkouts.md`: Added unit, BDD, and SDD Card 19 (`tui_side_by_side_compare_verification`) tests; verified `66/66` SDD metrics and `100/100 (Grade: A+)` across 37 production files (`0` deductions).

## 2026-12-08 — TUI Compare Line-by-Line & Unified Diff Capabilities (v1.9.2)
- **Created:**
  - `include/analysis/ArtifactDiff.h`, `src/analysis/ArtifactDiff.cpp`: Added pure C++17 LCS line-diff engine (`ArtifactDiff::diffTexts`, `diffFiles`, `filterChangedRows`, `toUnifiedDiff`) supporting aligned `CONTEXT`, `REMOVED`, `ADDED`, and paired `MODIFIED` rows plus standard unified `.diff` output.
  - `src/app/TerminalTuiDiff.cpp`: Implemented TUI diff state transitions, scrolling, changes-only hunk filtering, unified `.diff` export (`:compare-diff-export`), and aligned side-by-side + unified diff pane renderers (`renderCompareDiffPane`).
- **Modified:**
  - `include/app/TerminalTui.h`, `src/app/TerminalTui.cpp`, `src/app/TerminalTuiActions.cpp`, `src/app/TerminalTuiCompare.cpp`, `src/app/tui_main.cpp`: Added `CompareDetailMode` (`VIOLATIONS`, `SIDE_BY_SIDE_DIFF`, `UNIFIED_DIFF`), keys `d`/`C`/`{`/`}`, `:compare-diff`, `:compare-diff-scroll`, `:compare-diff-export`, and live diff updates when navigating artifacts in `[8] Compare`.
  - `Makefile`, `tests/sdd/run_sdd_suite.sh`, `README.md`: Added `src/analysis/ArtifactDiff.cpp` and `src/app/TerminalTuiDiff.cpp` and documented TUI diff capabilities.
  - `tests/ArtifactAuditTests.cpp`, `tests/TuiWorkspaceTests.cpp`, `tests/BddTests.cpp`, `tests/sdd/cards/VerificationClass.cpp`, `tests/sdd/facts/quanta_alarma.facts`, `tests/sdd/sorrel_checkins.md`, `tests/sdd/sorrel_checkouts.md`: Added unit, BDD, and SDD diff verification (`tui_diff_lines_classified = 2`, `tui_diff_modes_verified = 3`, `tui_diff_export_and_scroll_coverage_percent = 100`, `69/69` verified metrics across 40 production files, `100/100` Grade `A+`, `0` deductions).

## 2026-12-08 - Hardened Hard-Coded Values SDD Audit & v2.0.0 Documentation Sync
- **SDD Auditor & Cards Hardened:**
  - `tests/sdd/cpp/util/repo_hardcoded_auditor.h`: Added `#define` numeric macro detection (`define_macro_violations`), disguised `constexpr` confidence/multiplier heuristic detection (`hardcoded_heuristic_violations`), cross-file duplicated constant detection (`duplicated_constant_violations` for `"data"`, ANSI escape palettes, `PERCENT_MAX`/`PERCENT_SCALE`, and duplicate `constexpr` names), and a 10-probe adversarial self-test (`repo_hardcoded_auditor_self_test_percent == 100`).
  - `tests/sdd/cpp/util/repo_quality_auditor.h`: Added stale-documentation gate flagging removed CLI flags and obsolete future-enhancement claims in `docs/*.md`.
  - `tests/sdd/cards/VerificationClass.cpp`: Centralized SDD constants (`SDD_RULES_DIR`, `SDD_FACTS_PATH`, `SDD_SCAN_LATENCY_BUDGET_MS`, weighted scorecard constants) and wired all 4 new hard-coded values metrics (`73` total verified metrics).
- **Root-Cause Code Remediations (v2.0.0):**
  - `data/detection_rules.xml`, `include/analysis/AnalysisEngine.h`, `include/analysis/XmlRuleLoader.h`, `src/analysis/XmlRuleLoader.cpp`, `src/analysis/XmlRuleBundle.cpp`, `src/analysis/AnalysisEngine.cpp`: Externalized confidence calibration into XML `<calibration>` with pure statistical match-length density fallback; centralized `DEFAULT_RULES_DIR`, `PERCENT_MAX`, and `PERCENT_SCALE` in `AnalysisEngine.h`.
  - `include/analysis/ResponseReviser.h`, `include/alerting/AlertingSystem.h`, `include/scoring/RiskScorer.h`, `include/app/ConfigManager.h`, `include/app/ProcessManager.h`, `include/app/TuiWorkspace.h`, `src/app/LlmService.cpp`, `src/app/ConfigManager.cpp`, `src/app/ProcessManager.cpp`, `src/app/ProcessManagerRules.cpp`: Removed all duplicated `"data"`, `PERCENT_MAX`, and `PERCENT_SCALE` definitions; bumped `QUANTA_VERSION` to `"2.0.0"`.
  - `include/app/TerminalTui.h`, `src/app/TerminalTuiRenderer.cpp`, `src/app/TerminalTuiCompare.cpp`, `src/app/TerminalTuiDiff.cpp`: Centralized ANSI color constants once in `quanta::ansi` inside `TerminalTui.h`.
  - `tests/UnitTests.cpp`: Added assertions verifying XML `<calibration>` loading and statistical fallback.
- **Documentation, Plans, Enhancements & SDD Ledgers Updated (`v2.0.0`):**
  - Updated `README.md`, `docs/architecture.md`, `docs/architecture_overview.md`, `docs/plan.md`, `docs/phase_i_plan.md`, `docs/phase_ii_plan.md`, `docs/phase_iii_plan.md`, `docs/enhancements.md`, `docs/RESTRICTIONS_ENHANCEMENTS.md`, `docs/rule_authoring_guide.md`, `docs/troubleshooting.md`, `docs/FAQ.md`, `docs/glossary.md`, and `docs/quanta_spectrum_contributions.md`.
  - Updated `tests/sdd/facts/quanta_alarma.facts`, `tests/sdd/sorrel_checkins.md`, and `tests/sdd/sorrel_checkouts.md`.
- **Verification:**
  - All 11 binaries built cleanly (`g++ -Wall -std=c++17`, `0` warnings); all 7/7 test suites passed; 19-card SDD suite passed (`73/73` verified metrics, `sdd_compliance_percent = 100`, `repo_hardcoded_auditor_self_test_percent = 100`, `100/100` Grade `A+`, `0` deductions, `0` workspace binaries).

## 2026-12-08 - Modular Per-Card C++ SDD Suite & `.fact` Data Files
- **Refactored SDD Facts & Utilities:**
  - Upgraded `tests/sdd/cpp/util/fact_utils.h` (`FactFile`, `FactReader::loadCardFacts`, `requireData*`, `collectIndexedData`, strict `.fact` extension resolution, safe `trim`).
  - Added `tests/sdd/cpp/util/sdd_card.h` (`CardValidator` automatically loading `tests/sdd/facts/<card_name>.fact`, checking declared `Results`, and verifying all declared results are exercised).
  - Added `tests/sdd/cpp/sdd_runner.cpp` supporting full-suite, group, and single-card execution.
  - Replaced legacy monolithic `tests/sdd/facts/quanta_alarma.facts` with 19 individual `.fact` text files under `tests/sdd/facts/<card_name>.fact` storing each card's `Data` inputs and `Results` expectations.
  - Replaced legacy monolithic `tests/sdd/cards/VerificationClass.cpp` with 19 individual C++ card files under `tests/sdd/cards/<card_name>.cpp`, each loading its corresponding `.fact` file via `CardValidator`.
- **Governance & Scripts Updated:**
  - Updated `tests/sdd/cpp/util/repo_quality_auditor.h` (`auditTestRigor`) to scan all `tests/sdd/cards/*.cpp` and enforce 1:1 `.cpp` card <-> `.fact` file correspondence plus zero non-`.fact` files in `tests/sdd/facts/`.
  - Updated `tests/sdd/run_sdd_suite.sh`, `README.md`, `docs/RESTRICTIONS_ENHANCEMENTS.md`, `tests/sdd/sorrel_checkins.md`, and `tests/sdd/sorrel_checkouts.md`.
- **Verification:**
  - Compiled all 19 C++ card files + `sdd_runner.cpp` with `g++ -Wall -std=c++17` (`0` warnings).
  - Verified both single-card execution (`sorrel_test.exe analysis_engine_verification`) and full 19-card suite (`sdd_cards_executed = 19`, `sdd_verified_metrics_count = 73`, `sdd_compliance_percent = 100`, `100/100` Grade `A+`, `0` deductions).

## 2026-12-08 - Upgraded Process-Isolated SDD Harness, Zero-Expectation Cards & 25-Check Self-Test
- **Strict Specification-by-Data Harness (`tests/sdd/cpp/`):**
  - `tests/sdd/cpp/util/fact_utils.h` & `fact_utils.cpp`: Strict `Scenario:` / `Spec:` / `Card:` / `Timeout:` / `Is` / `Expect` parser rejecting typos, unknown directives, duplicate keys, missing `Spec:`/`Card:`/`Expect`, and empty/missing `.fact` files.
  - `tests/sdd/cpp/util/sdd_card.h`: Self-registering `SDD_CARD(name)` macro + `Context` (`given*`, `actual` overloads for strings/booleans/integers, `newOutput()`, `repoRoot()`, `repoPath()`, `finish()` failing on unused `Is` facts, unevaluated `Expect` keys, duplicate reports, or unexpected reports).
  - `tests/sdd/cpp/sdd_runner.cpp`: Cross-platform subprocess + temporary working directory isolation (POSIX `fork`/`pipe`/`alarm`/`waitpid` and Windows `CreateProcessA` + `WaitForSingleObject` timeout/crash detection), stdout/stderr capture, arbitrary `.fact` CLI arguments, and 3-state exit codes (`0` pass, `1` test failure, `2` untrustworthy run).
  - `tests/sdd/cpp/util/repo_quality_auditor.h` & `repo_resilience_helper.h`: Added RAII `ScopedRepoCwd` repo-root support for isolated child processes and shared resilience/determinism evaluation.
- **Zero-Expectation Cards & Multi-Scenario `.fact` Files:**
  - Upgraded all 19 `tests/sdd/cards/*.cpp` to `SDD_CARD(...)` zero-expectation style and all 19 `tests/sdd/facts/*.fact` to 22 multi-scenario specs with `Spec:` citations and 121 raw expectations.
- **Adversarial Harness Self-Test & Scripts/Docs:**
  - Added `tests/sdd/selftest/SelftestCards.cpp` (11 selftest cards), `tests/sdd/selftest/run_selftest.sh`, and `tests/sdd/selftest/run_selftest.ps1` (25 checks).
  - Updated `tests/sdd/run_sdd_suite.sh`, `README.md`, `docs/RESTRICTIONS_ENHANCEMENTS.md`, `docs/troubleshooting.md`, `docs/enhancements.md`, `tests/sdd/sorrel_checkins.md`, and `tests/sdd/sorrel_checkouts.md`.
- **Verification:**
  - 0 compiler warnings; 25/25 SDD harness self-test checks PASSED; 22/22 isolated SDD scenarios PASSED (121 expectations verified, 100/100 Grade A+, 0 deductions); 7/7 C++ test suites PASSED; 0 stray workspace binaries.

## 2026-12-08 - End-to-End Tests (CLI Arguments, Cross-Process Macros & Mock CI Integration)
- **Added End-to-End Test Infrastructure (`tests/e2e/`):**
  - `tests/e2e/E2eProcessRunner.h`: Cross-platform subprocess runner (Windows `CreateProcessA` + POSIX `fork`/`execv`, deadlock-free file-backed stdin/stdout/stderr capture, custom env overrides, timeout enforcement) and `MockCiPipeline` multi-stage CI orchestrator with JSON summary generation.
  - `tests/e2e/E2eTests.cpp`: 4 E2E suites spawning real compiled `quanta_alarma`, `quanta_alarma_audit`, and `quanta_alarma_tui` binaries covering all CLI arguments, two-pass `--config`/`--profile`/`--threshold` precedence, `--stdin`, output formats, exit codes (`0`/`1`/`2`), cross-process TUI macro recording/saving/loading/replaying (`--script`, `--macros`, `--play-macro`, `--project`), side-by-side diff export (`--compare-dirs`), and full failing-PR + clean-PR Mock CI pipelines.
  - `tests/e2e/mock_ci_pipeline.sh`: Portable Bash Mock CI wrapper script.
- **Production Bug Fixed (caught by E2E):**
  - `src/app/ConfigManager.cpp`: Fixed `applyTo()` so explicit `failure_threshold` loaded from `--config` is no longer overwritten by the `"default"` XML profile while preserving CLI `--profile` and `--threshold` precedence.
- **Build & Docs Updated:**
  - `Makefile` (`e2e_test`, `make e2e`, included in `make all`), `.gitignore`, `README.md`, `tests/sdd/sorrel_checkins.md`, `tests/sdd/sorrel_checkouts.md`.
- **Verification:**
  - 0 compiler warnings; 4/4 E2E suites PASSED; 25/25 SDD harness self-test checks PASSED; 22/22 isolated SDD scenarios PASSED (121 expectations verified, 100/100 Grade A+, 0 deductions); 7/7 C++ test suites PASSED; 0 stray workspace binaries.

## 2026-12-08 - Targeted Coverage Hardening (84.27% -> 92.41% Line Coverage)
- **Files Modified:**
  - `tests/TuiWorkspaceTests.cpp`: Added `testTuiKeybindingsHotkeysAndCompareGuards()` covering `mapCharToKey`/`mapKeyToChar` round-trips, single-key rule/scoring/workspace hotkeys across all 4 rule groups, ANSI color rendering across all 8 views, and pre-load compare/diff guard exceptions + `csv`/`text`/invalid export paths.
  - `tests/AnalysisEngineTests.cpp`: Added comprehensive programmatic API and negative-validation coverage tests for `AnalysisEngine`, `ResponseReviser`, `AlertingSystem`, `RiskScorer`, `XmlParser`, `XmlRuleLoader`, `ConfigManager`, and `Reporter`.
  - `tests/sdd/sorrel_checkouts.md`: Recorded verified `gcov` coverage measurements.
- **Verification (`g++ -Wall -std=c++17 --coverage` + `gcov`):**
  - 0 compiler warnings; all 7 unit/QC/TUI/artifact/BDD suites + E2E + 22-scenario isolated SDD suite PASSED (100/100 Grade A+, 0 deductions).
  - Overall production line coverage rose from **84.27%** (`4,163/4,940`) to **92.41%** (`4,565/4,940`, `+8.14%` / `+402` lines); branch coverage rose from **45.22%** to **49.69%**.
