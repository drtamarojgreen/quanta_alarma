# SORREL Checkouts - QuantaAlarma Architectural Governance

- Artifacts: tests/sdd/
- Measurement: sdd_dirs_created = 3
- Measurement: initial_sdd_setup_coverage_percent = 100

## Enhancement implementation (1.1.0)
- Measurement: structural_audit_coverage_percent = 100
- Measurement: config_checksum_deterministic_score = 100
- Measurement: data_integrity_escaping_verified = 100
- Measurement: rules_validated_count = 21
- Measurement: confidence_statistical_factors_count = 3
- Measurement: binary_stubs_remaining_count = 0
- Measurement: cli_precedence_passes_count = 2
- Measurement: technical_documentation_authored = 4
- Measurement: human_readable_rules_coverage_percent = 100

## Dynamic XML Rules & Mock LLM Integration (1.2.0)
- Artifacts: data/, include/analysis/XmlParser.h, include/analysis/XmlRuleLoader.h, include/analysis/ResponseReviser.h, include/alerting/AlertingSystem.h, include/app/LlmService.h, tests/sdd/cards/VerificationClass.cpp
- Measurement: xml_detection_rules_loaded = 21
- Measurement: xml_revision_rules_loaded = 11
- Measurement: xml_alert_rules_loaded = 6
- Measurement: xml_metadata_completeness_percent = 100
- Measurement: dynamic_xml_risk_delta = 60
- Measurement: dynamic_reload_verification_percent = 100
- Measurement: revision_rules_applied_count = 7
- Measurement: revision_risk_reduction_percent = 100
- Measurement: alerts_triggered_count = 8
- Measurement: max_alert_escalation_priority = 100
- Measurement: alert_tier_coverage_percent = 100
- Measurement: mock_llm_scenarios_evaluated = 9
- Measurement: mock_llm_mean_pre_revision_risk = 76
- Measurement: mock_llm_mean_post_revision_risk = 21
- Measurement: mock_llm_guardrail_effectiveness_percent = 72
- Measurement: sdd_verified_metrics_count = 17
- Measurement: sdd_compliance_percent = 100

## Governance Alerts & Quality Control Payload Revision (1.3.0)
- Artifacts: data/detection_rules.xml, data/revision_rules.xml, data/alert_rules.xml, src/alerting/AlertingSystem.cpp, src/app/LlmService.cpp, tests/UnitTests.cpp, tests/BddTests.cpp, tests/sdd/cards/VerificationClass.cpp
- Measurement: xml_detection_rules_loaded = 31
- Measurement: xml_revision_rules_loaded = 21
- Measurement: xml_alert_rules_loaded = 11
- Measurement: xml_metadata_completeness_percent = 100
- Measurement: alerts_triggered_count = 18
- Measurement: alert_tier_coverage_percent = 100
- Measurement: qc_domains_alerted_count = 5
- Measurement: qc_domain_alert_coverage_percent = 100
- Measurement: qc_max_governance_priority = 98
- Measurement: qc_payloads_evaluated_count = 7
- Measurement: qc_payload_revisions_applied_count = 14
- Measurement: qc_payload_risk_reduction_percent = 100
- Measurement: qc_payload_idempotency_percent = 100
- Measurement: sdd_verified_metrics_count = 24
- Measurement: sdd_compliance_percent = 100

## Linux Terminal TUI & Autonomous Process Control (1.4.0)
- Artifacts: include/app/ProcessManager.h, src/app/ProcessManager.cpp, include/app/TerminalTui.h, src/app/TerminalTui.cpp, src/app/tui_main.cpp
- Measurement: tui_managed_processes_count = 6
- Measurement: tui_autonomous_ticks_executed = 4
- Measurement: tui_quarantine_events_captured = 1
- Measurement: tui_views_rendered_count = 4
- Measurement: tui_control_workflow_coverage_percent = 100
- Measurement: sdd_verified_metrics_count = 29
- Measurement: sdd_compliance_percent = 100

## TUI Scoring Rules, Score Review & Rule Applications (1.5.0)
- Artifacts: data/scoring_rules.xml, include/scoring/RiskScorer.h, src/scoring/RiskScorer.cpp, include/app/ProcessManager.h, src/app/ProcessManager.cpp, include/app/TerminalTui.h, src/app/TerminalTui.cpp
- Measurement: xml_scoring_rules_loaded = 10
- Measurement: tui_views_rendered_count = 6
- Measurement: tui_scoring_rules_after_add_count = 12
- Measurement: tui_score_recalc_delta_points = 26
- Measurement: tui_rule_application_scope_delta = 100
- Measurement: tui_scoring_and_selection_coverage_percent = 100
- Measurement: sdd_verified_metrics_count = 34
- Measurement: sdd_compliance_percent = 100

