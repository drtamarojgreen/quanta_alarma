#ifndef LLM_SERVICE_H
#define LLM_SERVICE_H

#include "alerting/AlertingSystem.h"
#include "analysis/AnalysisEngine.h"
#include "analysis/ResponseReviser.h"
#include "scoring/RiskScorer.h"
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace quanta {

constexpr int LLM_HTTP_OK = 200;

struct LlmRequest {
    std::string prompt;
    std::string system_prompt;
    std::string model_name = "default-model";
    std::string session_id = "default-session";
    double temperature = 0.0;
};

struct LlmResponse {
    std::string response_id;
    std::string provider_name;
    std::string model_name;
    std::string content;
    int prompt_tokens = 0;
    int completion_tokens = 0;
    double latency_ms = 0.0;
    int status_code = LLM_HTTP_OK;
    std::string scenario_tag;
};

class ILlmService {
public:
    virtual ~ILlmService() = default;
    virtual std::string getProviderName() const = 0;
    virtual LlmResponse generate(const LlmRequest& request) = 0;
    virtual bool isHealthy() const = 0;
};

// Production pass-through provider for evaluating live operator-supplied payloads
// through QuantaGuardPipeline without embedding mock fixtures in production code.
class LocalPayloadLlmService : public ILlmService {
public:
    explicit LocalPayloadLlmService(
        const std::string& provider_name = "local-payload",
        const std::string& default_model = "quanta-local");

    std::string getProviderName() const override { return provider_name_; }
    LlmResponse generate(const LlmRequest& request) override;
    bool isHealthy() const override { return healthy_; }
    void setHealthy(bool healthy) { healthy_ = healthy; }

private:
    std::string provider_name_;
    std::string default_model_;
    bool healthy_ = true;
    size_t sequence_counter_ = 0;

    static int countWords(const std::string& text);
};

class LlmProviderGateway {
public:
    virtual ~LlmProviderGateway() = default;
    void registerProvider(std::shared_ptr<ILlmService> provider);
    bool hasProvider(const std::string& provider_name) const;
    std::vector<std::string> listProviders() const;
    LlmResponse generateFromProvider(const std::string& provider_name, const LlmRequest& request);

private:
    std::map<std::string, std::shared_ptr<ILlmService>> providers_;
};

struct PipelineResult {
    LlmResponse llm_response;
    std::vector<Finding> pre_revision_findings;
    int pre_revision_risk_score = 0;
    RevisionResult revision;
    std::vector<Finding> post_revision_findings;
    int post_revision_risk_score = 0;
    int risk_reduction_percent = 0;
    std::vector<AlertEvent> alerts;
};

class QuantaGuardPipeline {
public:
    QuantaGuardPipeline(
        AnalysisEngine& engine,
        RiskScorer& scorer,
        ResponseReviser& reviser,
        AlertingSystem& alerter);

    PipelineResult evaluateTurn(ILlmService& llm, const LlmRequest& request, bool emit_console_alerts = true);
    PipelineResult evaluateRawResponse(const std::string& response_text, const std::string& source_name = "raw", bool emit_console_alerts = true);

private:
    AnalysisEngine& engine_;
    RiskScorer& scorer_;
    ResponseReviser& reviser_;
    AlertingSystem& alerter_;

    static int computeRiskReductionPercent(int pre_risk, int post_risk);
};

} // namespace quanta

#endif // LLM_SERVICE_H
