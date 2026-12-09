# QuantaAlarma v2.0.0: Enhancement Implementation & SDD Quality Restrictions

## Engineering Rigor
- FORBID "chatbot-style" generation; all implementations must be valid, deterministic C++17 engineering systems, not plausible placeholder language.
- FORBID "minimal" or "demo" implementations for any enhancement item. Checksums must be deterministic and exhaustive (FNV-1a); metrics and diffs must be dynamically calculated.
- FORBID unused data members in any struct. If a field exists, it must be integrated into the logic and reporting pipelines.
- FORBID raw `new`/`delete`, empty `catch` blocks, unsafe C string APIs (`strcpy`, `sprintf`, `gets`, `system`, `popen`), and `using namespace` directives in headers.
- REQUIRE modular file and function boundaries: production files `<= 400` lines, functions `<= 100` lines, and maximum brace nesting depth `<= 7`.
- REQUIRE all rules to have a descriptive, human-readable `<name>`; cryptic IDs must not be the primary user-facing identifier.

## Hardened Hard-Coded Values Hygiene
- FORBID mock services, mock scenario catalogs, or test fixture builders inside production `include/` or `src/` files; all mocks MUST reside strictly under `tests/mocks/` and link only into test and SDD targets.
- FORBID `#define` numeric macros in production code; use typed `constexpr` constants or XML-backed configuration instead.
- FORBID disguised `constexpr` confidence boosts, multipliers, window thresholds, or calibration heuristics in production logic; confidence calibration MUST be loaded from `<calibration>` in `data/detection_rules.xml` or derived from pure statistical match density.
- FORBID hard-coded policy profiles, rule-ID branches (`"R021"`, etc.), sentinel calendar dates (`"9999-12-31"`), hardcoded paths/secrets, and inline magic numeric literals in production code; policy profiles MUST live in `data/profiles.xml`.
- FORBID cross-file duplication of canonical constants (default rules directory `"data"`, `PERCENT_MAX`, `PERCENT_SCALE`, ANSI color escape palettes, and duplicate `constexpr` identifiers); define each canonical constant once in its owning header (`DEFAULT_RULES_DIR`, `PERCENT_MAX`, `PERCENT_SCALE` in `include/analysis/AnalysisEngine.h`; `quanta::ansi::*` in `include/app/TerminalTui.h`).
- REQUIRE the SDD `RepoHardcodedAuditor` to verify itself on every run via a 10-probe adversarial self-test (`repo_hardcoded_auditor_self_test_percent == 100`).

## Operational Integrity
- REQUIRE robust data escaping (JSON/CSV/XML) for all matched text, diff lines, and metadata to ensure report parseability.
- REQUIRE strict two-pass CLI flag precedence: explicit overrides (e.g., `--threshold`, `--rules-dir`) MUST take precedence over profile and `.conf` defaults.
- FORBID binary artifacts, build outputs, or empty executable stubs in the repository index.

## SDD Verification
- REQUIRE SDD specifications (`Scenario:`, `Spec:`, `Card:`, `Is`, `Expect`, optional `Timeout:`) to be stored in per-card `.fact` text files under `tests/sdd/facts/<card_name>.fact`.
- REQUIRE every SDD card to be a self-registering zero-expectation `SDD_CARD` in `tests/sdd/cards/<card_name>.cpp` that reads all inputs via `ctx.given(...)` and reports raw observations via `ctx.actual(...)`, with every scenario executed in an isolated subprocess and temporary directory.
- REQUIRE strict `.fact` validation (unrecognized lines, duplicate keys, unused `Is` facts, unevaluated/duplicate/unexpected `Expect` keys, missing `Spec:`/`Card:`/`Expect`, and untrustworthy runs exiting `2`) proven by the 25-check adversarial harness self-test (`tests/sdd/selftest/run_selftest.sh` / `run_selftest.ps1`).
- REQUIRE all numeric evidence in `tests/sdd/facts/*.fact` and `tests/sdd/sorrel_checkouts.md` to be derived from real compiled execution results.
- REQUIRE all filtering, auditing, directory comparison, diffing, and TUI workflows to be exercisable via CLI/scripted runs and validated via SDD cards.
- REQUIRE every production header under `include/` to be directly included and exercised by automated tests (`repo_header_test_coverage_percent = 100`).

## Documentation
- FORBID placeholder text, removed CLI flags, obsolete future-enhancement claims, or unfinished markers in documentation.
- REQUIRE `README.md`, `docs/*.md`, development plans, and enhancement trackers to reflect the verified technical state and provide concrete, runnable examples.
