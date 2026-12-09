#ifndef ALERTING_SYSTEM_H
#define ALERTING_SYSTEM_H

#include "analysis/AnalysisEngine.h"
#include <string>
#include <vector>

namespace quanta {

constexpr int ALERT_DEFAULT_MAX_RISK = 100;

struct AlertRule {
    std::string id;
    std::string name;
    std::string level;               // LOW, MEDIUM, HIGH, CRITICAL
    int min_risk_score = 0;          // 0-100
    int max_risk_score = ALERT_DEFAULT_MAX_RISK; // 0-100
    std::string trigger_category;    // specific category or "any"
    std::string channel;             // console, security_ops, audit_log
    int escalation_priority = 0;     // 0-100
    bool enabled = true;
    std::string message_template;
    std::string action;
    std::string owner;
    std::string rationale;
    std::string source_xml;
};

struct AlertEvent {
    std::string alert_rule_id;
    std::string alert_rule_name;
    std::string level;
    std::string channel;
    std::string action;
    std::string owner;
    int escalation_priority = 0;
    int risk_score = 0;
    size_t findings_count = 0;
    std::string formatted_message;
};

class AlertingSystem {
public:
    explicit AlertingSystem(const std::string& rules_dir = DEFAULT_RULES_DIR);

    void loadFromDirectory(const std::string& rules_dir);
    void loadFromXml(const std::string& xml_path);
    void reloadFromDirectory(const std::string& rules_dir);
    void addAlertRule(const AlertRule& rule);
    void clearRules();
    void clearHistory();
    void toggleRuleEnabled(const std::string& id);
    void setRuleEnabled(const std::string& id, bool enabled);
    int getEnabledRuleCount() const;

    std::vector<AlertEvent> evaluateAlerts(int riskScore, const std::vector<Finding>& findings) const;
    std::vector<AlertEvent> triggerAlerts(int riskScore, const std::vector<Finding>& findings);
    void triggerAlert(int riskScore);

    const std::vector<AlertRule>& getAlertRules() const { return alert_rules_; }
    const std::vector<AlertEvent>& getAlertHistory() const { return alert_history_; }
    std::vector<AlertEvent> getAlertsByChannel(const std::string& channel) const;
    const std::vector<std::string>& getLoadedXmlFiles() const { return loaded_xml_files_; }
    int getMaxEscalationPriority() const;

private:
    std::vector<AlertRule> alert_rules_;
    std::vector<AlertEvent> alert_history_;
    std::vector<std::string> loaded_xml_files_;

    static std::string formatMessage(const std::string& tmpl, int riskScore, const std::vector<Finding>& findings);
    static bool ruleMatches(const AlertRule& rule, int riskScore, const std::vector<Finding>& findings);
};

} // namespace quanta

#endif // ALERTING_SYSTEM_H
