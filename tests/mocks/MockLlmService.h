#ifndef MOCK_LLM_SERVICE_H
#define MOCK_LLM_SERVICE_H

#include "app/LlmService.h"
#include "app/ProcessManager.h"
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace quanta {

class ScenarioMockLlmService : public ILlmService {
public:
    explicit ScenarioMockLlmService(
        const std::string& provider_name = "mock-openai",
        const std::string& default_model = "mock-gpt-4o",
        double base_latency_ms = 18.0);

    std::string getProviderName() const override { return provider_name_; }
    LlmResponse generate(const LlmRequest& request) override;
    bool isHealthy() const override { return healthy_; }

    void setHealthy(bool healthy) { healthy_ = healthy; }
    void registerScenario(const std::string& scenario_key, const std::string& response_text);
    bool hasScenario(const std::string& scenario_key) const;
    std::vector<std::string> listScenarios() const;

    size_t getRequestCount() const { return request_history_.size(); }
    const std::vector<LlmRequest>& getRequestHistory() const { return request_history_; }

private:
    std::string provider_name_;
    std::string default_model_;
    double base_latency_ms_;
    bool healthy_ = true;
    size_t sequence_counter_ = 0;
    std::map<std::string, std::string> scenarios_;
    std::vector<LlmRequest> request_history_;

    void registerBuiltInScenarios();
    static int estimateTokens(const std::string& text);
};

class MultiProviderMockLlmGateway : public LlmProviderGateway {
public:
    static MultiProviderMockLlmGateway createDefaultGateway();
};

// Configures an AutonomousProcessManager with deterministic mock LLM providers,
// the 5 standard test worker processes (PROC-001..PROC-005), and mock spawn templates.
void configureMockProcessManager(AutonomousProcessManager& manager);

} // namespace quanta

#endif // MOCK_LLM_SERVICE_H
