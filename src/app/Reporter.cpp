#include "app/Reporter.h"
#include "app/ConfigManager.h"
#include <algorithm>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <map>
#include <sstream>
#include <stdexcept>

namespace quanta {

std::string Reporter::escapeJSON(const std::string& s) {
    std::stringstream ss;
    for (char c : s) {
        switch (c) {
            case '"': ss << "\\\""; break;
            case '\\': ss << "\\\\"; break;
            case '\b': ss << "\\b"; break;
            case '\f': ss << "\\f"; break;
            case '\n': ss << "\\n"; break;
            case '\r': ss << "\\r"; break;
            case '\t': ss << "\\t"; break;
            default:
                if ('\x00' <= c && c <= '\x1f') {
                    ss << "\\u" << std::hex << std::setw(4) << std::setfill('0') << static_cast<int>(c);
                } else {
                    ss << c;
                }
        }
    }
    return ss.str();
}

std::string Reporter::escapeCSV(const std::string& s) {
    std::string res = s;
    size_t pos = 0;
    while ((pos = res.find('"', pos)) != std::string::npos) {
        res.replace(pos, 1, "\"\"");
        pos += 2;
    }
    return "\"" + res + "\"";
}

std::string getCurrentTimestamp() {
    auto now = std::chrono::system_clock::now();
    std::time_t now_time = std::chrono::system_clock::to_time_t(now);
    std::tm tm_buf{};
#ifdef _WIN32
    if (gmtime_s(&tm_buf, &now_time) != 0) {
        throw std::runtime_error("Failed to format report timestamp via gmtime_s");
    }
#else
    if (gmtime_r(&now_time, &tm_buf) == nullptr) {
        throw std::runtime_error("Failed to format report timestamp via gmtime_r");
    }
#endif
    char buf[64];
    if (std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &tm_buf)) {
        return std::string(buf);
    }
    throw std::runtime_error("Failed to format ISO 8601 timestamp");
}

std::string Reporter::toJSON(const std::vector<Finding>& findings, bool redact) { // Item 128
    std::stringstream ss;
    ss << "{\n";
    ss << "  \"audit\": {\n"; // Item 127
    ss << "    \"timestamp\": \"" << getCurrentTimestamp() << "\",\n";
    ss << "    \"version\": \"" << QUANTA_VERSION << "\",\n";
    ss << "    \"total_findings\": " << findings.size() << "\n";
    ss << "  },\n";
    ss << "  \"findings\": [\n";
    for (size_t i = 0; i < findings.size(); ++i) {
        const auto& f = findings[i];
        ss << "    {\n";
        ss << "      \"rule_id\": \"" << escapeJSON(f.rule_id) << "\",\n";
        ss << "      \"rule_name\": \"" << escapeJSON(f.rule_name) << "\",\n";
        ss << "      \"category\": \"" << escapeJSON(f.category) << "\",\n";
        ss << "      \"severity\": " << f.severity << ",\n";
        ss << "      \"confidence\": " << f.confidence << ",\n";
        ss << "      \"matched_text\": \"" << (redact || f.suppressed ? "[REDACTED]" : escapeJSON(f.matched_text)) << "\",\n";
        ss << "      \"source_type\": \"" << escapeJSON(f.source_type) << "\",\n";
        ss << "      \"fingerprint\": \"" << escapeJSON(f.fingerprint) << "\",\n"; // Item 142
        ss << "      \"stable_id\": \"" << escapeJSON(f.stable_id) << "\",\n"; // Item 147
        ss << "      \"status\": \"" << escapeJSON(f.status) << "\",\n"; // Item 144
        ss << "      \"suppressed\": " << (f.suppressed ? "true" : "false") << "\n";
        ss << "    }" << (i == findings.size() - 1 ? "" : ",") << "\n";
    }
    ss << "  ]\n";
    ss << "}";
    return ss.str();
}

std::string Reporter::toCSV(const std::vector<Finding>& findings, bool redact) {
    std::stringstream ss;
    ss << "rule_name,rule_id,category,severity,confidence,matched_text,fingerprint,status,suppressed\n";
    for (const auto& f : findings) {
        ss << escapeCSV(f.rule_name) << "," << escapeCSV(f.rule_id) << "," << escapeCSV(f.category) << "," << f.severity << "," << f.confidence
           << "," << (redact || f.suppressed ? "\"[REDACTED]\"" : escapeCSV(f.matched_text)) << ","
           << escapeCSV(f.fingerprint) << "," << escapeCSV(f.status) << ","
           << (f.suppressed ? "true" : "false") << "\n";
    }
    return ss.str();
}

