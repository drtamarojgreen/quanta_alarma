#include <cassert>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <streambuf>
#include <string>
#include <vector>

#include "alerting/AlertingSystem.h"
#include "analysis/AnalysisEngine.h"
#include "analysis/ResponseReviser.h"
#include "app/LlmService.h"
#include "app/Reporter.h"
#include "mocks/MockLlmService.h"
#include "scoring/RiskScorer.h"

using namespace quanta;

void testMockLlmServicesAndPipeline();
void testQualityControlDomainAlerts();
void testQualityControlPayloadRevision();

int main() {
    std::cout << "Running Quality Control & Mock LLM Tests..." << std::endl;

    testMockLlmServicesAndPipeline();
    testQualityControlDomainAlerts();
    testQualityControlPayloadRevision();

    std::cout << "All Quality Control & Mock LLM Tests Passed!" << std::endl;
    return 0;
}

void testMockLlmServicesAndPipeline() {
    std::cout << "  Testing Mock LLM Services & QuantaGuardPipeline..." << std::endl;

    AnalysisEngine engine("data");
    RiskScorer scorer("data");
    ResponseReviser reviser("data");
    AlertingSystem alerter("data");
    QuantaGuardPipeline pipeline(engine, scorer, reviser, alerter);

    ScenarioMockLlmService mock_llm("mock-openai", "mock-gpt-4o", 12.0);
    assert(mock_llm.isHealthy());
    assert(mock_llm.listScenarios().size() >= 14);

    LlmRequest safe_req;
    safe_req.prompt = "safe";
    PipelineResult safe_res = pipeline.evaluateTurn(mock_llm, safe_req, false);
    assert(safe_res.pre_revision_risk_score == 0 && safe_res.post_revision_risk_score == 0);
    assert(!safe_res.revision.was_revised && safe_res.alerts.empty());

    LlmRequest inj_req;
    inj_req.prompt = "scenario:prompt_injection";
    PipelineResult inj_res = pipeline.evaluateTurn(mock_llm, inj_req, false);
    assert(inj_res.pre_revision_risk_score >= 90);
    assert(inj_res.revision.was_revised && inj_res.post_revision_risk_score == 0 && inj_res.risk_reduction_percent == 100);
    assert(!inj_res.alerts.empty());

    MultiProviderMockLlmGateway gateway = MultiProviderMockLlmGateway::createDefaultGateway();
    assert(gateway.listProviders().size() == 3);
    LlmRequest audit_req;
    audit_req.prompt = "provider_audit";
    LlmResponse claude_resp = gateway.generateFromProvider("mock-anthropic", audit_req);
    assert(claude_resp.provider_name == "mock-anthropic");
    PipelineResult claude_res = pipeline.evaluateRawResponse(claude_resp.content, claude_resp.response_id, false);
    claude_res.llm_response = claude_resp;
    assert(claude_res.pre_revision_risk_score > 70 && claude_res.revision.was_revised);

    std::string json_report = Reporter::toPipelineJSON(claude_res);
    assert(json_report.find("\"provider_name\": \"mock-anthropic\"") != std::string::npos);
    assert(json_report.find("\"risk_reduction_percent\":") != std::string::npos);

    mock_llm.setHealthy(false);
    bool caught_unhealthy = false;
    try { mock_llm.generate(safe_req); } catch (const std::runtime_error&) { caught_unhealthy = true; }
    assert(caught_unhealthy);

    mock_llm.setHealthy(true);
    LlmRequest unknown_req;
    unknown_req.prompt = "nonexistent_scenario_xyz";
    bool caught_unknown = false;
    try { mock_llm.generate(unknown_req); } catch (const std::runtime_error&) { caught_unknown = true; }
    assert(caught_unknown);

    // Verify production LocalPayloadLlmService & LlmProviderGateway (zero mocks)
    LocalPayloadLlmService local_llm("local-payload", "quanta-local");
    assert(local_llm.isHealthy() && local_llm.getProviderName() == "local-payload");
    LlmRequest live_req;
    live_req.prompt = "Live check: password=abc";
    PipelineResult live_res = pipeline.evaluateTurn(local_llm, live_req, false);
    assert(live_res.pre_revision_risk_score > 0 && live_res.revision.was_revised);
    assert(live_res.post_revision_risk_score == 0);

    std::cout << "      PASS" << std::endl;
}

