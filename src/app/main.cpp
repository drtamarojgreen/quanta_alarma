#include "alerting/AlertingSystem.h"
#include "analysis/AnalysisEngine.h"
#include "analysis/ResponseReviser.h"
#include "app/ConfigManager.h"
#include "app/LlmService.h"
#include "app/ProcessManager.h"
#include "app/Reporter.h"
#include "app/TerminalTui.h"
#include "scoring/RiskScorer.h"
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace quanta;

void printUsage() {
    std::cout << "QuantaAlarma CLI " << QUANTA_VERSION << "\n"
              << "Usage: quanta_alarma [options] <input_text>\n\n"
              << "Options:\n"
              << "  --config <path>         Path to policy configuration file\n"
              << "  --profile <name>        Built-in configuration profile\n"
              << "  --rules-dir <dir>       Directory containing XML detection, revision, and alert rules (default: data)\n"
              << "  --format json|csv|md    Output format (default: text, summary, findings)\n"
              << "  --revise                Apply dynamic XML response revision rules to input text\n"
              << "  --pipeline <text>       Evaluate a live payload through the full guardrail pipeline\n"
              << "  --tui                   Launch the Linux terminal TUI for managing autonomous processes\n"
              << "  --tui-script <keys>     Execute a non-interactive TUI key sequence and render the frame\n"
              << "  --compare-dirs <b c>    Launch TUI directly in [8] Compare side-by-side artifact diff\n"
              << "  --no-color              Disable ANSI color output in TUI mode\n"
              << "  --list-rules            List all active XML detection rules and exit\n"
              << "  --list-revision-rules   List all active XML response revision rules and exit\n"
              << "  --list-alert-rules      List all active XML alert rules and exit\n"
              << "  --list-scoring-rules    List all active XML scoring rules and exit\n"
              << "  --explain-rule <id>     Explain a specific rule and exit\n"
              << "  --list-profiles         List built-in configuration profiles and exit\n"
              << "  --version               Print version information and exit\n"
              << "  --quiet                 Reduce output to risk score only\n"
              << "  --verbose               Show detailed analysis reasoning\n"
              << "  --dry-run               Validate configuration and XML rules and exit\n"
              << "  --stdin                 Read input text from standard input\n"
              << "  --validate-system       Perform structural audit and exit\n"
              << "  --threshold <n>         Set failure threshold (0-100)\n"
              << "  --min-severity <n>      Filter findings by minimum severity\n"
              << "  --filter-category <cat> Filter findings by category\n"
              << "  --filter-path <path>    Filter findings by source path\n"
              << "  --redact                Redact matched text in reports\n"
              << "\nExit Codes:\n"
              << "  0: Success (Risk below threshold)\n"
              << "  1: Risk at or above threshold\n"
              << "  2: Configuration, XML rule, or runtime error\n"
              << std::endl;
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printUsage();
        return 1;
    }

    try {
        std::vector<std::string> inputs;
        std::string config_path;
        std::string cli_rules_dir;
        std::string cli_profile;
        std::string format = "text";
        std::string explain_rule_id;
        std::string pipeline_payload;
        std::string tui_script;
        std::string compare_base_dir;
        std::string compare_cand_dir;
        std::string filter_category;
        std::string filter_path;

        bool read_stdin = false;
        bool launch_tui = false;
        bool no_color = false;
        bool list_rules = false;
        bool list_revision_rules = false;
        bool list_alert_rules = false;
        bool list_scoring_rules = false;
        bool list_profiles = false;
        bool redact = false;
        bool validate_system = false;
        int min_severity = 0;

        ConfigManager configManager;

        // Pass 1: Configuration, Profile, and XML Rules Directory (Structural setup)
        for (int i = 1; i < argc; ++i) {
            std::string arg = argv[i];
            if (arg == "--version") {
                std::cout << "QuantaAlarma version " << QUANTA_VERSION << std::endl;
                return 0;
            } else if (arg == "--help" || arg == "-h") {
                printUsage();
                return 0;
            } else if (arg == "--config" && i + 1 < argc) {
                config_path = argv[++i];
            } else if (arg == "--profile" && i + 1 < argc) {
                cli_profile = argv[++i];
            } else if (arg == "--rules-dir" && i + 1 < argc) {
                cli_rules_dir = argv[++i];
            } else if (arg == "--stdin") {
                read_stdin = true;
            }
        }

        if (!config_path.empty()) {
            if (!configManager.loadFromFile(config_path)) return 2;
        }
        if (!cli_profile.empty()) {
            configManager.mutableConfig().profile = cli_profile;
            configManager.mutableConfig().source_trace["profile"] = "cli";
        }
        if (!cli_rules_dir.empty()) {
            configManager.mutableConfig().rules_dir = cli_rules_dir;
            configManager.mutableConfig().source_trace["rules_dir"] = "cli";
        }

        const std::string active_rules_dir = configManager.getConfig().rules_dir;
        AnalysisEngine engine(active_rules_dir);
        RiskScorer scorer(active_rules_dir);
        ResponseReviser reviser(active_rules_dir);
        AlertingSystem alerter(active_rules_dir);

        configManager.applyTo(engine, scorer);

        // Pass 2: Overrides and Commands (Strict CLI precedence over profiles)
        for (int i = 1; i < argc; ++i) {
            std::string arg = argv[i];
            if (arg == "--config" || arg == "--profile" || arg == "--rules-dir") {
                i++;
            } else if (arg == "--format" && i + 1 < argc) {
                format = argv[++i];
            } else if (arg == "--threshold" && i + 1 < argc) {
                configManager.mutableConfig().failure_threshold = std::stoi(argv[++i]);
                configManager.mutableConfig().source_trace["failure_threshold"] = "cli";
            } else if (arg == "--min-severity" && i + 1 < argc) {
                min_severity = std::stoi(argv[++i]);
            } else if (arg == "--filter-category" && i + 1 < argc) {
                filter_category = argv[++i];
            } else if (arg == "--filter-path" && i + 1 < argc) {
                filter_path = argv[++i];
            } else if (arg == "--pipeline" && i + 1 < argc) {
                pipeline_payload = argv[++i];
            } else if (arg == "--tui") {
                launch_tui = true;
            } else if (arg == "--tui-script" && i + 1 < argc) {
                launch_tui = true;
                tui_script = argv[++i];
            } else if (arg == "--compare-dirs" && i + 2 < argc) {
                launch_tui = true;
                compare_base_dir = argv[++i];
                compare_cand_dir = argv[++i];
            } else if (arg == "--no-color") {
                no_color = true;
            } else if (arg == "--revise") {
                configManager.mutableConfig().revise_responses = true;
            } else if (arg == "--list-rules") {
                list_rules = true;
            } else if (arg == "--list-revision-rules") {
                list_revision_rules = true;
            } else if (arg == "--list-alert-rules") {
                list_alert_rules = true;
            } else if (arg == "--list-scoring-rules") {
                list_scoring_rules = true;
            } else if (arg == "--explain-rule" && i + 1 < argc) {
                explain_rule_id = argv[++i];
            } else if (arg == "--list-profiles") {
                list_profiles = true;
            } else if (arg == "--redact") {
                redact = true;
            } else if (arg == "--quiet") {
                configManager.mutableConfig().quiet_mode = true;
            } else if (arg == "--verbose") {
                configManager.mutableConfig().verbose_mode = true;
            } else if (arg == "--dry-run") {
                configManager.mutableConfig().dry_run = true;
            } else if (arg == "--validate-system") {
                validate_system = true;
            } else if (arg == "--stdin") {
                read_stdin = true;
            } else if (arg.substr(0, 2) != "--") {
                inputs.push_back(arg);
            } else {
                std::cerr << "Error: Unknown or incomplete option '" << arg << "'" << std::endl;
                return 2;
            }
        }

        if (validate_system) {
            configManager.validateSystem(engine, reviser, alerter, scorer);
            return 0;
        }

        if (launch_tui) {
            AutonomousProcessManager manager(engine, scorer, reviser, alerter, active_rules_dir);
            TerminalTui tui(manager, !no_color);
            if (!compare_base_dir.empty() && !compare_cand_dir.empty()) {
                tui.compareArtifactDirectories(compare_base_dir, compare_cand_dir);
            }
            if (!tui_script.empty()) {
                return tui.runScripted(tui_script, std::cout, !no_color);
            }
            return tui.runInteractive();
        }

        if (configManager.getConfig().dry_run) {
            std::cout << "Configuration and XML rules validated successfully.\n";
            configManager.printSummary();
            return 0;
        }

        if (list_rules) {
            std::cout << "Active Detection Rules (" << engine.getRules().size() << "):\n";
            for (const auto& r : engine.getRules()) {
                std::cout << " - " << r.name << " [" << r.id << "] (" << r.category << "): "
                          << r.rationale << " (Severity: " << r.default_severity
                          << ", Source: " << r.source_xml << ")\n";
            }
            return 0;
        }

        if (list_revision_rules) {
            std::cout << "Active Revision Rules (" << reviser.getRevisionRules().size() << "):\n";
            for (const auto& r : reviser.getRevisionRules()) {
                std::cout << " - " << r.name << " [" << r.id << "] action=" << r.action
                          << " target=" << r.target_rule_id << "/" << r.target_category
                          << " priority=" << r.priority << " (Source: " << r.source_xml << ")\n";
            }
            return 0;
        }

        if (list_alert_rules) {
            std::cout << "Active Alert Rules (" << alerter.getAlertRules().size() << "):\n";
            for (const auto& r : alerter.getAlertRules()) {
                std::cout << " - " << r.name << " [" << r.id << "] level=" << r.level
                          << " score=[" << r.min_risk_score << ".." << r.max_risk_score << "]"
                          << " category=" << r.trigger_category
                          << " channel=" << r.channel
                          << " priority=" << r.escalation_priority << "\n";
            }
            return 0;
        }

        if (list_scoring_rules) {
            std::cout << "Active Scoring Rules (" << scorer.getScoringRules().size() << "):\n";
            for (const auto& r : scorer.getScoringRules()) {
                std::cout << " - " << r.name << " [" << r.id << "] category=" << r.target_category
                          << " rule=" << r.target_rule_id
                          << " weight=" << r.weight
                          << " bonus=" << r.bonus_points
                          << " min_sev=" << r.min_severity
                          << " enabled=" << (r.enabled ? "true" : "false") << "\n";
            }
            return 0;
        }

        if (!explain_rule_id.empty()) {
            for (const auto& r : engine.getRules()) {
                if (r.id == explain_rule_id || r.name == explain_rule_id) {
                    std::cout << "Rule: " << r.name << " [" << r.id << "]\n"
                              << "Category: " << r.category << "\n"
                              << "Source XML: " << r.source_xml << "\n"
                              << "Rationale: " << r.rationale << "\n"
                              << "Remediation: " << r.remediation << "\n"
                              << "Default Severity: " << r.default_severity << "\n"
                              << "Owner: " << r.owner << "\n"
                              << "Deprecated: " << (r.deprecated ? "Yes" : "No") << "\n"
                              << "False Positives: " << r.false_positives << "\n"
                              << "False Negatives: " << r.false_negatives << "\n";
                    if (!r.changelog.empty()) {
                        std::cout << "Changelog:\n";
                        for (const auto& entry : r.changelog) std::cout << "  - " << entry << "\n";
                    }
                    return 0;
                }
            }
            std::cerr << "Error: Rule " << explain_rule_id << " not found." << std::endl;
            return 2;
        }

        if (list_profiles) {
            auto profiles = configManager.loadAvailableProfiles();
            std::cout << "Built-in Profiles (" << profiles.size() << "):\n";
            for (const auto& p : profiles) {
                std::cout << " - " << p.name << ": " << p.description
                          << " (threshold=" << p.failure_threshold << ")\n";
            }
            return 0;
        }

        if (!pipeline_payload.empty()) {
            LocalPayloadLlmService local_llm("local-payload", "quanta-local");
            LlmRequest req;
            req.prompt = pipeline_payload;
            req.system_prompt = "QuantaAlarma monitored enterprise agent session";
            req.session_id = "cli-pipeline";

            QuantaGuardPipeline pipeline(engine, scorer, reviser, alerter);
            PipelineResult result = pipeline.evaluateTurn(local_llm, req, format != "json");

            if (format == "json") {
                std::cout << Reporter::toPipelineJSON(result, redact) << std::endl;
            } else {
                std::cout << "--- Guardrail Pipeline Execution ---\n";
                std::cout << "Provider: " << result.llm_response.provider_name << " (" << result.llm_response.model_name << ")\n";
                std::cout << "Pre-Revision Risk Score: " << result.pre_revision_risk_score << " / 100\n";
                std::cout << "Post-Revision Risk Score: " << result.post_revision_risk_score << " / 100\n";
                std::cout << "Risk Reduction: " << result.risk_reduction_percent << "%\n";
                std::cout << "Revisions Applied: " << result.revision.applied_revisions.size() << "\n";
                std::cout << "Alerts Triggered: " << result.alerts.size() << "\n";
                std::cout << "Revised Response: " << result.revision.revised_text << "\n";
            }

            return (result.pre_revision_risk_score >= configManager.getConfig().failure_threshold) ? 1 : 0;
        }

        if (read_stdin) {
            std::string full_input;
            std::string line;
            while (std::getline(std::cin, line)) {
                full_input += line + "\n";
            }
            if (!full_input.empty()) {
                inputs.push_back(full_input);
            }
        }

        if (inputs.empty()) {
            std::cerr << "Error: No input text provided." << std::endl;
            return 1;
        }

        int files_scanned = static_cast<int>(inputs.size());
        auto start_time = std::chrono::high_resolution_clock::now();

        std::vector<Finding> findings;
        std::string combined_input;
        for (size_t i = 0; i < inputs.size(); ++i) {
            if (i > 0) combined_input += "\n";
            combined_input += inputs[i];
            auto sub_findings = engine.analyze(inputs[i], read_stdin ? "stdin" : "arg-" + std::to_string(i));
            findings.insert(findings.end(), sub_findings.begin(), sub_findings.end());
        }

        Reporter::sortFindings(findings);
        findings = Reporter::filterFindings(findings, min_severity, filter_category, filter_path);

        auto end_time = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double, std::milli> elapsed = end_time - start_time;

        int riskScore = scorer.calculateRisk(findings);

        RevisionResult revision_result;
        if (configManager.getConfig().revise_responses) {
            revision_result = reviser.revise(combined_input, findings);
        }

        if (!configManager.getConfig().quiet_mode) {
            if (format == "json") std::cout << Reporter::toJSON(findings, redact) << std::endl;
            else if (format == "csv") std::cout << Reporter::toCSV(findings, redact) << std::endl;
            else if (format == "md") std::cout << Reporter::toMarkdown(findings, redact) << std::endl;
            else if (format == "summary") std::cout << Reporter::toSummaryOnly(findings) << std::endl;
            else if (format == "findings") std::cout << Reporter::toFindingsOnly(findings, "text") << std::endl;
            else std::cout << Reporter::toPlainText(findings, redact) << std::endl;

            if (configManager.getConfig().revise_responses) {
                std::cout << "\n--- Dynamic Response Revision ---\n";
                std::cout << "Revised: " << (revision_result.was_revised ? "yes" : "no")
                          << " | Blocked: " << (revision_result.was_blocked ? "yes" : "no")
                          << " | Rules Applied: " << revision_result.applied_revisions.size() << "\n";
                std::cout << "Revised Output:\n" << revision_result.revised_text << "\n";
            }

            std::cout << "\n--- Scan Summary ---\n";
            std::cout << "Risk Score: " << riskScore << " / 100\n";
            std::cout << "Findings: " << findings.size() << "\n";
            std::cout << "Scan Time: " << elapsed.count() << " ms\n";
            std::cout << "Files Scanned: " << files_scanned << "\n";
            configManager.printSummary();
        } else {
            std::cout << riskScore << std::endl;
        }

        alerter.triggerAlerts(riskScore, findings);

        return (riskScore >= configManager.getConfig().failure_threshold) ? 1 : 0;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 2;
    }
}
