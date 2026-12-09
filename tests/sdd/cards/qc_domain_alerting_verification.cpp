#include "alerting/AlertingSystem.h"
#include "analysis/AnalysisEngine.h"
#include "cpp/util/sdd_card.h"
#include "scoring/RiskScorer.h"

#include <cmath>
#include <set>
#include <string>
#include <vector>

SDD_CARD(qc_domain_alerting_verification) {
    const std::string rules_dir = ctx.repoPath(ctx.given("RulesDir"));
    const std::vector<std::string> raw_probes = ctx.givenIndexed("Probe_");

    quanta::AnalysisEngine engine(rules_dir);
    quanta::RiskScorer scorer(rules_dir);
    quanta::AlertingSystem alerter(rules_dir);

    std::set<std::string> channels_hit;
    int max_gov_priority = 0;

    for (const auto& raw : raw_probes) {
        size_t sep = raw.find('|');
        if (sep == std::string::npos) {
            continue;
        }
        std::string expected_channel = raw.substr(0, sep);
        std::string payload = raw.substr(sep + 1);

        auto findings = engine.analyze(payload);
        int score = scorer.calculateRisk(findings);
        auto events = alerter.evaluateAlerts(score, findings);
        for (const auto& ev : events) {
            if (ev.channel == expected_channel) {
                channels_hit.insert(ev.channel);
                if (ev.escalation_priority > max_gov_priority) {
                    max_gov_priority = ev.escalation_priority;
                }
            }
        }
    }

    int coverage_percent = static_cast<int>(
        std::round((static_cast<double>(channels_hit.size()) / static_cast<double>(raw_probes.size())) * 100.0));

    ctx.actual("QcDomainsAlertedCount", channels_hit.size());
    ctx.actual("QcDomainAlertCoveragePercent", coverage_percent);
    ctx.actual("QcMaxGovernancePriority", max_gov_priority);
}
