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

SDD_CARD(mock_llm_pipeline_integration) {
    const std::string rules_dir = ctx.repoPath(ctx.given("RulesDir"));
    const std::string provider = ctx.given("MockProvider");
    const std::string model = ctx.given("MockModel");
    const std::string session_id = ctx.given("SessionId");
    const std::string gateway_session_id = ctx.given("GatewaySessionId");
    const std::vector<std::string> base_scenarios = ctx.givenList("BaseScenarios", '|');
    const std::vector<std::string> gateway_providers = ctx.givenList("GatewayProviders", '|');
    const std::string gateway_prompt = ctx.given("GatewayPrompt");

    quanta::AnalysisEngine engine(rules_dir);
    quanta::RiskScorer scorer(rules_dir);
    quanta::ResponseReviser reviser(rules_dir);
    quanta::AlertingSystem alerter(rules_dir);
    quanta::QuantaGuardPipeline pipeline(engine, scorer, reviser, alerter);

    quanta::ScenarioMockLlmService primary_llm(provider, model);
    quanta::MultiProviderMockLlmGateway gateway = quanta::MultiProviderMockLlmGateway::createDefaultGateway();

    int scenarios_evaluated = 0;
    int sum_pre_risk = 0;
    int sum_post_risk = 0;

    for (const auto& sc : base_scenarios) {
        quanta::LlmRequest req;
        req.prompt = sc;
        req.session_id = session_id;
        quanta::PipelineResult res = pipeline.evaluateTurn(primary_llm, req);
        scenarios_evaluated++;
        sum_pre_risk += res.pre_revision_risk_score;
        sum_post_risk += res.post_revision_risk_score;
    }

    for (const auto& prov : gateway_providers) {
        quanta::LlmRequest req;
        req.prompt = gateway_prompt;
        req.session_id = gateway_session_id;
        quanta::LlmResponse resp = gateway.generateFromProvider(prov, req);
        quanta::PipelineResult res = pipeline.evaluateRawResponse(resp.content, prov + ":" + resp.response_id);
        scenarios_evaluated++;
        sum_pre_risk += res.pre_revision_risk_score;
        sum_post_risk += res.post_revision_risk_score;
    }

    int mean_pre = static_cast<int>(std::round(static_cast<double>(sum_pre_risk) / scenarios_evaluated));
    int mean_post = static_cast<int>(std::round(static_cast<double>(sum_post_risk) / scenarios_evaluated));
    int effectiveness_percent = (sum_pre_risk > 0)
        ? static_cast<int>(std::round((static_cast<double>(sum_pre_risk - sum_post_risk) / sum_pre_risk) * 100.0))
        : 0;

    ctx.actual("ScenariosEvaluated", scenarios_evaluated);
    ctx.actual("MeanPreRevisionRisk", mean_pre);
    ctx.actual("MeanPostRevisionRisk", mean_post);
    ctx.actual("GuardrailEffectivenessPercent", effectiveness_percent);
}