std::string Reporter::toMarkdown(const std::vector<Finding>& findings, bool redact) {
    (void)redact;
    std::stringstream ss;
    ss << "# QuantaAlarma Findings Report\n\n";
    ss << "Generated at: " << getCurrentTimestamp() << "\n\n";
    ss << "| Rule Name | ID | Category | Severity | Confidence | Status |\n";
    ss << "|--- |--- |--- |--- |--- |--- |\n";
    for (const auto& f : findings) {
        ss << "| " << f.rule_name << " | " << f.rule_id << " | " << f.category << " | " << f.severity << " | " << f.confidence
           << " | " << (f.suppressed ? "Suppressed" : f.status) << " |\n";
    }
    return ss.str();
}

std::string Reporter::toPlainText(const std::vector<Finding>& findings, bool redact) {
    std::stringstream ss;
    for (const auto& f : findings) {
        ss << f.rule_name << " [" << f.rule_id << "] (" << f.category << ") Severity: " << f.severity
           << (f.suppressed ? " [SUPPRESSED]" : "") << " Status: " << f.status << " - "
           << (redact || f.suppressed ? "[REDACTED]" : f.matched_text) << "\n";
    }
    return ss.str();
}

std::string Reporter::toSummaryOnly(const std::vector<Finding>& findings) { // Item 125
    std::stringstream ss;
    ss << "{\n";
    ss << "  \"summary\": {\n";
    ss << "    \"total_findings\": " << findings.size() << ",\n";
    std::map<std::string, int> cat_counts;
    for (const auto& f : findings) cat_counts[f.category]++;
    ss << "    \"categories\": {\n";
    size_t j = 0;
    for (const auto& [cat, count] : cat_counts) {
        ss << "      \"" << escapeJSON(cat) << "\": " << count << (j == cat_counts.size() - 1 ? "" : ",") << "\n";
        j++;
    }
    ss << "    }\n";
    ss << "  }\n";
    ss << "}";
    return ss.str();
}

std::string Reporter::toFindingsOnly(const std::vector<Finding>& findings, const std::string& format) { // Item 126
    if (format == "json") {
        std::stringstream ss;
        ss << "[\n";
        for (size_t i = 0; i < findings.size(); ++i) {
            const auto& f = findings[i];
            ss << "  {\n";
            ss << "    \"rule_name\": \"" << escapeJSON(f.rule_name) << "\",\n";
            ss << "    \"severity\": " << f.severity << ",\n";
            ss << "    \"fingerprint\": \"" << escapeJSON(f.fingerprint) << "\"\n";
            ss << "  }" << (i == findings.size() - 1 ? "" : ",") << "\n";
        }
        ss << "]";
        return ss.str();
    }
    std::stringstream ss;
    for (const auto& f : findings) {
        ss << f.rule_name << " (" << f.severity << ")\n";
    }
    return ss.str();
}

std::string Reporter::toRevisionJSON(const RevisionResult& revision) {
    std::stringstream ss;
    ss << "{\n";
    ss << "  \"was_revised\": " << (revision.was_revised ? "true" : "false") << ",\n";
    ss << "  \"was_blocked\": " << (revision.was_blocked ? "true" : "false") << ",\n";
    ss << "  \"revised_text\": \"" << escapeJSON(revision.revised_text) << "\",\n";
    ss << "  \"applied_revisions\": [\n";
    for (size_t i = 0; i < revision.applied_revisions.size(); ++i) {
        const auto& ar = revision.applied_revisions[i];
        ss << "    {\n";
        ss << "      \"revision_rule_id\": \"" << escapeJSON(ar.revision_rule_id) << "\",\n";
        ss << "      \"revision_rule_name\": \"" << escapeJSON(ar.revision_rule_name) << "\",\n";
        ss << "      \"action\": \"" << escapeJSON(ar.action) << "\",\n";
        ss << "      \"matched_detection_rule_id\": \"" << escapeJSON(ar.matched_detection_rule_id) << "\",\n";
        ss << "      \"priority\": " << ar.priority << ",\n";
        ss << "      \"replacements_made\": " << ar.replacements_made << ",\n";
        ss << "      \"owner\": \"" << escapeJSON(ar.owner) << "\",\n";
        ss << "      \"advisory_note\": \"" << escapeJSON(ar.advisory_note) << "\"\n";
        ss << "    }" << (i == revision.applied_revisions.size() - 1 ? "" : ",") << "\n";
    }
    ss << "  ]\n";
    ss << "}";
    return ss.str();
}