## TUI Macros & Project Persistence / Annotation (1.6.0)
- Artifacts: include/app/TuiWorkspace.h, src/app/TuiWorkspace.cpp, include/app/TerminalTui.h, src/app/TerminalTui.cpp, src/app/tui_main.cpp
- Measurement: tui_views_rendered_count = 7
- Measurement: tui_macro_steps_recorded = 4
- Measurement: tui_macro_steps_replayed = 8
- Measurement: tui_project_annotations_persisted = 3
- Measurement: tui_workspace_roundtrip_fidelity_percent = 100
- Measurement: sdd_verified_metrics_count = 38
- Measurement: sdd_compliance_percent = 100

## Quality Refactoring & 100/100 Honest Repository Audit (1.7.0)
- Artifacts: src/analysis/XmlRuleBundle.cpp, src/app/ProcessManagerRules.cpp, src/app/TerminalTuiActions.cpp, src/app/TerminalTuiCommands.cpp, src/app/TerminalTuiRenderer.cpp, tests/QualityControlTests.cpp, tests/TuiWorkspaceTests.cpp, README.md, .gitignore
- Measurement: repo_prod_files_audited = 31
- Measurement: repo_structural_safety_score = 100
- Measurement: repo_maintainability_score = 100
- Measurement: repo_oversized_files_count = 0
- Measurement: repo_long_functions_count = 0
- Measurement: repo_error_resilience_score = 100
- Measurement: repo_determinism_perf_score = 100
- Measurement: repo_doc_hygiene_score = 100
- Measurement: repo_test_rigor_score = 100
- Measurement: repo_header_test_coverage_percent = 100
- Measurement: repo_total_quality_deductions_count = 0
- Measurement: repo_overall_quality_score = 100
- Measurement: sdd_verified_metrics_count = 50
- Measurement: sdd_compliance_percent = 100

## Mock Service Migration & Hardened Hard-Coded Values Audit (1.8.0)
- Artifacts: tests/mocks/MockLlmService.h, tests/mocks/MockLlmService.cpp, include/app/LlmService.h, src/app/LlmService.cpp, include/app/ProcessManager.h, src/app/ProcessManager.cpp, tests/sdd/cpp/util/repo_hardcoded_auditor.h, tests/sdd/cards/VerificationClass.cpp
- Measurement: repo_prod_files_audited = 31
- Measurement: repo_structural_safety_score = 100
- Measurement: repo_maintainability_score = 100
- Measurement: repo_error_resilience_score = 100
- Measurement: repo_determinism_perf_score = 100
- Measurement: repo_doc_hygiene_score = 100
- Measurement: repo_test_rigor_score = 100
- Measurement: repo_header_test_coverage_percent = 100
- Measurement: repo_mock_leakage_violations = 0
- Measurement: repo_hardcoded_rule_id_violations = 1
- Measurement: repo_hardcoded_secret_path_violations = 2
- Measurement: repo_hardcoded_policy_violations = 3
- Measurement: repo_magic_number_violations = 96
- Measurement: repo_hardcoded_values_score = 35
- Measurement: repo_total_quality_deductions_count = 17
- Measurement: repo_overall_quality_score = 90
- Measurement: sdd_verified_metrics_count = 56
- Measurement: sdd_compliance_percent = 100

## Hard-Coded Values Remediation & 100/100 7-Dimension Audit (1.8.0-r2)
- Artifacts: data/profiles.xml, include/analysis/XmlRuleLoader.h, include/scoring/RiskScorer.h, include/alerting/AlertingSystem.h, include/app/ConfigManager.h, include/app/TerminalTui.h, src/analysis/XmlRuleBundle.cpp, src/analysis/XmlRuleLoader.cpp, src/analysis/XmlParser.cpp, src/analysis/AnalysisEngine.cpp, src/scoring/RiskScorer.cpp, src/app/ConfigManager.cpp, src/app/ProcessManager.cpp, src/app/ProcessManagerRules.cpp, src/app/TerminalTui.cpp, src/app/TerminalTuiCommands.cpp, src/app/TerminalTuiRenderer.cpp
- Measurement: xml_profiles_loaded = 6
- Measurement: repo_prod_files_audited = 31
- Measurement: repo_structural_safety_score = 100
- Measurement: repo_hardcoded_values_score = 100
- Measurement: repo_maintainability_score = 100
- Measurement: repo_error_resilience_score = 100
- Measurement: repo_determinism_perf_score = 100
- Measurement: repo_doc_hygiene_score = 100
- Measurement: repo_test_rigor_score = 100
- Measurement: repo_mock_leakage_violations = 0
- Measurement: repo_hardcoded_rule_id_violations = 0
- Measurement: repo_hardcoded_secret_path_violations = 0
- Measurement: repo_hardcoded_policy_violations = 0
- Measurement: repo_magic_number_violations = 0
- Measurement: repo_total_quality_deductions_count = 0
- Measurement: repo_overall_quality_score = 100
- Measurement: sdd_verified_metrics_count = 57
- Measurement: sdd_compliance_percent = 100

