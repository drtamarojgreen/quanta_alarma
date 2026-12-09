# QuantaAlarma FAQ (`v2.0.0`)

## Q: How do I add or edit a rule without recompiling?
A: Edit the declarative XML files under `data/` (`detection_rules.xml`, `revision_rules.xml`, `alert_rules.xml`, `scoring_rules.xml`, or `profiles.xml`), or point to a custom directory with `--rules-dir <dir>`. Scoring rules can also be added, edited, and saved live inside the TUI (`[4] Scoring` tab). See [docs/rule_authoring_guide.md](rule_authoring_guide.md).

## Q: How do I suppress a finding?
A: Add an inline suppression comment such as `quanta-suppress R021 reason="Safe usage"` (with an optional `expires="YYYY-MM-DD"` date).

## Q: What does the risk score mean and how is confidence calculated?
A: The risk score is a normalized `0`-`100` score computed by `RiskScorer` from matched rule severities, confidence scores, category weights, and XML scoring rules. Finding confidence combines each rule's `base_confidence` with XML `<calibration>` parameters in `data/detection_rules.xml` (or pure statistical match-length density if `<calibration>` is omitted).

## Q: How can I use QuantaAlarma in CI/CD pipelines?
A: For single payloads, run `./quanta_alarma --pipeline "<text>" --format json` (exit code `1` when risk meets or exceeds threshold). For directories of JSON, XML, and text artifacts, run `./quanta_alarma_audit check ./artifacts --format md` or `./quanta_alarma_audit compare ./baseline ./candidate --format json --fail-on-regression`.

## Q: How do I compare two artifact directories and view line-by-line diffs in the TUI?
A: Launch `./quanta_alarma_tui --compare-dirs ./baseline ./candidate` (or press `8` inside the TUI and run `:compare-dirs <base> <cand>`). Press `d` to cycle `VIOLATIONS` / `SIDE_BY_SIDE_DIFF` / `UNIFIED_DIFF`, `C` to toggle changes-only hunks, `{`/`}` to scroll diffs, `F` to filter by format, `X` to swap directories, and `:compare-diff-export <path.diff>` to save a unified patch.

## Q: How do I list all loaded rules and profiles?
A: Run `./quanta_alarma --list-rules`, `--list-revision-rules`, `--list-alert-rules`, `--list-scoring-rules`, or `--list-profiles`.

## Q: Where do the mock LLM services live?
A: All mock services (`ScenarioMockLlmService`, `MultiProviderMockLlmGateway`) and mock process fixtures live strictly under `tests/mocks/` and are excluded from production binaries (`quanta_alarma`, `quanta_alarma_tui`, `quanta_alarma_audit`).

## Q: How do I load a custom policy?
A: Use `--profile <name>` (defined in `data/profiles.xml`) or `--config <path>` (see `docs/example_strict_policy.conf`). Explicit CLI flags always override profile and `.conf` defaults.
