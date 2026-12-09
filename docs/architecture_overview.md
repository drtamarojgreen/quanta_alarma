# QuantaAlarma Architecture Overview (Concise Module Map)

## Module Responsibilities (Item 162)
- **XmlParser & XmlRuleLoader**: Dependency-free XML parsing, schema validation, FNV-1a rule bundle checksumming, and dynamic loading of `detection_rules.xml` (including `<calibration>`), `revision_rules.xml`, `alert_rules.xml`, `scoring_rules.xml`, and `profiles.xml`.
- **AnalysisEngine**: Regex pattern matching, XML-calibrated / statistical confidence calculation, inline suppression handling, and finding generation.
- **ResponseReviser**: Priority-ordered `block`, `redact`, `replace`, and `annotate` payload sanitization.
- **RiskScorer**: Normalized `0`-`100` risk scoring combining severity, confidence, category weights, and XML scoring rules.
- **AlertingSystem**: Tiered governance alert evaluation (`LOW` to `CRITICAL`) and template interpolation.
- **ArtifactAuditor & ArtifactDiff**: Recursive static scoring of JSON, XML, and text files, two-directory violation delta comparison, and pure C++17 LCS line/unified diffing.
- **LlmService (`LocalPayloadLlmService`, `LlmProviderGateway`, `QuantaGuardPipeline`)**: Production LLM provider interface and pre/post-revision guardrail pipeline (all mocks isolated in `tests/mocks/`).
- **AutonomousProcessManager, TerminalTui & TuiWorkspaceStore**: 8-tab POSIX `termios`/ANSI Linux terminal UI covering process control, alerts, rule selection, live scoring workbench, score review, audit events, macro/XML project workspace, and side-by-side directory compare + diff.
- **ConfigManager**: Two-pass CLI precedence, `.conf` and XML profile resolution, FNV-1a config checksums, and `--validate-system`.
- **Reporter**: Escaped plain-text, JSON, CSV, and Markdown report generation.

## Data Flow (Item 163)
1. **Input**: Payload via CLI / `--stdin` / `--pipeline`, artifact directories via `quanta_alarma_audit` or `--compare-dirs`, or live events in `quanta_alarma_tui`.
2. **Configuration & XML Loading**: `ConfigManager` and `XmlRuleLoader` load and validate all 5 XML stores from `data/` (or `--rules-dir`).
3. **Analysis & Validation**: `AnalysisEngine` (plus JSON/XML syntax checks in `ArtifactAuditor`) generates deterministic `Finding` records.
4. **Scoring & Revision**: `RiskScorer` computes normalized `0`-`100` scores; `ResponseReviser` sanitizes risky payloads and re-scores to measure risk reduction.
5. **Alerting, Diffing & Reporting**: `AlertingSystem` triggers tiered governance alerts, `ArtifactDiff` renders LCS/unified diffs when comparing directories, and `Reporter` emits escaped text, JSON, CSV, or Markdown output.