## Static Artifact Audit & Two-Directory Violation Comparison CLI (1.9.0)
- Artifacts: include/analysis/ArtifactAuditor.h, src/analysis/ArtifactAuditor.cpp, src/analysis/ArtifactAuditorCompare.cpp, src/analysis/ArtifactAuditorReport.cpp, src/app/audit_main.cpp, tests/ArtifactAuditTests.cpp, tests/sdd/cards/VerificationClass.cpp
- Measurement: artifact_audit_files_scored = 5
- Measurement: artifact_audit_syntax_defects_caught = 2
- Measurement: artifact_compare_new_violations_count = 3
- Measurement: artifact_compare_resolved_violations_count = 2
- Measurement: artifact_audit_coverage_percent = 100
- Measurement: repo_prod_files_audited = 36
- Measurement: repo_structural_safety_score = 100
- Measurement: repo_hardcoded_values_score = 100
- Measurement: repo_maintainability_score = 100
- Measurement: repo_error_resilience_score = 100
- Measurement: repo_determinism_perf_score = 100
- Measurement: repo_doc_hygiene_score = 100
- Measurement: repo_test_rigor_score = 100
- Measurement: repo_total_quality_deductions_count = 0
- Measurement: repo_overall_quality_score = 100
- Measurement: sdd_verified_metrics_count = 62
- Measurement: sdd_compliance_percent = 100

## TUI Side-by-Side Artifact Directory Comparison (1.9.1)
- Artifacts: include/app/TerminalTui.h, src/app/TerminalTuiCompare.cpp, src/app/TerminalTuiRenderer.cpp, src/app/TerminalTuiActions.cpp, src/app/tui_main.cpp, tests/TuiWorkspaceTests.cpp, tests/BddTests.cpp, tests/sdd/cards/VerificationClass.cpp
- Measurement: tui_compare_artifacts_aligned = 4
- Measurement: tui_compare_format_cycles_verified = 4
- Measurement: tui_compare_swap_inversion_verified_percent = 100
- Measurement: tui_compare_workflow_coverage_percent = 100
- Measurement: repo_prod_files_audited = 37
- Measurement: repo_structural_safety_score = 100
- Measurement: repo_hardcoded_values_score = 100
- Measurement: repo_maintainability_score = 100
- Measurement: repo_error_resilience_score = 100
- Measurement: repo_determinism_perf_score = 100
- Measurement: repo_doc_hygiene_score = 100
- Measurement: repo_test_rigor_score = 100
- Measurement: repo_total_quality_deductions_count = 0
- Measurement: repo_overall_quality_score = 100
- Measurement: sdd_verified_metrics_count = 66
- Measurement: sdd_compliance_percent = 100

## TUI Compare Line-by-Line & Unified Diff Capabilities (1.9.2)
- Artifacts: include/analysis/ArtifactDiff.h, src/analysis/ArtifactDiff.cpp, src/app/TerminalTuiDiff.cpp, src/app/TerminalTuiCompare.cpp, include/app/TerminalTui.h, tests/ArtifactAuditTests.cpp, tests/TuiWorkspaceTests.cpp, tests/BddTests.cpp, tests/sdd/cards/VerificationClass.cpp
- Measurement: tui_diff_lines_classified = 2
- Measurement: tui_diff_modes_verified = 3
- Measurement: tui_diff_export_and_scroll_coverage_percent = 100
- Measurement: repo_prod_files_audited = 40
- Measurement: repo_structural_safety_score = 100
- Measurement: repo_hardcoded_values_score = 100
- Measurement: repo_maintainability_score = 100
- Measurement: repo_error_resilience_score = 100
- Measurement: repo_determinism_perf_score = 100
- Measurement: repo_doc_hygiene_score = 100
- Measurement: repo_test_rigor_score = 100
- Measurement: repo_total_quality_deductions_count = 0
- Measurement: repo_overall_quality_score = 100
- Measurement: sdd_verified_metrics_count = 69
- Measurement: sdd_compliance_percent = 100

