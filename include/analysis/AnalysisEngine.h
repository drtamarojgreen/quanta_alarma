#ifndef ANALYSIS_ENGINE_H
#define ANALYSIS_ENGINE_H

#include <chrono>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace quanta {

constexpr const char* DEFAULT_RULES_DIR = "data";
constexpr int PERCENT_MAX = 100;
constexpr double PERCENT_SCALE = 100.0;

struct ConfidenceCalibration {
    bool configured = false;
    double max_length_boost = 0.0;
    double length_divisor = 1.0;
    size_t early_window_chars = 0;
    double early_position_boost = 0.0;
};

struct Finding {
    std::string rule_id;
    std::string rule_name; // Human-readable name
    std::string category;
    int severity; // 1-10
    double confidence; // 0.0-1.0
    std::string rationale;
    std::string remediation;
    std::string matched_text;
    size_t start_pos;
    size_t end_pos;
    bool suppressed = false;
    std::string suppression_reason;
    std::string suppression_expiration; // Item 16
    std::string fingerprint;
    std::string source_file; // Item 146
    std::string source_type = "rule"; // Item 146

    // Item 143
    std::string first_seen;

    std::string status = "new"; // Item 144
    std::string evidence; // Item 145
    std::string stable_id; // Item 147
};

struct Rule {
    std::string id;
    std::string name; // Human-readable name
    std::string category;
    std::string pattern;
    int default_severity;
    double base_confidence; // Item 2: Robust statistical basis
    std::string rationale;
    std::string remediation;
    std::string owner; // Item 6: Team/Person responsible
    bool deprecated; // Item 7: Structural exclusion
    std::string false_positives; // Item 10: Triage guidance
    std::string false_negatives; // Item 11: Detection gap documentation
    std::vector<std::string> changelog; // Item 8: Lifecycle history
    std::string source_xml; // Dynamic XML source file
};

class AnalysisEngine {
public:
    explicit AnalysisEngine(const std::string& rules_dir = DEFAULT_RULES_DIR);
    std::vector<Finding> analyze(const std::string& text, const std::string& source_name = "stdin");

    void loadRulesFromDirectory(const std::string& rules_dir);
    void loadRulesFromXml(const std::string& xml_path);
    void reloadRulesFromDirectory(const std::string& rules_dir);
    void clearRules();

    void addRule(const Rule& rule);
    void suppressFinding(const std::string& fingerprint, const std::string& reason);
    void setRuleSeverityOverride(const std::string& rule_id, int severity); // Item 1
    bool isRuleEnabled(const std::string& rule_id) const;
    void setRuleEnabled(const std::string& rule_id, bool enabled);
    void toggleRuleEnabled(const std::string& rule_id);
    int getEnabledRuleCount() const;

    const std::vector<Rule>& getRules() const { return rules; }
    const std::vector<std::string>& getLoadedXmlFiles() const { return loaded_xml_files; }
    const ConfidenceCalibration& getCalibration() const { return calibration_; }

private:
    std::vector<Rule> rules;
    std::vector<std::string> loaded_xml_files;
    ConfidenceCalibration calibration_;
    std::set<std::string> disabled_rules;
    std::map<std::string, std::string> suppressions; // fingerprint -> reason
    std::map<std::string, int> severity_overrides; // Item 1

    std::string generateFingerprint(const Finding& f);

    // Item 14: Inline suppression
    void processInlineSuppressions(const std::string& text, std::vector<Finding>& findings);

    // Item 19: Near-duplicate normalization
    std::string normalize(const std::string& s);
};

} // namespace quanta

#endif // ANALYSIS_ENGINE_H
