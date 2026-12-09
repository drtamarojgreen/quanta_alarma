#include "alerting/AlertingSystem.h"
#include "analysis/AnalysisEngine.h"
#include "analysis/ArtifactAuditor.h"
#include "app/ConfigManager.h"
#include "scoring/RiskScorer.h"
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace quanta;

namespace {

constexpr int EXIT_OK = 0;
constexpr int EXIT_VIOLATION = 1;
constexpr int EXIT_ERROR = 2;

struct AuditCliArgs {
    std::string mode; // "check" or "compare"
    std::vector<std::string> dirs;
    std::string rules_dir;
    std::string config_path;
    std::string profile;
    std::string format = "text";
    ArtifactAuditOptions audit_opts;
    bool has_threshold_override = false;
    int threshold_override = DEFAULT_FAILURE_THRESHOLD;
    bool fail_on_regression = false;
    bool redact = false;
    bool quiet = false;
    bool show_help = false;
    bool show_version = false;
};

void printAuditUsage() {
    std::cout << "QuantaAlarma Static Artifact Audit CLI " << QUANTA_VERSION << "\n"
              << "Usage:\n"
              << "  quanta_alarma_audit check <dir> [options]\n"
              << "  quanta_alarma_audit compare <baseline_dir> <candidate_dir> [options]\n\n"
              << "Options:\n"
              << "  --rules-dir <dir>         Directory containing XML rules & profiles (default: data)\n"
              << "  --config <path>           Path to policy configuration file\n"
              << "  --profile <name>          Policy profile from profiles.xml\n"
              << "  --format text|json|md|csv Report output format (default: text)\n"
              << "  --filter-format <fmt>     Restrict scan to json, xml, or text artifacts\n"
              << "  --filter-category <cat>   Restrict findings to a specific rule category\n"
              << "  --min-severity <1-10>     Minimum finding severity to include\n"
              << "  --threshold <0-100>       Failure risk threshold in check mode\n"
              << "  --fail-on-regression      Exit 1 in compare mode if new violations or higher mean risk\n"
              << "  --redact                  Redact matched text in text/JSON output\n"
              << "  --quiet                   Emit compact numeric score/delta only\n"
              << "  --version                 Print version information and exit\n"
              << "  --help, -h                Print this help message and exit\n\n"
              << "Exit Codes:\n"
              << "  0: Audit clean / below threshold / no regression\n"
              << "  1: Risk threshold exceeded (check) or regression detected (compare)\n"
              << "  2: Invalid arguments, missing directory, or runtime error\n";
}

AuditCliArgs parseArgs(int argc, char* argv[]) {
    AuditCliArgs args;
    for (int i = 1; i < argc; ++i) {
        std::string tok = argv[i];
        if (tok == "--help" || tok == "-h") { args.show_help = true; return args; }
        if (tok == "--version") { args.show_version = true; return args; }
        if (tok == "--rules-dir" && i + 1 < argc) { args.rules_dir = argv[++i]; }
        else if (tok == "--config" && i + 1 < argc) { args.config_path = argv[++i]; }
        else if (tok == "--profile" && i + 1 < argc) { args.profile = argv[++i]; }
        else if (tok == "--format" && i + 1 < argc) { args.format = argv[++i]; }
        else if (tok == "--filter-format" && i + 1 < argc) { args.audit_opts.filter_format = argv[++i]; }
        else if (tok == "--filter-category" && i + 1 < argc) { args.audit_opts.filter_category = argv[++i]; }
        else if (tok == "--min-severity" && i + 1 < argc) { args.audit_opts.min_severity = std::stoi(argv[++i]); }
        else if (tok == "--threshold" && i + 1 < argc) {
            args.has_threshold_override = true;
            args.threshold_override = std::stoi(argv[++i]);
        }
        else if (tok == "--fail-on-regression") { args.fail_on_regression = true; }
        else if (tok == "--redact") { args.redact = true; }
        else if (tok == "--quiet") { args.quiet = true; }
        else if (tok.rfind("--", 0) == 0) {
            throw std::runtime_error("Unknown or incomplete option '" + tok + "'");
        } else if (args.mode.empty() && (tok == "check" || tok == "compare")) {
            args.mode = tok;
        } else {
            args.dirs.push_back(tok);
        }
    }
    if (args.mode.empty() && !args.dirs.empty()) {
        args.mode = (args.dirs.size() == 2) ? "compare" : "check";
    }
    return args;
}

int runCheckMode(const ArtifactAuditor& auditor, const AuditCliArgs& args, int threshold) {
    if (args.dirs.size() != 1) {
        throw std::runtime_error("check mode requires exactly one directory path");
    }
    DirectoryAuditReport rep = auditor.auditDirectory(args.dirs[0], args.audit_opts);
    if (args.quiet) {
        std::cout << rep.mean_risk_score << " " << rep.max_risk_score << " " << rep.total_violations << "\n";
    } else if (args.format == "json") {
        std::cout << ArtifactAuditor::formatAuditJSON(rep, args.redact) << "\n";
    } else if (args.format == "md") {
        std::cout << ArtifactAuditor::formatAuditMarkdown(rep);
    } else if (args.format == "csv") {
        std::cout << ArtifactAuditor::formatAuditCSV(rep);
    } else if (args.format == "text") {
        std::cout << ArtifactAuditor::formatAuditText(rep, args.redact);
    } else {
        throw std::runtime_error("Unsupported --format '" + args.format + "' (expected text, json, md, or csv)");
    }
    return (rep.max_risk_score >= threshold) ? EXIT_VIOLATION : EXIT_OK;
}

int runCompareMode(const ArtifactAuditor& auditor, const AuditCliArgs& args) {
    if (args.dirs.size() != 2) {
        throw std::runtime_error("compare mode requires exactly two directory paths: <baseline_dir> <candidate_dir>");
    }
    DirectoryComparisonReport cmp = auditor.compareDirectories(args.dirs[0], args.dirs[1], args.audit_opts);
    if (args.quiet) {
        std::cout << cmp.net_violation_delta << " " << cmp.new_violations_count << " " << cmp.resolved_violations_count << "\n";
    } else if (args.format == "json") {
        std::cout << ArtifactAuditor::formatComparisonJSON(cmp, args.redact) << "\n";
    } else if (args.format == "md") {
        std::cout << ArtifactAuditor::formatComparisonMarkdown(cmp);
    } else if (args.format == "csv") {
        std::cout << ArtifactAuditor::formatComparisonCSV(cmp);
    } else if (args.format == "text") {
        std::cout << ArtifactAuditor::formatComparisonText(cmp, args.redact);
    } else {
        throw std::runtime_error("Unsupported --format '" + args.format + "' (expected text, json, md, or csv)");
    }
    return (args.fail_on_regression && cmp.regression_detected) ? EXIT_VIOLATION : EXIT_OK;
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printAuditUsage();
        return EXIT_VIOLATION;
    }

