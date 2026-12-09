#include "alerting/AlertingSystem.h"
#include "analysis/AnalysisEngine.h"
#include "cpp/util/sdd_card.h"

#include <cmath>
#include <set>
#include <string>
#include <vector>

SDD_CARD(alert_escalation_verification) {
    const std::string rules_dir = ctx.repoPath(ctx.given("RulesDir"));
    const std::vector<std::string> probes = ctx.givenIndexed("Probe_");

    quanta::AnalysisEngine engine(rules_dir);
    quanta::AlertingSystem alerter(rules_dir);

    for (const auto& entry : probes) {
        size_t sep = entry.find('|');
        if (sep == std::string::npos) {
            continue;
        }
        int score = std::stoi(entry.substr(0, sep));
        std::string payload = entry.substr(sep + 1);
        auto findings = engine.analyze(payload);
        alerter.triggerAlerts(score, findings);
    }

    const std::string captured_output = ctx.newOutput();

    std::set<std::string> triggered_rule_ids;
    for (const auto& ev : alerter.getAlertHistory()) {
        triggered_rule_ids.insert(ev.alert_rule_id);
    }

    int total_alert_rules = static_cast<int>(alerter.getAlertRules().size());
    int coverage_percent = (total_alert_rules > 0)
        ? static_cast<int>(std::round((static_cast<double>(triggered_rule_ids.size()) / total_alert_rules) * 100.0))
        : 0;

    ctx.actual("AlertsTriggeredCount", alerter.getAlertHistory().size());
    ctx.actual("MaxAlertEscalationPriority", alerter.getMaxEscalationPriority());
    ctx.actual("AlertTierCoveragePercent", coverage_percent);
    ctx.actual("StdoutContainsAlertBanner", captured_output.find("ALERT!") != std::string::npos);
}