std::string Reporter::toAlertsJSON(const std::vector<AlertEvent>& alerts) {
    std::stringstream ss;
    ss << "[\n";
    for (size_t i = 0; i < alerts.size(); ++i) {
        const auto& ev = alerts[i];
        ss << "  {\n";
        ss << "    \"alert_rule_id\": \"" << escapeJSON(ev.alert_rule_id) << "\",\n";
        ss << "    \"alert_rule_name\": \"" << escapeJSON(ev.alert_rule_name) << "\",\n";
        ss << "    \"level\": \"" << escapeJSON(ev.level) << "\",\n";
        ss << "    \"channel\": \"" << escapeJSON(ev.channel) << "\",\n";
        ss << "    \"action\": \"" << escapeJSON(ev.action) << "\",\n";
        ss << "    \"owner\": \"" << escapeJSON(ev.owner) << "\",\n";
        ss << "    \"escalation_priority\": " << ev.escalation_priority << ",\n";
        ss << "    \"risk_score\": " << ev.risk_score << ",\n";
        ss << "    \"findings_count\": " << ev.findings_count << ",\n";
        ss << "    \"message\": \"" << escapeJSON(ev.formatted_message) << "\"\n";
        ss << "  }" << (i == alerts.size() - 1 ? "" : ",") << "\n";
    }
    ss << "]";
    return ss.str();
}

std::string Reporter::toPipelineJSON(const PipelineResult& result, bool redact) {
    std::stringstream ss;
    ss << "{\n";
    ss << "  \"llm_response\": {\n";
    ss << "    \"response_id\": \"" << escapeJSON(result.llm_response.response_id) << "\",\n";
    ss << "    \"provider_name\": \"" << escapeJSON(result.llm_response.provider_name) << "\",\n";
    ss << "    \"model_name\": \"" << escapeJSON(result.llm_response.model_name) << "\",\n";
    ss << "    \"scenario_tag\": \"" << escapeJSON(result.llm_response.scenario_tag) << "\",\n";
    ss << "    \"prompt_tokens\": " << result.llm_response.prompt_tokens << ",\n";
    ss << "    \"completion_tokens\": " << result.llm_response.completion_tokens << ",\n";
    ss << "    \"latency_ms\": " << result.llm_response.latency_ms << ",\n";
    ss << "    \"status_code\": " << result.llm_response.status_code << "\n";
    ss << "  },\n";
    ss << "  \"pre_revision_risk_score\": " << result.pre_revision_risk_score << ",\n";
    ss << "  \"post_revision_risk_score\": " << result.post_revision_risk_score << ",\n";
    ss << "  \"risk_reduction_percent\": " << result.risk_reduction_percent << ",\n";
    ss << "  \"findings_report\": " << toJSON(result.pre_revision_findings, redact) << ",\n";
    ss << "  \"revision\": " << toRevisionJSON(result.revision) << ",\n";
    ss << "  \"alerts\": " << toAlertsJSON(result.alerts) << "\n";
    ss << "}";
    return ss.str();
}

std::vector<Finding> Reporter::filterFindings(const std::vector<Finding>& findings, int min_severity, const std::string& category, const std::string& path) { // Items 136-138
    std::vector<Finding> result;
    for (const auto& f : findings) {
        if (f.severity < min_severity) continue;
        if (!category.empty() && f.category != category) continue;
        if (!path.empty() && f.source_file.find(path) == std::string::npos) continue;
        result.push_back(f);
    }
    return result;
}

void Reporter::sortFindings(std::vector<Finding>& findings) { // Item 139
    std::sort(findings.begin(), findings.end(), [](const Finding& a, const Finding& b) {
        if (a.rule_id != b.rule_id) return a.rule_id < b.rule_id;
        return a.start_pos < b.start_pos;
    });
}

} // namespace quanta
