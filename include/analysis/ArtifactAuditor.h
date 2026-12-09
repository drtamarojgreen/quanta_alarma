#ifndef ARTIFACT_AUDITOR_H
#define ARTIFACT_AUDITOR_H

#include "alerting/AlertingSystem.h"
#include "analysis/AnalysisEngine.h"
#include "scoring/RiskScorer.h"
#include <map>
#include <string>
#include <vector>

namespace quanta {

enum class ArtifactFormat {
    JSON,
    XML,
    TEXT
};

struct ArtifactAuditOptions {
    int min_severity = 0;
    std::string filter_category;
    std::string filter_format; // "", "json", "xml", "text"
};

struct ArtifactAuditResult {
    std::string relative_path;
    ArtifactFormat format = ArtifactFormat::TEXT;
    bool syntax_valid = true;
    std::string syntax_error;
    int risk_score = 0;
    int active_violations = 0;
    int alerts_triggered = 0;
    int max_alert_priority = 0;
    ScoreBreakdown score_breakdown;
    std::vector<Finding> findings;
};

struct DirectoryAuditReport {
    std::string directory_path;
    int files_scanned = 0;
    int json_files_scanned = 0;
    int xml_files_scanned = 0;
    int text_files_scanned = 0;
    int syntax_invalid_files = 0;
    int total_violations = 0;
    int mean_risk_score = 0;
    int max_risk_score = 0;
    int compliance_score = MAX_RISK_SCORE;
    std::map<std::string, int> violations_by_format;
    std::map<std::string, int> violations_by_category;
    std::vector<ArtifactAuditResult> artifacts;
};

struct ViolationRecord {
    std::string relative_path;
    std::string format;
    std::string rule_id;
    std::string rule_name;
    std::string category;
    int severity = 0;
    std::string fingerprint;
    std::string matched_text;
};

struct FileComparisonDelta {
    std::string relative_path;
    std::string format;
    std::string status; // ADDED, REMOVED, REGRESSED, IMPROVED, UNCHANGED
    int baseline_score = 0;
    int candidate_score = 0;
    int score_delta = 0;
    int baseline_violations = 0;
    int candidate_violations = 0;
    int new_violations = 0;
    int resolved_violations = 0;
};

struct DirectoryComparisonReport {
    std::string baseline_dir;
    std::string candidate_dir;
    DirectoryAuditReport baseline_report;
    DirectoryAuditReport candidate_report;

    int baseline_total_violations = 0;
    int candidate_total_violations = 0;
    int net_violation_delta = 0;
    int new_violations_count = 0;
    int resolved_violations_count = 0;
    int persisting_violations_count = 0;
    int mean_risk_delta = 0;
    int max_risk_delta = 0;
    int files_added = 0;
    int files_removed = 0;
    int files_regressed = 0;
    int files_improved = 0;
    int files_unchanged = 0;
    bool regression_detected = false;

    std::map<std::string, int> category_deltas;
    std::map<std::string, int> format_deltas;
    std::vector<FileComparisonDelta> file_deltas;
    std::vector<ViolationRecord> introduced_violations;
    std::vector<ViolationRecord> resolved_violations;
};

class ArtifactAuditor {
public:
    ArtifactAuditor(AnalysisEngine& engine, RiskScorer& scorer, AlertingSystem& alerter);

    static std::string formatToString(ArtifactFormat format);
    static bool classifyExtension(const std::string& ext_lower, ArtifactFormat& out_format);
    static bool validateJsonSyntax(const std::string& content, std::string& error_out);

    ArtifactAuditResult auditFile(
        const std::string& full_path,
        const std::string& relative_path,
        ArtifactFormat format,
        const ArtifactAuditOptions& options = ArtifactAuditOptions{}) const;

    DirectoryAuditReport auditDirectory(
        const std::string& dir_path,
        const ArtifactAuditOptions& options = ArtifactAuditOptions{}) const;

    DirectoryComparisonReport compareDirectories(
        const std::string& baseline_dir,
        const std::string& candidate_dir,
        const ArtifactAuditOptions& options = ArtifactAuditOptions{}) const;

    static std::string formatAuditText(const DirectoryAuditReport& report, bool redact = false);
    static std::string formatAuditJSON(const DirectoryAuditReport& report, bool redact = false);
    static std::string formatAuditMarkdown(const DirectoryAuditReport& report);
    static std::string formatAuditCSV(const DirectoryAuditReport& report);

    static std::string formatComparisonText(const DirectoryComparisonReport& report, bool redact = false);
    static std::string formatComparisonJSON(const DirectoryComparisonReport& report, bool redact = false);
    static std::string formatComparisonMarkdown(const DirectoryComparisonReport& report);
    static std::string formatComparisonCSV(const DirectoryComparisonReport& report);

private:
    AnalysisEngine& engine_;
    RiskScorer& scorer_;
    AlertingSystem& alerter_;

    static std::string readFileBytes(const std::string& full_path);
    static Finding makeStructuralFinding(
        const std::string& rule_id,
        const std::string& rule_name,
        const std::string& detail,
        const std::string& relative_path);
    static std::vector<ViolationRecord> collectActiveViolations(const DirectoryAuditReport& report);
};

} // namespace quanta

#endif // ARTIFACT_AUDITOR_H