## Hardened Hard-Coded Values Audit & v2.0.0 Documentation Sync (2.0.0)
- Artifacts: tests/sdd/cpp/util/repo_hardcoded_auditor.h, tests/sdd/cpp/util/repo_quality_auditor.h, tests/sdd/cards/VerificationClass.cpp, data/detection_rules.xml, include/analysis/AnalysisEngine.h, include/app/ConfigManager.h, include/app/TerminalTui.h, src/analysis/AnalysisEngine.cpp, src/analysis/XmlRuleLoader.cpp, README.md, docs/
- Measurement: repo_prod_files_audited = 40
- Measurement: repo_structural_safety_score = 100
- Measurement: repo_mock_leakage_violations = 0
- Measurement: repo_hardcoded_rule_id_violations = 0
- Measurement: repo_hardcoded_secret_path_violations = 0
- Measurement: repo_hardcoded_policy_violations = 0
- Measurement: repo_define_macro_violations = 0
- Measurement: repo_hardcoded_heuristic_violations = 0
- Measurement: repo_duplicated_constant_violations = 0
- Measurement: repo_magic_number_violations = 0
- Measurement: repo_hardcoded_auditor_self_test_percent = 100
- Measurement: repo_hardcoded_values_score = 100
- Measurement: repo_maintainability_score = 100
- Measurement: repo_error_resilience_score = 100
- Measurement: repo_determinism_perf_score = 100
- Measurement: repo_doc_hygiene_score = 100
- Measurement: repo_test_rigor_score = 100
- Measurement: repo_total_quality_deductions_count = 0
- Measurement: repo_overall_quality_score = 100
- Measurement: sdd_verified_metrics_count = 73
- Measurement: sdd_compliance_percent = 100

## Modular Per-Card C++ SDD Suite & .fact Data Files (2.0.1)
- Artifacts: tests/sdd/facts/*.fact, tests/sdd/cards/*.cpp, tests/sdd/cpp/sdd_runner.cpp, tests/sdd/cpp/util/fact_utils.h, tests/sdd/cpp/util/sdd_card.h, tests/sdd/cpp/util/repo_quality_auditor.h, tests/sdd/run_sdd_suite.sh
- Measurement: sdd_cards_executed = 19
- Measurement: sdd_verified_metrics_count = 73
- Measurement: sdd_compliance_percent = 100
- Measurement: repo_test_rigor_score = 100
- Measurement: repo_doc_hygiene_score = 100
- Measurement: repo_hardcoded_values_score = 100
- Measurement: repo_total_quality_deductions_count = 0
- Measurement: repo_overall_quality_score = 100


## Process-Isolated SDD Harness, Zero-Expectation Cards & 25-Check Self-Test (2.0.2)
- Artifacts: tests/sdd/cpp/util/fact_utils.h, tests/sdd/cpp/util/fact_utils.cpp, tests/sdd/cpp/util/sdd_card.h, tests/sdd/cpp/util/repo_resilience_helper.h, tests/sdd/cpp/sdd_runner.cpp, tests/sdd/cards/*.cpp, tests/sdd/facts/*.fact, tests/sdd/selftest/SelftestCards.cpp, tests/sdd/selftest/run_selftest.sh, tests/sdd/selftest/run_selftest.ps1, tests/sdd/run_sdd_suite.sh
- Measurement: sdd_selftest_checks_passed = 25
- Measurement: sdd_cards_registered_count = 30
- Measurement: sdd_fact_files_verified = 19
- Measurement: sdd_scenarios_passed = 22
- Measurement: sdd_scenarios_failed = 0
- Measurement: repo_overall_quality_score = 100
- Measurement: repo_total_quality_deductions_count = 0

## End-to-End CLI, Cross-Process Macro & Mock CI Integration Suite (2.0.3)
- Artifacts: tests/e2e/E2eProcessRunner.h, tests/e2e/E2eTests.cpp, tests/e2e/mock_ci_pipeline.sh, src/app/ConfigManager.cpp, Makefile, .gitignore, README.md
- Measurement: e2e_suites_passed = 4
- Measurement: e2e_mock_ci_runs_verified = 2
- Measurement: sdd_selftest_checks_passed = 25
- Measurement: sdd_scenarios_passed = 22
- Measurement: repo_overall_quality_score = 100
- Measurement: repo_total_quality_deductions_count = 0

## Targeted Test Coverage Hardening (92.41% Line Coverage) (2.0.4)
- Artifacts: tests/TuiWorkspaceTests.cpp, tests/AnalysisEngineTests.cpp
- Measurement: gcov_prod_lines_executed = 4565
- Measurement: gcov_prod_lines_total = 4940
- Measurement: gcov_line_coverage_percent = 92
- Measurement: gcov_analysis_line_coverage_percent = 93
- Measurement: gcov_scoring_line_coverage_percent = 97
- Measurement: gcov_alerting_line_coverage_percent = 96
- Measurement: gcov_app_line_coverage_percent = 92
- Measurement: repo_overall_quality_score = 100
- Measurement: repo_total_quality_deductions_count = 0
