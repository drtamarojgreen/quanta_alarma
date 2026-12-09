#ifndef XML_RULE_LOADER_H
#define XML_RULE_LOADER_H

#include "alerting/AlertingSystem.h"
#include "analysis/AnalysisEngine.h"
#include "analysis/ResponseReviser.h"
#include "scoring/RiskScorer.h"
#include <map>
#include <string>
#include <vector>

namespace quanta {

struct PolicyProfile {
    std::string name;
    std::string description;
    int failure_threshold = MAX_RISK_SCORE;
    bool quiet_mode = false;
    bool verbose_mode = false;
    std::map<std::string, double> category_weights;
    std::map<std::string, int> rule_severity_overrides;
    std::string source_xml;
};

struct RuleBundle {
    std::vector<Rule> detection_rules;
    std::vector<RevisionRule> revision_rules;
    std::vector<AlertRule> alert_rules;
    std::vector<ScoringRule> scoring_rules;
    std::vector<PolicyProfile> profiles;
    ConfidenceCalibration calibration;
    std::vector<std::string> loaded_files;
    std::string checksum;
};

class XmlRuleLoader {
public:
    static std::vector<Rule> loadDetectionRules(const std::string& xml_path);
    static ConfidenceCalibration loadConfidenceCalibration(const std::string& xml_path);
    static std::vector<RevisionRule> loadRevisionRules(const std::string& xml_path);
    static std::vector<AlertRule> loadAlertRules(const std::string& xml_path);
    static std::vector<ScoringRule> loadScoringRules(const std::string& xml_path);
    static std::vector<PolicyProfile> loadProfiles(const std::string& xml_path);
    static void saveScoringRules(const std::string& xml_path, const std::vector<ScoringRule>& rules);
    static RuleBundle loadDirectory(const std::string& dir_path);
    static std::string computeBundleChecksum(const RuleBundle& bundle);
    static std::string escapeXml(const std::string& raw);

private:
    static int parseStrictInt(const std::string& value, const std::string& field_name, int min_val, int max_val, const std::string& context);
    static double parseStrictDouble(const std::string& value, const std::string& field_name, double min_val, double max_val, const std::string& context);
    static bool parseStrictBool(const std::string& value, const std::string& field_name, const std::string& context);
    static void validateRegex(const std::string& pattern, const std::string& rule_id, const std::string& source_path);
};

} // namespace quanta

#endif // XML_RULE_LOADER_H
