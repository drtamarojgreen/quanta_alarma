#include "analysis/XmlRuleLoader.h"
#include "cpp/util/sdd_card.h"

#include <cmath>
#include <string>

SDD_CARD(xml_rule_registry_verification) {
    const std::string rules_dir = ctx.repoPath(ctx.given("RulesDir"));
    quanta::RuleBundle bundle = quanta::XmlRuleLoader::loadDirectory(rules_dir);

    int total_rules = static_cast<int>(
        bundle.detection_rules.size() + bundle.revision_rules.size() +
        bundle.alert_rules.size() + bundle.scoring_rules.size());
    int complete_rules = 0;

    for (const auto& r : bundle.detection_rules) {
        if (!r.name.empty() && !r.owner.empty() && !r.rationale.empty() && !r.remediation.empty() && !r.changelog.empty()) {
            complete_rules++;
        }
    }
    for (const auto& r : bundle.revision_rules) {
        if (!r.name.empty() && !r.owner.empty() && !r.rationale.empty() && !r.advisory_note.empty()) {
            complete_rules++;
        }
    }
    for (const auto& r : bundle.alert_rules) {
        if (!r.name.empty() && !r.owner.empty() && !r.rationale.empty() && !r.message_template.empty()) {
            complete_rules++;
        }
    }
    for (const auto& r : bundle.scoring_rules) {
        if (!r.name.empty() && !r.owner.empty() && !r.rationale.empty() && !r.target_category.empty()) {
            complete_rules++;
        }
    }

    int completeness_percent = (total_rules > 0)
        ? static_cast<int>(std::round((static_cast<double>(complete_rules) / total_rules) * 100.0))
        : 0;

    ctx.actual("DetectionRulesLoaded", bundle.detection_rules.size());
    ctx.actual("RevisionRulesLoaded", bundle.revision_rules.size());
    ctx.actual("AlertRulesLoaded", bundle.alert_rules.size());
    ctx.actual("ScoringRulesLoaded", bundle.scoring_rules.size());
    ctx.actual("ProfilesLoaded", bundle.profiles.size());
    ctx.actual("MetadataCompletenessPercent", completeness_percent);
    ctx.actual("CalibrationConfigured", bundle.calibration.configured);
}
