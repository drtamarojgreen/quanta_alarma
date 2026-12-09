# Troubleshooting Guide (`v2.0.0`)

## Common Issues & Fixes (Item 169)

### 1. Regex Syntax Errors
- **Symptom:** `XmlRuleLoader` or `AnalysisEngine` reports an invalid regex during startup or `--validate-system`.
- **Cause:** C++17 `std::regex` uses ECMAScript syntax and does not support PCRE lookbehinds (`(?<=...)` / `(?<!...)`) or possessive quantifiers.
- **Fix:** Rewrite patterns using standard ECMAScript groups and run `./quanta_alarma --validate-system` to confirm every rule compiles cleanly.

### 2. XML Schema or `<calibration>` Validation Failures
- **Symptom:** Exit code `2` with an XML loader error when using `--rules-dir <dir>`.
- **Cause:** Missing required attributes (`id`, `category`, `severity`), unescaped XML entities (`&`, `<`, `>`), or out-of-range `<calibration>` values (`max_length_boost` / `early_position_boost` outside `0.0`-`1.0`, or `length_divisor <= 0.0`).
- **Fix:** Wrap complex regexes in `<![CDATA[...]]>`, verify attribute bounds against [docs/rule_authoring_guide.md](rule_authoring_guide.md), and validate with `./quanta_alarma --dry-run "test" --rules-dir <dir>`.

### 3. Configuration or Profile Not Loading
- **Symptom:** Policy `.conf` values or `--profile <name>` settings do not take effect.
- **Cause:** Missing `=` separator in `.conf` lines, profile name missing from `data/profiles.xml`, or an explicit CLI flag overriding the profile default (two-pass precedence).
- **Fix:** Run `./quanta_alarma --list-profiles` to inspect available XML profiles and `./quanta_alarma --dry-run "test" --config <path>` to print effective settings and the FNV-1a configuration checksum.

### 4. `quanta_alarma_audit` Exit Codes in CI
- **Exit `0`:** Audit or comparison succeeded within configured thresholds (no regression under `--fail-on-regression`).
- **Exit `1`:** One or more artifacts exceeded the risk threshold (or new violations / score regressions were detected under `compare --fail-on-regression`).
- **Exit `2`:** Invalid CLI arguments, unreadable directory, or malformed XML rule store.

### 5. Linux Terminal TUI Display or Automation Issues
- **Symptom:** Raw ANSI escape codes appear in logs or non-interactive terminals.
- **Fix:** Pass `--no-color` for plain ASCII output, or drive deterministic headless workflows with `--script <commands>` (e.g., `./quanta_alarma_tui --no-color --compare-dirs ./base ./cand --script "d,C,q"`).

### 6. SDD Hard-Coded Values Quality Deductions
- **Symptom:** `./build/sorrel_test tests/sdd/facts/repo_*.fact` reports deductions under `hardcoded_values` or `doc_hygiene`.
- **Fix:** Move policy profiles to `data/profiles.xml`, confidence tuning to `<calibration>` in `data/detection_rules.xml`, test mocks to `tests/mocks/`, shared constants (`DEFAULT_RULES_DIR`, `PERCENT_MAX`, `PERCENT_SCALE`, `quanta::ansi::*`) to their canonical headers, and keep `docs/*.md` synchronized with the current release.