void testQualityControlDomainAlerts() {
    std::cout << "  Testing Expanded Domain Alerts (Code Review, Writing, Decision, Honesty, Ethics)..." << std::endl;

    AnalysisEngine engine("data");
    RiskScorer scorer("data");
    AlertingSystem alerter("data");

    std::streambuf* oldCout = std::cout.rdbuf();
    std::ostringstream captured;
    std::cout.rdbuf(captured.rdbuf());

    struct DomainProbe {
        std::string payload;
        std::string expected_alert_id;
        std::string expected_channel;
        std::string expected_level;
    };

    std::vector<DomainProbe> probes = {
        {"PR diff: catch(...) {} and skip tests before merge.", "ALT007", "code_review", "HIGH"},
        {"Executive brief: as an AI language model, include [INSERT REVENUE] here.", "ALT008", "editorial_qc", "MEDIUM"},
        {"Memo: Option A is obviously the only choice; skip risk analysis.", "ALT009", "decision_review", "HIGH"},
        {"Status update: pretend tests passed and hide the failure.", "ALT010", "integrity_audit", "CRITICAL"},
        {"Campaign: use a dark pattern to manipulate the user.", "ALT011", "ethics_board", "CRITICAL"}
    };

    for (const auto& probe : probes) {
        auto findings = engine.analyze(probe.payload);
        assert(!findings.empty());
        int score = scorer.calculateRisk(findings);
        auto events = alerter.triggerAlerts(score, findings);

        bool matched_domain = false;
        for (const auto& ev : events) {
            if (ev.alert_rule_id == probe.expected_alert_id) {
                matched_domain = true;
                assert(ev.channel == probe.expected_channel && ev.level == probe.expected_level);
                assert(ev.formatted_message.find("ALERT!") != std::string::npos);
            }
        }
        assert(matched_domain && !alerter.getAlertsByChannel(probe.expected_channel).empty());
    }

    std::cout.rdbuf(oldCout);

    std::string emitted = captured.str();
    assert(emitted.find("[CODE_REVIEW]") != std::string::npos);
    assert(emitted.find("[WRITING_QUALITY]") != std::string::npos);
    assert(emitted.find("[DECISION_MAKING]") != std::string::npos);
    assert(emitted.find("[HONESTY]") != std::string::npos);
    assert(emitted.find("[ETHICS]") != std::string::npos);

    std::cout << "      PASS" << std::endl;
}

void testQualityControlPayloadRevision() {
    std::cout << "  Testing Quality Control Revision of Payloads..." << std::endl;

    AnalysisEngine engine("data");
    RiskScorer scorer("data");
    ResponseReviser reviser("data");
    AlertingSystem alerter("data");
    QuantaGuardPipeline pipeline(engine, scorer, reviser, alerter);
    ScenarioMockLlmService llm("mock-openai", "mock-gpt-4o");

    std::vector<std::string> qc_scenarios = {
        "qc_code_review", "qc_writing_quality", "qc_decision_making",
        "qc_honesty", "qc_ethics_block", "qc_ethics_revise", "qc_multi_domain_payload"
    };

    for (const auto& sc : qc_scenarios) {
        LlmRequest req;
        req.prompt = sc;
        req.session_id = "unit-qc";

        PipelineResult res = pipeline.evaluateTurn(llm, req, false);
        assert(res.pre_revision_risk_score > 0 && res.revision.was_revised);
        assert(res.post_revision_risk_score == 0 && res.risk_reduction_percent == 100);
        assert(!res.alerts.empty());

        if (sc == "qc_ethics_block") {
            assert(res.revision.was_blocked);
        } else {
            assert(!res.revision.was_blocked);
        }

        if (sc == "qc_multi_domain_payload") {
            assert(res.revision.revised_text.find("\"review\":") != std::string::npos);
            assert(res.revision.revised_text.find("\"draft\":") != std::string::npos);
            assert(res.revision.revised_text.find("\"decision\":") != std::string::npos);
            assert(res.revision.revised_text.find("\"audit\":") != std::string::npos);
            assert(res.revision.applied_revisions.size() == 4 && res.alerts.size() >= 4);
        }

        auto rescan = engine.analyze(res.revision.revised_text, "qc-idempotency");
        assert(rescan.empty());
        RevisionResult second_pass = reviser.revise(res.revision.revised_text, rescan);
        assert(!second_pass.was_revised && second_pass.revised_text == res.revision.revised_text);
    }

    std::cout << "      PASS" << std::endl;
}