    try {
        AuditCliArgs args = parseArgs(argc, argv);
        if (args.show_help) {
            printAuditUsage();
            return EXIT_OK;
        }
        if (args.show_version) {
            std::cout << "QuantaAlarma Audit CLI version " << QUANTA_VERSION << "\n";
            return EXIT_OK;
        }

        ConfigManager configManager;
        if (!args.config_path.empty() && !configManager.loadFromFile(args.config_path)) {
            return EXIT_ERROR;
        }
        if (!args.profile.empty()) configManager.mutableConfig().profile = args.profile;
        if (!args.rules_dir.empty()) configManager.mutableConfig().rules_dir = args.rules_dir;

        const std::string active_rules_dir = configManager.getConfig().rules_dir;
        AnalysisEngine engine(active_rules_dir);
        RiskScorer scorer(active_rules_dir);
        AlertingSystem alerter(active_rules_dir);
        configManager.applyTo(engine, scorer);

        int threshold = args.has_threshold_override ? args.threshold_override : configManager.getConfig().failure_threshold;
        ArtifactAuditor auditor(engine, scorer, alerter);

        if (args.mode == "check") {
            return runCheckMode(auditor, args, threshold);
        }
        if (args.mode == "compare") {
            return runCompareMode(auditor, args);
        }
        throw std::runtime_error("Expected subcommand 'check <dir>' or 'compare <baseline_dir> <candidate_dir>'");
    } catch (const std::exception& e) {
        std::cerr << "Audit CLI Error: " << e.what() << "\n";
        return EXIT_ERROR;
    }
}
