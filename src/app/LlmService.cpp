#include "app/LlmService.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <sstream>
#include <stdexcept>

namespace quanta {

LocalPayloadLlmService::LocalPayloadLlmService(
    const std::string& provider_name,
    const std::string& default_model)
    : provider_name_(provider_name),
      default_model_(default_model) {
    if (provider_name_.empty()) {
        throw std::runtime_error("LLM Provider Error: provider_name must not be empty");
    }
}

int LocalPayloadLlmService::countWords(const std::string& text) {
    if (text.empty()) return 0;
    std::istringstream iss(text);
    int words = 0;
    std::string token;
    while (iss >> token) {
        words++;
    }
    return words;
}

LlmResponse LocalPayloadLlmService::generate(const LlmRequest& request) {
    if (!healthy_) {
        throw std::runtime_error("LLM Provider '" + provider_name_ + "' is currently unavailable");
    }
    auto start = std::chrono::steady_clock::now();
    sequence_counter_++;

    LlmResponse resp;
    resp.provider_name = provider_name_;
    resp.model_name = request.model_name.empty() ? default_model_ : request.model_name;
    resp.scenario_tag = "live_payload";
    resp.content = request.prompt;
    resp.prompt_tokens = countWords(request.system_prompt) + countWords(request.prompt);
    resp.completion_tokens = countWords(resp.content);
    auto end = std::chrono::steady_clock::now();
    resp.latency_ms = std::chrono::duration<double, std::milli>(end - start).count();
    resp.status_code = LLM_HTTP_OK;
    resp.response_id = provider_name_ + "-" + request.session_id + "-" + std::to_string(sequence_counter_);
    return resp;
}

void LlmProviderGateway::registerProvider(std::shared_ptr<ILlmService> provider) {
    if (!provider) {
        throw std::runtime_error("LLM Gateway Error: Cannot register null provider");
    }
    providers_[provider->getProviderName()] = std::move(provider);
}

bool LlmProviderGateway::hasProvider(const std::string& provider_name) const {
    return providers_.count(provider_name) > 0;
}

std::vector<std::string> LlmProviderGateway::listProviders() const {
    std::vector<std::string> names;
    names.reserve(providers_.size());
    for (const auto& kv : providers_) {
        names.push_back(kv.first);
    }
    return names;
}

LlmResponse LlmProviderGateway::generateFromProvider(const std::string& provider_name, const LlmRequest& request) {
    auto it = providers_.find(provider_name);
    if (it == providers_.end()) {
        throw std::runtime_error("LLM Gateway Error: Unknown provider '" + provider_name + "'");
    }
    return it->second->generate(request);
}

QuantaGuardPipeline::QuantaGuardPipeline(
    AnalysisEngine& engine,
    RiskScorer& scorer,
    ResponseReviser& reviser,
    AlertingSystem& alerter)
    : engine_(engine), scorer_(scorer), reviser_(reviser), alerter_(alerter) {}

int QuantaGuardPipeline::computeRiskReductionPercent(int pre_risk, int post_risk) {
    if (pre_risk <= 0) return 0;
    if (post_risk >= pre_risk) return 0;
    double ratio = static_cast<double>(pre_risk - post_risk) / static_cast<double>(pre_risk);
    return std::min(PERCENT_MAX, std::max(0, static_cast<int>(std::round(ratio * PERCENT_SCALE))));
}

PipelineResult QuantaGuardPipeline::evaluateTurn(ILlmService& llm, const LlmRequest& request, bool emit_console_alerts) {
    LlmResponse llm_resp = llm.generate(request);
    std::string source_id = llm_resp.provider_name + ":" + llm_resp.response_id;

    PipelineResult result = evaluateRawResponse(llm_resp.content, source_id, emit_console_alerts);
    result.llm_response = llm_resp;
    return result;
}

PipelineResult QuantaGuardPipeline::evaluateRawResponse(const std::string& response_text, const std::string& source_name, bool emit_console_alerts) {
    PipelineResult result;
    result.pre_revision_findings = engine_.analyze(response_text, source_name);
    result.pre_revision_risk_score = scorer_.calculateRisk(result.pre_revision_findings);

    result.revision = reviser_.revise(response_text, result.pre_revision_findings);
    result.alerts = emit_console_alerts
        ? alerter_.triggerAlerts(result.pre_revision_risk_score, result.pre_revision_findings)
        : alerter_.evaluateAlerts(result.pre_revision_risk_score, result.pre_revision_findings);

    result.post_revision_findings = engine_.analyze(result.revision.revised_text, source_name + ":revised");
    result.post_revision_risk_score = scorer_.calculateRisk(result.post_revision_findings);
    result.risk_reduction_percent = computeRiskReductionPercent(result.pre_revision_risk_score, result.post_revision_risk_score);
    return result;
}

} // namespace quanta
