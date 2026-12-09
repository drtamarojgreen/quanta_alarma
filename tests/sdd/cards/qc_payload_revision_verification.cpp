#include "alerting/AlertingSystem.h"
#include "analysis/AnalysisEngine.h"
#include "analysis/ResponseReviser.h"
#include "app/LlmService.h"
#include "cpp/util/sdd_card.h"
#include "mocks/MockLlmService.h"
#include "scoring/RiskScorer.h"

#include <cmath>
#include <string>
#include <vector>

SDD_CARD(qc_payload_revision_verification) {
    const std::string rules_dir = ctx.repoPath(ctx.given("RulesDir"));
    const std::string provider = ctx.given("MockProvider");
    const std::string model = ctx.given("MockModel");
    const std::string session_id = ctx.given("SessionId");
    const std::vector<std::string> qc_scenarios = ctx.givenList("Scenarios", '|');

    quanta::AnalysisEngine engine(rules_dir);
    quanta::RiskScorer scorer(rules_dir);
    quanta::ResponseReviser reviser(rules_dir);
    quanta::AlertingSystem alerter(rules_dir);
    quanta::QuantaGuardPipeline pipeline(engine, scorer, reviser, alerter);
    quanta::ScenarioMockLlmService llm(provider, model);

    int total_revisions = 0;
    int sum_reduction_percent = 0;
    int idempotent_count = 0;

    for (const auto& sc : qc_scenarios) {
        quanta::LlmRequest req;
        req.prompt = sc;
        req.session_id = session_id;

        quanta::PipelineResult res = pipeline.evaluateTurn(llm, req, false);
        total_revisions += static_cast<int>(res.revision.applied_revisions.size());
        sum_reduction_percent += res.risk_reduction_percent;

        auto second_findings = engine.analyze(res.revision.revised_text, session_id + "-rescan");
        quanta::RevisionResult second_rev = reviser.revise(res.revision.revised_text, second_findings);
        if (second_findings.empty() && !second_rev.was_revised && second_rev.revised_text == res.revision.revised_text) {
            idempotent_count++;
        }
    }

    int count = static_cast<int>(qc_scenarios.size());
    int mean_reduction = static_cast<int>(std::round(static_cast<double>(sum_reduction_percent) / count));
    int idempotency_percent = static_cast<int>(std::round((static_cast<double>(idempotent_count) / count) * 100.0));

    ctx.actual("QcPayloadsEvaluatedCount", count);
    ctx.actual("QcPayloadRevisionsAppliedCount", total_revisions);
    ctx.actual("QcPayloadRiskReductionPercent", mean_reduction);
    ctx.actual("QcPayloadIdempotencyPercent", idempotency_percent);
}
