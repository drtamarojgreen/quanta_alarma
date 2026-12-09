#ifndef RISK_SCORER_H
#define RISK_SCORER_H

#include "analysis/AnalysisEngine.h"
#include <map>
#include <string>
#include <vector>

namespace quanta {

constexpr int MIN_SEVERITY = 1;
constexpr int MAX_SEVERITY = 10;
constexpr int MIN_RISK_SCORE = 0;
constexpr int MAX_RISK_SCORE = 100;
constexpr double MIN_SCORING_WEIGHT = 0.1;
constexpr double MAX_SCORING_WEIGHT = 5.0;
constexpr double MAX_CATEGORY_WEIGHT = 10.0;
constexpr int MIN_SCORING_BONUS = -20;
constexpr int MAX_SCORING_BONUS = 50;
constexpr double RISK_SCORE_SCALE = 100.0;
constexpr double WEIGHT_PRECISION_SCALE = 100.0;

struct ScoringRule {
    std::string id;
    std::string name;
    std::string target_category;  // category name or "any"
    std::string target_rule_id;   // detection rule ID or "any"
    double weight = 1.0;          // multiplier [0.1 .. 5.0]
    int bonus_points = 0;         // additive score delta [-20 .. 50]
    int min_severity = 1;         // minimum finding severity [1 .. 10]
    bool enabled = true;
    std::string owner;
    std::string rationale;
    std::string source_xml;
};

struct FindingScoreContribution {
    std::string rule_id;
    std::string rule_name;
    std::string category;
    int severity = 0;
    double confidence = 0.0;
    double effective_weight = 1.0;
    double weighted_points = 0.0;
    std::vector<std::string> applied_scoring_rule_ids;
};

struct ScoreBreakdown {
    int final_score = 0;
    double normalized_base_score = 0.0;
    int total_bonus_points = 0;
    int active_findings = 0;
    std::map<std::string, double> category_weighted_points;
    std::vector<std::string> applied_scoring_rule_ids;
    std::vector<FindingScoreContribution> contributions;
};

class RiskScorer {
public:
    explicit RiskScorer(const std::string& rules_dir = DEFAULT_RULES_DIR);

    void loadFromDirectory(const std::string& rules_dir);
    void loadFromXml(const std::string& xml_path);
    void reloadFromDirectory(const std::string& rules_dir);
    void saveScoringRulesToXml(const std::string& xml_path) const;

    int calculateRisk(const std::vector<Finding>& findings) const;
    ScoreBreakdown evaluateWithBreakdown(const std::vector<Finding>& findings) const;

    // Legacy / profile category weight tuning
    void setSeverityWeight(const std::string& category, double weight);
    const std::map<std::string, double>& getCategoryWeights() const { return category_weights; }

    // Dynamic ScoringRule review, change, edit, add, and toggle
    const std::vector<ScoringRule>& getScoringRules() const { return scoring_rules_; }
    const ScoringRule& getScoringRule(const std::string& id) const;
    void addScoringRule(const ScoringRule& rule);
    void updateScoringRule(const std::string& id, const ScoringRule& updated);
    void replaceScoringRules(const std::vector<ScoringRule>& rules);
    void adjustScoringRuleWeight(const std::string& id, double delta);
    void adjustScoringRuleBonus(const std::string& id, int delta);
    void toggleScoringRuleEnabled(const std::string& id);
    void setScoringRuleEnabled(const std::string& id, bool enabled);
    const std::vector<std::string>& getLoadedXmlFiles() const { return loaded_xml_files_; }

private:
    std::map<std::string, double> category_weights;
    std::vector<ScoringRule> scoring_rules_;
    std::vector<std::string> loaded_xml_files_;

    static void validateScoringRule(const ScoringRule& rule);
    static bool ruleMatchesFinding(const ScoringRule& srule, const Finding& finding);
    ScoringRule& findMutableScoringRule(const std::string& id);
};

} // namespace quanta

#endif // RISK_SCORER_H
