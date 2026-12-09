#include "analysis/ArtifactAuditor.h"
#include "app/ConfigManager.h"
#include "app/Reporter.h"
#include <iomanip>
#include <sstream>

namespace quanta {

namespace {

void appendViolationsJson(std::ostringstream& ss, const std::vector<ViolationRecord>& records, bool redact) {
    ss << "[";
    for (size_t i = 0; i < records.size(); ++i) {
        const auto& v = records[i];
        ss << "\n    {\n"
           << "      \"relative_path\": \"" << Reporter::escapeJSON(v.relative_path) << "\",\n"
           << "      \"format\": \"" << Reporter::escapeJSON(v.format) << "\",\n"
           << "      \"rule_id\": \"" << Reporter::escapeJSON(v.rule_id) << "\",\n"
           << "      \"rule_name\": \"" << Reporter::escapeJSON(v.rule_name) << "\",\n"
           << "      \"category\": \"" << Reporter::escapeJSON(v.category) << "\",\n"
           << "      \"severity\": " << v.severity << ",\n"
           << "      \"fingerprint\": \"" << Reporter::escapeJSON(v.fingerprint) << "\",\n"
           << "      \"matched_text\": \"" << (redact ? "[REDACTED]" : Reporter::escapeJSON(v.matched_text)) << "\"\n"
           << "    }" << (i + 1 < records.size() ? "," : "");
    }
    ss << (records.empty() ? "]" : "\n  ]");
}

std::string signedInt(int v) {
    return (v > 0 ? "+" : "") + std::to_string(v);
}

} // namespace

std::string ArtifactAuditor::formatAuditText(const DirectoryAuditReport& report, bool redact) {
    std::ostringstream ss;
    ss << "=== QuantaAlarma Static Artifact Directory Audit ===\n"
       << "Directory:        " << report.directory_path << "\n"
       << "Artifacts Scanned: " << report.files_scanned
       << " (json=" << report.json_files_scanned
       << ", xml=" << report.xml_files_scanned
       << ", text=" << report.text_files_scanned << ")\n"
       << "Syntax Invalid:   " << report.syntax_invalid_files << "\n"
       << "Total Violations: " << report.total_violations << "\n"
       << "Risk Score:       mean=" << report.mean_risk_score << "/100, max=" << report.max_risk_score
       << "/100, compliance=" << report.compliance_score << "/100\n";

    if (!report.violations_by_category.empty()) {
        ss << "By Category:      ";
        bool first = true;
        for (const auto& [cat, count] : report.violations_by_category) {
            if (!first) ss << ", ";
            ss << cat << "=" << count;
            first = false;
        }
        ss << "\n";
    }

    ss << "\n--- Artifact Scores ---\n";
    for (const auto& a : report.artifacts) {
        ss << "  [" << std::setw(4) << formatToString(a.format) << "] "
           << "score=" << std::setw(3) << a.risk_score
           << " viol=" << std::setw(2) << a.active_violations
           << " syntax=" << (a.syntax_valid ? "OK  " : "FAIL")
           << " alerts=" << a.alerts_triggered
           << "  " << a.relative_path << "\n";
        for (const auto& f : a.findings) {
            if (f.suppressed) continue;
            ss << "      - [" << f.rule_id << "] " << f.rule_name << " (" << f.category
               << ", sev=" << f.severity << "): "
               << (redact ? "[REDACTED]" : f.matched_text) << "\n";
        }
    }
    return ss.str();
}

std::string ArtifactAuditor::formatAuditJSON(const DirectoryAuditReport& report, bool redact) {
    std::ostringstream ss;
    ss << "{\n"
       << "  \"version\": \"" << QUANTA_VERSION << "\",\n"
       << "  \"directory\": \"" << Reporter::escapeJSON(report.directory_path) << "\",\n"
       << "  \"summary\": {\n"
       << "    \"files_scanned\": " << report.files_scanned << ",\n"
       << "    \"json_files_scanned\": " << report.json_files_scanned << ",\n"
       << "    \"xml_files_scanned\": " << report.xml_files_scanned << ",\n"
       << "    \"text_files_scanned\": " << report.text_files_scanned << ",\n"
       << "    \"syntax_invalid_files\": " << report.syntax_invalid_files << ",\n"
       << "    \"total_violations\": " << report.total_violations << ",\n"
       << "    \"mean_risk_score\": " << report.mean_risk_score << ",\n"
       << "    \"max_risk_score\": " << report.max_risk_score << ",\n"
       << "    \"compliance_score\": " << report.compliance_score << "\n"
       << "  },\n"
       << "  \"artifacts\": [";
    for (size_t i = 0; i < report.artifacts.size(); ++i) {
        const auto& a = report.artifacts[i];
        ss << "\n    {\n"
           << "      \"relative_path\": \"" << Reporter::escapeJSON(a.relative_path) << "\",\n"
           << "      \"format\": \"" << formatToString(a.format) << "\",\n"
           << "      \"syntax_valid\": " << (a.syntax_valid ? "true" : "false") << ",\n"
           << "      \"syntax_error\": \"" << Reporter::escapeJSON(a.syntax_error) << "\",\n"
           << "      \"risk_score\": " << a.risk_score << ",\n"
           << "      \"active_violations\": " << a.active_violations << ",\n"
           << "      \"alerts_triggered\": " << a.alerts_triggered << ",\n"
           << "      \"findings\": [";
        for (size_t fi = 0; fi < a.findings.size(); ++fi) {
            const auto& f = a.findings[fi];
            ss << "\n        {\n"
               << "          \"rule_id\": \"" << Reporter::escapeJSON(f.rule_id) << "\",\n"
               << "          \"rule_name\": \"" << Reporter::escapeJSON(f.rule_name) << "\",\n"
               << "          \"category\": \"" << Reporter::escapeJSON(f.category) << "\",\n"
               << "          \"severity\": " << f.severity << ",\n"
               << "          \"matched_text\": \"" << ((redact || f.suppressed) ? "[REDACTED]" : Reporter::escapeJSON(f.matched_text)) << "\"\n"
               << "        }" << (fi + 1 < a.findings.size() ? "," : "");
        }
        ss << (a.findings.empty() ? "]" : "\n      ]") << "\n    }" << (i + 1 < report.artifacts.size() ? "," : "");
    }
    ss << (report.artifacts.empty() ? "]" : "\n  ]") << "\n}";
    return ss.str();
}

std::string ArtifactAuditor::formatAuditMarkdown(const DirectoryAuditReport& report) {
    std::ostringstream ss;
    ss << "# QuantaAlarma Static Artifact Audit\n\n"
       << "- **Directory:** `" << report.directory_path << "`\n"
       << "- **Artifacts Scanned:** " << report.files_scanned
       << " (`json`: " << report.json_files_scanned
       << ", `xml`: " << report.xml_files_scanned
       << ", `text`: " << report.text_files_scanned << ")\n"
       << "- **Total Violations:** " << report.total_violations
       << " (Syntax Invalid: " << report.syntax_invalid_files << ")\n"
       << "- **Mean / Max Risk Score:** " << report.mean_risk_score << " / " << report.max_risk_score
       << " (Compliance: " << report.compliance_score << "/100)\n\n"
       << "| Artifact | Format | Syntax | Risk Score | Violations | Alerts |\n"
       << "| --- | --- | --- | ---: | ---: | ---: |\n";
    for (const auto& a : report.artifacts) {
        ss << "| `" << a.relative_path << "` | " << formatToString(a.format) << " | "
           << (a.syntax_valid ? "OK" : "FAIL") << " | " << a.risk_score << " | "
           << a.active_violations << " | " << a.alerts_triggered << " |\n";
    }
    return ss.str();
}

std::string ArtifactAuditor::formatAuditCSV(const DirectoryAuditReport& report) {
    std::ostringstream ss;
    ss << "relative_path,format,syntax_valid,risk_score,active_violations,alerts_triggered,syntax_error\n";
    for (const auto& a : report.artifacts) {
        ss << Reporter::escapeCSV(a.relative_path) << "," << formatToString(a.format) << ","
           << (a.syntax_valid ? "true" : "false") << "," << a.risk_score << ","
           << a.active_violations << "," << a.alerts_triggered << ","
           << Reporter::escapeCSV(a.syntax_error) << "\n";
    }
    return ss.str();
}

std::string ArtifactAuditor::formatComparisonText(const DirectoryComparisonReport& report, bool redact) {
    std::ostringstream ss;
    ss << "=== QuantaAlarma Two-Directory Violation Comparison ===\n"
       << "Baseline Dir:     " << report.baseline_dir << " (files=" << report.baseline_report.files_scanned
       << ", violations=" << report.baseline_total_violations << ", mean_risk=" << report.baseline_report.mean_risk_score << ")\n"
       << "Candidate Dir:    " << report.candidate_dir << " (files=" << report.candidate_report.files_scanned
       << ", violations=" << report.candidate_total_violations << ", mean_risk=" << report.candidate_report.mean_risk_score << ")\n"
       << "Violation Delta:  net=" << signedInt(report.net_violation_delta)
       << " (new=" << report.new_violations_count
       << ", resolved=" << report.resolved_violations_count
       << ", persisting=" << report.persisting_violations_count << ")\n"
       << "Risk Delta:       mean=" << signedInt(report.mean_risk_delta)
       << ", max=" << signedInt(report.max_risk_delta)
       << ", regression=" << (report.regression_detected ? "YES" : "NO") << "\n"
       << "File Statuses:    added=" << report.files_added
       << ", removed=" << report.files_removed
       << ", regressed=" << report.files_regressed
       << ", improved=" << report.files_improved
       << ", unchanged=" << report.files_unchanged << "\n";

    ss << "\n--- Per-Artifact Comparison ---\n";
    for (const auto& fd : report.file_deltas) {
        ss << "  [" << std::setw(9) << fd.status << "] [" << std::setw(4) << fd.format << "] "
           << "score " << std::setw(3) << fd.baseline_score << "->" << std::setw(3) << fd.candidate_score
           << " (" << signedInt(fd.score_delta) << ") "
           << "viol " << fd.baseline_violations << "->" << fd.candidate_violations
           << " (+" << fd.new_violations << "/-" << fd.resolved_violations << ")  "
           << fd.relative_path << "\n";
    }

    if (!report.introduced_violations.empty()) {
        ss << "\n--- Newly Introduced Violations (" << report.introduced_violations.size() << ") ---\n";
        for (const auto& v : report.introduced_violations) {
            ss << "  + [" << v.rule_id << "] " << v.relative_path << " (" << v.category << ", sev=" << v.severity
               << "): " << (redact ? "[REDACTED]" : v.matched_text) << "\n";
        }
    }
    if (!report.resolved_violations.empty()) {
        ss << "\n--- Resolved Violations (" << report.resolved_violations.size() << ") ---\n";
        for (const auto& v : report.resolved_violations) {
            ss << "  - [" << v.rule_id << "] " << v.relative_path << " (" << v.category << ", sev=" << v.severity
               << "): " << (redact ? "[REDACTED]" : v.matched_text) << "\n";
        }
    }
    return ss.str();
}

std::string ArtifactAuditor::formatComparisonJSON(const DirectoryComparisonReport& report, bool redact) {
    std::ostringstream ss;
    ss << "{\n"
       << "  \"version\": \"" << QUANTA_VERSION << "\",\n"
       << "  \"baseline_dir\": \"" << Reporter::escapeJSON(report.baseline_dir) << "\",\n"
       << "  \"candidate_dir\": \"" << Reporter::escapeJSON(report.candidate_dir) << "\",\n"
       << "  \"summary\": {\n"
       << "    \"baseline_total_violations\": " << report.baseline_total_violations << ",\n"
       << "    \"candidate_total_violations\": " << report.candidate_total_violations << ",\n"
       << "    \"net_violation_delta\": " << report.net_violation_delta << ",\n"
       << "    \"new_violations_count\": " << report.new_violations_count << ",\n"
       << "    \"resolved_violations_count\": " << report.resolved_violations_count << ",\n"
       << "    \"persisting_violations_count\": " << report.persisting_violations_count << ",\n"
       << "    \"mean_risk_delta\": " << report.mean_risk_delta << ",\n"
       << "    \"max_risk_delta\": " << report.max_risk_delta << ",\n"
       << "    \"regression_detected\": " << (report.regression_detected ? "true" : "false") << "\n"
       << "  },\n"
       << "  \"file_deltas\": [";
    for (size_t i = 0; i < report.file_deltas.size(); ++i) {
        const auto& fd = report.file_deltas[i];
        ss << "\n    {\n"
           << "      \"relative_path\": \"" << Reporter::escapeJSON(fd.relative_path) << "\",\n"
           << "      \"format\": \"" << fd.format << "\",\n"
           << "      \"status\": \"" << fd.status << "\",\n"
           << "      \"baseline_score\": " << fd.baseline_score << ",\n"
           << "      \"candidate_score\": " << fd.candidate_score << ",\n"
           << "      \"score_delta\": " << fd.score_delta << ",\n"
           << "      \"new_violations\": " << fd.new_violations << ",\n"
           << "      \"resolved_violations\": " << fd.resolved_violations << "\n"
           << "    }" << (i + 1 < report.file_deltas.size() ? "," : "");
    }
    ss << (report.file_deltas.empty() ? "]" : "\n  ]") << ",\n"
       << "  \"introduced_violations\": ";
    appendViolationsJson(ss, report.introduced_violations, redact);
    ss << ",\n  \"resolved_violations\": ";
    appendViolationsJson(ss, report.resolved_violations, redact);
    ss << "\n}";
    return ss.str();
}

std::string ArtifactAuditor::formatComparisonMarkdown(const DirectoryComparisonReport& report) {
    std::ostringstream ss;
    ss << "# QuantaAlarma Two-Directory Violation Comparison\n\n"
       << "- **Baseline:** `" << report.baseline_dir << "` (" << report.baseline_total_violations << " violations, mean risk " << report.baseline_report.mean_risk_score << ")\n"
       << "- **Candidate:** `" << report.candidate_dir << "` (" << report.candidate_total_violations << " violations, mean risk " << report.candidate_report.mean_risk_score << ")\n"
       << "- **Delta:** Net " << signedInt(report.net_violation_delta)
       << " | New: " << report.new_violations_count
       << " | Resolved: " << report.resolved_violations_count
       << " | Persisting: " << report.persisting_violations_count
       << " | Regression: **" << (report.regression_detected ? "YES" : "NO") << "**\n\n"
       << "| Artifact | Format | Status | Score | Violations | +New / -Resolved |\n"
       << "| --- | --- | --- | ---: | ---: | ---: |\n";
    for (const auto& fd : report.file_deltas) {
        ss << "| `" << fd.relative_path << "` | " << fd.format << " | " << fd.status << " | "
           << fd.baseline_score << " -> " << fd.candidate_score << " | "
           << fd.baseline_violations << " -> " << fd.candidate_violations << " | +"
           << fd.new_violations << " / -" << fd.resolved_violations << " |\n";
    }
    return ss.str();
}

std::string ArtifactAuditor::formatComparisonCSV(const DirectoryComparisonReport& report) {
    std::ostringstream ss;
    ss << "relative_path,format,status,baseline_score,candidate_score,score_delta,baseline_violations,candidate_violations,new_violations,resolved_violations\n";
    for (const auto& fd : report.file_deltas) {
        ss << Reporter::escapeCSV(fd.relative_path) << "," << fd.format << "," << fd.status << ","
           << fd.baseline_score << "," << fd.candidate_score << "," << fd.score_delta << ","
           << fd.baseline_violations << "," << fd.candidate_violations << ","
           << fd.new_violations << "," << fd.resolved_violations << "\n";
    }
    return ss.str();
}

} // namespace quanta
