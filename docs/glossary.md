# QuantaAlarma Glossary (`v2.0.0`)

- **Alert Rule**: A declarative rule in `data/alert_rules.xml` mapping a risk score band and trigger category to an escalation level (`LOW`, `MEDIUM`, `HIGH`, `CRITICAL`), channel, and interpolated message template.
- **Confidence Calibration (`<calibration>`)**: Optional XML parameters in `data/detection_rules.xml` (`max_length_boost`, `length_divisor`, `early_window_chars`, `early_position_boost`) governing finding confidence scaling; when omitted, `AnalysisEngine` uses pure statistical match-length density.
- **Directory Violation Diff**: A structured comparison produced by `ArtifactAuditor::compareDirectories` (`quanta_alarma_audit compare` or TUI `[8] Compare`) classifying violations between a baseline and candidate directory as `NEW`, `RESOLVED`, or `UNCHANGED`.
- **Finding**: A specific rule match or JSON/XML/text syntax defect recorded with rule ID, human-readable name, severity, confidence, line/column offset, snippet, rationale, and remediation.
- **Fingerprint**: A deterministic FNV-1a identifier for a finding or configuration state used for stable tracking, baseline comparison, and audit trails.
- **LCS Diff (`ArtifactDiff`)**: Pure C++17 Longest-Common-Subsequence line alignment used to render side-by-side and unified `.diff` hunks inside TUI `[8] Compare`.
- **Policy Profile**: A named preset in `data/profiles.xml` (`default`, `strict`, `safe`, `quiet`, `verbose`, `baseline`) defining failure thresholds, verbosity flags, category weights, and rule severity overrides.
- **Revision Rule**: A priority-ordered transformation in `data/revision_rules.xml` (`block`, `redact`, `replace`, or `annotate`) applied by `ResponseReviser` to sanitize risky LLM outputs.
- **Risk Score**: A normalized `0`-`100` metric computed by `RiskScorer` from finding severities, confidence scores, category weights, and XML scoring rules.
- **Rule**: A declarative regex pattern and metadata record in `data/detection_rules.xml` used to detect governance, safety, security, privacy, reliability, code review, writing, decision, honesty, or ethics violations.
- **Scoring Rule**: A configurable weight multiplier and severity bonus in `data/scoring_rules.xml` applied by `RiskScorer` and editable live in the TUI `[4] Scoring` tab.
- **SDD Quality Scorecard**: The 19-card, 7-dimension empirical audit executed by `tests/sdd/run_sdd_suite.sh` scoring structural safety, hardened hard-coded values hygiene, maintainability, error resilience, test & SDD rigor, documentation hygiene, and determinism/performance.
- **Static Artifact Audit**: Recursive offline inspection of `.json`, `.xml`, and text artifacts via `quanta_alarma_audit`, combining strict syntax/format checks with XML governance rules.
- **Suppression**: An inline `quanta-suppress` annotation marking a known finding as accepted so it is excluded from active risk scoring while remaining auditable.
