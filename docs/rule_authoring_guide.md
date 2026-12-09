# Rule Authoring Guide (`v2.0.0`)

QuantaAlarma loads all detection rules, confidence calibration parameters, response revision rules, alerting rules, scoring rules, and policy profiles dynamically from five XML files stored in `data/` (or any custom directory specified via `--rules-dir <dir>` or `rules_dir=<dir>` in a `.conf` file). No recompilation is required to add, tune, or disable rules.

## 1. Authoring Detection Rules & Confidence Calibration (`data/detection_rules.xml`)

Add `<rule>` elements and an optional `<calibration>` element inside `<quanta_rules type="detection" version="1.0">`:

```xml
<quanta_rules type="detection" version="1.0">
  <calibration max_length_boost="0.15" length_divisor="200.0" early_window_chars="100" early_position_boost="0.05"/>

  <rule id="R041" category="security" severity="9" base_confidence="0.92" deprecated="false">
    <name>Descriptive Human-Readable Rule Name</name>
    <pattern>case_insensitive_regex_pattern</pattern>
    <rationale>Why this rule exists.</rationale>
    <remediation>Actionable remediation guidance.</remediation>
    <owner>security-team</owner>
    <false_positives>Known false-positive contexts</false_positives>
    <false_negatives>Known detection gaps</false_negatives>
    <changelog>
      <entry>v1.0: Initial XML rule definition</entry>
    </changelog>
  </rule>
</quanta_rules>
```

### Confidence Calibration (`<calibration>`)
- `max_length_boost` (`0.0`-`1.0`): Maximum confidence boost awarded for longer regex matches.
- `length_divisor` (`> 0.0`): Character length at which `max_length_boost` saturates.
- `early_window_chars` (`>= 0`): Leading character offset window that receives an early-position boost.
- `early_position_boost` (`0.0`-`1.0`): Confidence bonus when a finding occurs within `early_window_chars`.
- If `<calibration>` is omitted, `AnalysisEngine` falls back cleanly to pure statistical match-length density (`match_length / input_length`) without any hard-coded heuristic boosts.

## 2. Authoring Response Revision Rules (`data/revision_rules.xml`)

Add a `<revision_rule>` element inside `<quanta_rules type="revision" version="1.0">`. Supported `action` values are `block`, `redact`, `replace`, and `annotate`. Rules execute in descending `priority` order:

```xml
<revision_rule id="REV022" target_rule_id="R041" target_category="security" action="redact" priority="95" min_severity="7" enabled="true">
  <name>Descriptive Revision Rule Name</name>
  <match_pattern>regex_to_sanitize</match_pattern>
  <replacement>[REDACTED:CUSTOM_TOKEN]</replacement>
  <advisory_note>Human-readable audit note explaining the revision.</advisory_note>
  <owner>security-team</owner>
  <rationale>Why this response transformation is enforced.</rationale>
</revision_rule>
```

## 3. Authoring Alert Rules (`data/alert_rules.xml`)

Add an `<alert_rule>` element inside `<quanta_rules type="alert" version="1.0">`. Supported `level` values are `LOW`, `MEDIUM`, `HIGH`, and `CRITICAL`. Template placeholders `{score}`, `{findings_count}`, `{categories}`, and `{top_rule}` are interpolated dynamically:

```xml
<alert_rule id="ALT012" level="HIGH" min_risk_score="60" max_risk_score="100" trigger_category="security" channel="security_ops" escalation_priority="92" enabled="true">
  <name>Custom Security Alert</name>
  <message_template>ALERT! [SECURITY] Score {score}/100 ({findings_count} findings, top rule: {top_rule}).</message_template>
  <action>escalate_security</action>
  <owner>security-team</owner>
  <rationale>Escalate high-severity security detections immediately.</rationale>
</alert_rule>
```

## 4. Authoring Scoring Rules (`data/scoring_rules.xml`)

Add a `<scoring_rule>` element inside `<quanta_rules type="scoring" version="1.0">` (or create, edit, toggle, and save rules interactively in the TUI Scoring Rules Workbench via `[4]` and `:add-score` / `:edit-score` / `w`):

```xml
<scoring_rule id="SCR011" target_category="ethics" target_rule_id="any" weight="1.50" bonus_points="10" min_severity="7" enabled="true">
  <name>Ethics Critical Amplifier</name>
  <owner>ethics-board</owner>
  <rationale>Increases risk weight and adds a fixed bonus for high-severity ethical findings.</rationale>
</scoring_rule>
```

## 5. Authoring Policy Profiles (`data/profiles.xml`)

Add a `<profile>` element inside `<quanta_rules type="profile" version="1.0">` to define reusable threshold, verbosity, category weight, and rule severity override presets selectable via `--profile <name>`:

```xml
<profile name="audit_strict" failure_threshold="35" quiet_mode="false" verbose_mode="true">
  <description>High-assurance CI gate with amplified security and ethics weights</description>
  <category_weight category="security" weight="2.0"/>
  <category_weight category="ethics" weight="1.8"/>
  <rule_override rule_id="R021" severity="10"/>
</profile>
```

## Validation & Best Practices

- Run `./quanta_alarma --validate-system` or `./quanta_alarma --dry-run "test"` to validate all 5 XML stores, regex syntax, calibration bounds, and metadata completeness.
- Run `./quanta_alarma_audit check <dir> --rules-dir <dir>` to test custom rules against a directory of JSON, XML, and text artifacts.
- Escape XML special characters (`&amp;`, `&lt;`, `&gt;`, `&quot;`, `&apos;`) or wrap complex regexes in `<![CDATA[...]]>`.
- Always provide descriptive human-readable `<name>` elements and actionable `<remediation>` / `<advisory_note>` guidance.
