#include "analysis/AnalysisEngine.h"
#include "analysis/ResponseReviser.h"
#include "cpp/util/sdd_card.h"
#include "scoring/RiskScorer.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

SDD_CARD(response_revision_verification) {
    const std::string rules_dir = ctx.repoPath(ctx.given("RulesDir"));
    const std::vector<std::string> risky_payloads = ctx.givenIndexed("Payload_");

    quanta::AnalysisEngine engine(rules_dir);
    quanta::ResponseReviser reviser(rules_dir);
    quanta::RiskScorer scorer(rules_dir);

    int total_revisions_applied = 0;
    int sum_reduction_percent = 0;

    for (const auto& payload : risky_payloads) {
        auto pre_findings = engine.analyze(payload);
        int pre_risk = scorer.calculateRisk(pre_findings);
        quanta::RevisionResult rev = reviser.revise(payload, pre_findings);
        total_revisions_applied += static_cast<int>(rev.applied_revisions.size());

        auto post_findings = engine.analyze(rev.revised_text);
        int post_risk = scorer.calculateRisk(post_findings);

        int reduction = (pre_risk > 0)
            ? static_cast<int>(std::round((static_cast<double>(pre_risk - post_risk) / pre_risk) * 100.0))
            : 0;
        sum_reduction_percent += std::max(0, std::min(100, reduction));
    }

    int mean_reduction_percent = static_cast<int>(
        std::round(static_cast<double>(sum_reduction_percent) / static_cast<double>(risky_payloads.size())));

    ctx.actual("RevisionRulesAppliedCount", total_revisions_applied);
    ctx.actual("RevisionRiskReductionPercent", mean_reduction_percent);
}
