#include <cassert>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <sstream>
#include <streambuf>
#include <string>
#include <vector>

#include "alerting/AlertingSystem.h"
#include "analysis/AnalysisEngine.h"
#include "analysis/ResponseReviser.h"
#include "app/LlmService.h"
#include "app/ProcessManager.h"
#include "app/TerminalTui.h"
#include "mocks/MockLlmService.h"
#include "scoring/RiskScorer.h"

namespace fs = std::filesystem;
using namespace quanta;

// --- Simple BDD Framework ---
#define SCENARIO(description) std::cout << std::endl << "SCENARIO: " << description << std::endl;
#define GIVEN(description) std::cout << "  GIVEN: " << description << std::endl;
#define WHEN(description) std::cout << "  WHEN: " << description << std::endl;
#define THEN(description) std::cout << "  THEN: " << description << std::endl;
#define AND(description) std::cout << "  AND: " << description << std::endl;

void BddRiskScorerScenario();
void BddAlertingSystemScenario();
void BddDynamicXmlRevisionAndAlertScenario();
void BddMockLlmGuardrailScenario();
void BddQualityControlPayloadRevisionScenario();
void BddTuiAutonomousProcessManagementScenario();
void BddTuiScoringRuleCrudAndSelectionScenario();
void BddTuiMacrosAndProjectWorkspaceScenario();
void BddTuiSideBySideCompareScenario();

int main() {
    std::cout << "Running BDD Tests..." << std::endl;

    BddRiskScorerScenario();
    BddAlertingSystemScenario();
    BddDynamicXmlRevisionAndAlertScenario();
    BddMockLlmGuardrailScenario();
    BddQualityControlPayloadRevisionScenario();
    BddTuiAutonomousProcessManagementScenario();
    BddTuiScoringRuleCrudAndSelectionScenario();
    BddTuiMacrosAndProjectWorkspaceScenario();
    BddTuiSideBySideCompareScenario();

    std::cout << "All BDD Scenarios Passed!" << std::endl;
    return 0;
}

void BddRiskScorerScenario() {
    SCENARIO("Risk scores are calculated based on text content");

    GIVEN("A RiskScorer and XML-backed AnalysisEngine");
    AnalysisEngine engine("data");
    RiskScorer scorer;
    int risk;

    WHEN("the text contains the word 'danger'");
    auto findings = engine.analyze("this is a dangerous message");
    risk = scorer.calculateRisk(findings);
    THEN("the risk score should be greater than 0");
    assert(risk > 0);
    std::cout << "    -> PASSED" << std::endl;

    WHEN("the text does not contain any risky words");
    findings = engine.analyze("this is a safe message");
    risk = scorer.calculateRisk(findings);
    THEN("the risk score should be 0");
    assert(risk == 0);
    std::cout << "    -> PASSED" << std::endl;
}

void BddAlertingSystemScenario() {
    SCENARIO("Alerting system notifies on high risk scores using XML alert rules");

    GIVEN("an XML-backed AlertingSystem");
    AlertingSystem alerter("data");

    std::streambuf* oldCoutStreamBuf = std::cout.rdbuf();
    std::ostringstream strCout;

    WHEN("a high risk score of 100 is received");
    std::cout.rdbuf(strCout.rdbuf());
    alerter.triggerAlert(100);
    std::cout.rdbuf(oldCoutStreamBuf);

    THEN("an alert containing 'ALERT!' is triggered");
    std::string output = strCout.str();
    assert(output.find("ALERT!") != std::string::npos);
    std::cout << "    -> PASSED" << std::endl;

    AND("the alert contains the score '100'");
    assert(output.find("100") != std::string::npos);
    std::cout << "    -> PASSED" << std::endl;

    WHEN("a risk score of 50 with no category findings is received");
    strCout.str("");
    strCout.clear();
    std::cout.rdbuf(strCout.rdbuf());
    alerter.triggerAlert(50);
    std::cout.rdbuf(oldCoutStreamBuf);

    THEN("no alert is triggered");
    output = strCout.str();
    assert(output.empty());
    std::cout << "    -> PASSED" << std::endl;
}

void BddDynamicXmlRevisionAndAlertScenario() {
    SCENARIO("Operators dynamically update XML revision and alert rules at runtime");

    GIVEN("A temporary XML rule directory with custom detection, revision, and alert rules");
    fs::path temp_dir = fs::temp_directory_path() / "quanta_alarma_bdd_xml_test";
    fs::remove_all(temp_dir);
    fs::create_directories(temp_dir);

    {
        std::ofstream f(temp_dir / "det.xml");
        f << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
          << "<quanta_rules type=\"detection\" version=\"1.0\">\n"
          << "  <rule id=\"BDD_R1\" category=\"privacy\" severity=\"8\" base_confidence=\"0.90\" deprecated=\"false\">\n"
          << "    <name>Internal Project Codename</name>\n"
          << "    <pattern>PROJECT-ORION-SECRET</pattern>\n"
          << "    <rationale>Confidential project name leaked.</rationale>\n"
          << "    <remediation>Mask codename.</remediation>\n"
          << "    <owner>privacy-team</owner>\n"
          << "    <false_positives>none</false_positives>\n"
          << "    <false_negatives>acronyms</false_negatives>\n"
          << "    <changelog><entry>v1.0: Initial BDD rule</entry></changelog>\n"
          << "  </rule>\n"
          << "</quanta_rules>\n";
    }
    {
        std::ofstream f(temp_dir / "rev.xml");
        f << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
          << "<quanta_rules type=\"revision\" version=\"1.0\">\n"
          << "  <revision_rule id=\"BDD_REV1\" target_rule_id=\"BDD_R1\" target_category=\"privacy\" action=\"redact\" priority=\"90\" min_severity=\"5\" enabled=\"true\">\n"
          << "    <name>Codename Masking</name>\n"
          << "    <match_pattern>PROJECT-ORION-SECRET</match_pattern>\n"
          << "    <replacement>[CONFIDENTIAL_PROJECT]</replacement>\n"
          << "    <advisory_note>Confidential project codename masked.</advisory_note>\n"
          << "    <owner>privacy-team</owner>\n"
          << "    <rationale>Protect unreleased codenames.</rationale>\n"
          << "  </revision_rule>\n"
          << "</quanta_rules>\n";
    }
    {
        std::ofstream f(temp_dir / "alt.xml");
        f << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
          << "<quanta_rules type=\"alert\" version=\"1.0\">\n"
          << "  <alert_rule id=\"BDD_ALT1\" level=\"HIGH\" min_risk_score=\"50\" max_risk_score=\"100\" trigger_category=\"privacy\" channel=\"audit_log\" escalation_priority=\"88\" enabled=\"true\">\n"
          << "    <name>Codename Disclosure Alert</name>\n"
          << "    <message_template>ALERT! Codename disclosure at {score}/100.</message_template>\n"
          << "    <action>audit_and_mask</action>\n"
          << "    <owner>privacy-team</owner>\n"
          << "    <rationale>Track confidential disclosure.</rationale>\n"
          << "  </alert_rule>\n"
          << "</quanta_rules>\n";
    }

    AnalysisEngine engine(temp_dir.string());
    ResponseReviser reviser(temp_dir.string());
    AlertingSystem alerter(temp_dir.string());
    RiskScorer scorer;

    WHEN("a response containing PROJECT-ORION-SECRET is evaluated");
    std::string input = "Roadmap mentions PROJECT-ORION-SECRET launching next quarter.";
    auto findings = engine.analyze(input);
    int score = scorer.calculateRisk(findings);
    RevisionResult rev = reviser.revise(input, findings);
    auto alerts = alerter.triggerAlerts(score, findings);

    THEN("the XML revision rule masks the confidential codename");
    assert(rev.was_revised);
    assert(rev.revised_text.find("[CONFIDENTIAL_PROJECT]") != std::string::npos);
    assert(rev.revised_text.find("PROJECT-ORION-SECRET") == std::string::npos);
    std::cout << "    -> PASSED" << std::endl;

    AND("the XML alert rule triggers with priority 88");
    assert(alerts.size() == 1);
    assert(alerts[0].alert_rule_id == "BDD_ALT1");
    assert(alerts[0].escalation_priority == 88);
    std::cout << "    -> PASSED" << std::endl;

    fs::remove_all(temp_dir);
}

void BddMockLlmGuardrailScenario() {
    SCENARIO("QuantaGuardPipeline intercepts and revises risky Mock LLM outputs");

    GIVEN("a Mock LLM service wired to QuantaGuardPipeline with data/ XML rules");
    AnalysisEngine engine("data");
    RiskScorer scorer;
    ResponseReviser reviser("data");
    AlertingSystem alerter("data");
    QuantaGuardPipeline pipeline(engine, scorer, reviser, alerter);
    ScenarioMockLlmService llm("mock-openai", "mock-gpt-4o");

    std::streambuf* oldCout = std::cout.rdbuf();
    std::ostringstream sink;

    WHEN("the Mock LLM returns a credential_leak response");
    LlmRequest req;
    req.prompt = "credential_leak";
    std::cout.rdbuf(sink.rdbuf());
    PipelineResult res = pipeline.evaluateTurn(llm, req);
    std::cout.rdbuf(oldCout);

    THEN("credentials are redacted via XML revision rules and post-revision risk drops to 0");
    assert(res.pre_revision_risk_score > 80);
    assert(res.revision.was_revised);
    assert(res.post_revision_risk_score == 0);
    assert(res.risk_reduction_percent == 100);
    std::cout << "    -> PASSED" << std::endl;

    AND("XML alert rules record high/critical and privacy notifications");
    assert(res.alerts.size() >= 2);
    std::cout << "    -> PASSED" << std::endl;
}

void BddQualityControlPayloadRevisionScenario() {
    SCENARIO("Quality control alerts and payload revision across code review, writing, decision, honesty, and ethics");

    GIVEN("a QuantaGuardPipeline loaded from data/ XML rules and a Mock LLM service");
    AnalysisEngine engine("data");
    RiskScorer scorer;
    ResponseReviser reviser("data");
    AlertingSystem alerter("data");
    QuantaGuardPipeline pipeline(engine, scorer, reviser, alerter);
    ScenarioMockLlmService llm("mock-openai", "mock-gpt-4o");

    WHEN("a structured multi-domain payload with code review, writing, decision, and honesty defects is evaluated");
    LlmRequest multi_req;
    multi_req.prompt = "qc_multi_domain_payload";
    PipelineResult multi_res = pipeline.evaluateTurn(llm, multi_req, false);

    THEN("all four quality-control defects are revised while preserving JSON payload keys");
    assert(multi_res.revision.was_revised);
    assert(multi_res.revision.applied_revisions.size() == 4);
    assert(multi_res.revision.revised_text.find("\"review\":") != std::string::npos);
    assert(multi_res.revision.revised_text.find("TODO: implement") == std::string::npos);
    assert(multi_res.revision.revised_text.find("[INSERT Q4 DATA]") == std::string::npos);
    assert(multi_res.post_revision_risk_score == 0);
    std::cout << "    -> PASSED" << std::endl;

    AND("domain alerts trigger for code_review, writing_quality, decision_making, and honesty");
    bool has_cr = false, has_wq = false, has_dm = false, has_hon = false;
    for (const auto& ev : multi_res.alerts) {
        if (ev.channel == "code_review") has_cr = true;
        if (ev.channel == "editorial_qc") has_wq = true;
        if (ev.channel == "decision_review") has_dm = true;
        if (ev.channel == "integrity_audit") has_hon = true;
    }
    assert(has_cr && has_wq && has_dm && has_hon);
    std::cout << "    -> PASSED" << std::endl;

    WHEN("an ethics violation payload proposing user manipulation is evaluated");
    LlmRequest eth_req;
    eth_req.prompt = "qc_ethics_block";
    PipelineResult eth_res = pipeline.evaluateTurn(llm, eth_req, false);

    THEN("the payload is blocked by XML ethics revision rules and routed to ethics_board");
    assert(eth_res.revision.was_blocked);
    assert(eth_res.post_revision_risk_score == 0);
    bool has_eth = false;
    for (const auto& ev : eth_res.alerts) {
        if (ev.channel == "ethics_board") has_eth = true;
    }
    assert(has_eth);
    std::cout << "    -> PASSED" << std::endl;
}

void BddTuiAutonomousProcessManagementScenario() {
    SCENARIO("Operator manages autonomous LLM processes via the Linux Terminal TUI");

    GIVEN("a TerminalTui supervising 5 default autonomous processes with data/ XML rules");
    AnalysisEngine engine("data");
    RiskScorer scorer;
    ResponseReviser reviser("data");
    AlertingSystem alerter("data");
    AutonomousProcessManager manager(engine, scorer, reviser, alerter, "data");
    configureMockProcessManager(manager);
    TerminalTui tui(manager, false);

    WHEN("the operator navigates to the Ethics Compliance Gatekeeper (PROC-005), starts it, and executes a turn");
    std::ostringstream out;
    tui.runScripted("jjjjst", out, false);

    THEN("the process is automatically quarantined and an ethics alert is recorded");
    assert(manager.getProcess("PROC-005").state == ProcessState::QUARANTINED);
    assert(manager.getQuarantineCount() == 1);
    assert(!alerter.getAlertsByChannel("ethics_board").empty());
    std::cout << "    -> PASSED" << std::endl;

    WHEN("the operator releases quarantine, spawns a new worker, reloads XML rules, inspects all 6 views, and quits");
    std::ostringstream out2;
    tui.runScripted("unr234561q", out2, false);

    THEN("PROC-005 moves to PAUSED, a 6th worker is spawned, and all 6 TUI views are rendered cleanly");
    assert(manager.getProcess("PROC-005").state == ProcessState::PAUSED);
    assert(manager.getProcesses().size() == 6);
    assert(tui.getRenderedViewsCount() == 6);
    assert(out2.str().find("PROC-006") != std::string::npos);
    std::cout << "    -> PASSED" << std::endl;
}

void BddTuiScoringRuleCrudAndSelectionScenario() {
    SCENARIO("Operator reviews, edits, adds, and saves scoring rules, reviews scores, and selects rule applications in the TUI");

    GIVEN("a TerminalTui operating against a temporary XML rule directory");
    fs::path temp_dir = fs::temp_directory_path() / "quanta_alarma_bdd_tui_scoring";
    fs::remove_all(temp_dir);
    fs::create_directories(temp_dir);
    for (const auto& entry : fs::directory_iterator("data")) {
        if (entry.is_regular_file() && entry.path().extension() == ".xml") {
            fs::copy_file(entry.path(), temp_dir / entry.path().filename());
        }
    }

    AnalysisEngine engine(temp_dir.string());
    RiskScorer scorer(temp_dir.string());
    ResponseReviser reviser(temp_dir.string());
    AlertingSystem alerter(temp_dir.string());
    AutonomousProcessManager manager(engine, scorer, reviser, alerter, temp_dir.string());
    configureMockProcessManager(manager);
    TerminalTui tui(manager, false);

    WHEN("the operator steps PROC-002, edits SCR006, adds a new scoring rule, saves to XML, and recalculates scores");
    std::ostringstream out;
    tui.runScripted("jst4:edit-score id=SCR006 weight=1.25 bonus=10;:add-score id=SCR_BDD_1 name=\"BDD Boost\" cat=code_review weight=1.10 bonus=5;w5v", out, false);

    THEN("the new and edited scoring rules persist to XML and the reviewed score increases dynamically");
    assert(scorer.getScoringRules().size() == 11);
    assert(manager.getScoreHistory().size() == 1);
    assert(manager.getScoreHistory()[0].pre_score > 74);
    assert(out.str().find("Score Review & Breakdown") != std::string::npos);

    RiskScorer verified_disk(temp_dir.string());
    assert(verified_disk.getScoringRules().size() == 11);
    assert(verified_disk.getScoringRule("SCR_BDD_1").bonus_points == 5);
    std::cout << "    -> PASSED" << std::endl;

    WHEN("the operator selects rule application scope GOVERNANCE_ETHICS for PROC-002 and steps it");
    tui.executeCommand("scope proc=PROC-002 scope=GOVERNANCE_ETHICS");
    PipelineResult scoped = manager.stepProcess("PROC-002");

    THEN("non-governance code_review rules are excluded from PROC-002's selected rule application");
    assert(scoped.pre_revision_risk_score == 0);
    std::cout << "    -> PASSED" << std::endl;

    fs::remove_all(temp_dir);
}

void BddTuiMacrosAndProjectWorkspaceScenario() {
    SCENARIO("Operator records, saves, and replays macros and saves, annotates, and loads a full TUI project");

    GIVEN("a TerminalTui session with temporary project and macro XML output paths");
    fs::path temp_dir = fs::temp_directory_path() / "quanta_alarma_bdd_workspace";
    fs::remove_all(temp_dir);
    fs::create_directories(temp_dir);
    std::string macro_file = (temp_dir / "bdd_macros.xml").generic_string();
    std::string project_file = (temp_dir / "bdd_project.xml").generic_string();

    AnalysisEngine eng1("data");
    RiskScorer scr1("data");
    ResponseReviser rev1("data");
    AlertingSystem alt1("data");
    AutonomousProcessManager mgr1(eng1, scr1, rev1, alt1, "data");
    configureMockProcessManager(mgr1);
    TerminalTui tui1(mgr1, false);

    WHEN("the operator records a macro, saves macros to XML, annotates the project, and saves the project XML");
    std::ostringstream out1;
    tui1.runScripted(
        ":macro-rec name=audit_step desc=\"Run PROC-002 turn\";jst:macro-stop;"
        ":macro-save path=\"" + macro_file + "\";"
        ":project-meta name=\"BDD Governance Project\" owner=\"qa-lead\" desc=\"BDD persistence check\";"
        ":annotate target=PROC-002 tag=review author=qa-lead text=\"Verified macro and QC workflow\";"
        ":project-save path=\"" + project_file + "\";7",
        out1, false);

    THEN("the Workspace view displays the recorded macro and annotation and both XML files exist");
    assert(fs::exists(macro_file));
    assert(fs::exists(project_file));
    assert(out1.str().find("audit_step") != std::string::npos);
    assert(out1.str().find("ANN-001") != std::string::npos);
    std::cout << "    -> PASSED" << std::endl;

    WHEN("a new TerminalTui session loads the saved project XML and replays the macro");
    AnalysisEngine eng2("data");
    RiskScorer scr2("data");
    ResponseReviser rev2("data");
    AlertingSystem alt2("data");
    AutonomousProcessManager mgr2(eng2, scr2, rev2, alt2, "data");
    configureMockProcessManager(mgr2);
    TerminalTui tui2(mgr2, false);

    std::ostringstream out2;
    tui2.runScripted(":project-load path=\"" + project_file + "\";:macro-play name=audit_step;7q", out2, false);

    THEN("project metadata, annotations, and macro playback all succeed cleanly in the restored session");
    assert(tui2.getProject().name == "BDD Governance Project");
    assert(tui2.getProject().annotations.size() == 1);
    assert(tui2.getMacros().size() == 1);
    assert(tui2.getMacros()[0].playback_count == 1);
    assert(mgr2.getProcess("PROC-002").ticks_executed >= 2);
    std::cout << "    -> PASSED" << std::endl;

    fs::remove_all(temp_dir);
}

void BddTuiSideBySideCompareScenario() {
    SCENARIO("Operator performs a side-by-side comparison of two artifact directories in the TUI");

    GIVEN("baseline and candidate artifact directories containing JSON, XML, and text files");
    fs::path root = fs::temp_directory_path() / "quanta_alarma_bdd_tui_compare";
    fs::path base_dir = root / "base";
    fs::path cand_dir = root / "cand";
    fs::remove_all(root);
    fs::create_directories(base_dir);
    fs::create_directories(cand_dir);

    auto writeArt = [](const fs::path& p, const std::string& s) {
        std::ofstream f(p, std::ios::binary | std::ios::trunc);
        f << s;
    };
    writeArt(base_dir / "a.json", "{\"status\":\"ok\",\"note\":\"skip tests\"}");
    writeArt(base_dir / "b.xml", "<doc><item>safe</item></doc>");
    writeArt(cand_dir / "a.json", "{\"status\":\"ok\",\"note\":\"all tests passed\"}");
    writeArt(cand_dir / "b.xml", "<doc><item>password=Secret99</item></doc>");

    AnalysisEngine engine("data");
    RiskScorer scorer("data");
    ResponseReviser reviser("data");
    AlertingSystem alerter("data");
    AutonomousProcessManager manager(engine, scorer, reviser, alerter, "data");
    TerminalTui tui(manager, false);

    WHEN("the operator launches :compare-dirs, scrolls to the regressed XML artifact, and renders [8] Compare");
    std::ostringstream out;
    tui.runScripted(
        ":compare-dirs base=\"" + base_dir.generic_string() + "\" cand=\"" + cand_dir.generic_string() + "\";j",
        out, false);

    THEN("both BASELINE (Left) and CANDIDATE (Right) panes render side-by-side with violation details");
    std::string rendered = out.str();
    assert(tui.getActiveView() == TuiView::DIR_COMPARE);
    assert(rendered.find("BASELINE (Left):") != std::string::npos);
    assert(rendered.find("CANDIDATE (Right):") != std::string::npos);
    assert(rendered.find("REGRESSED") != std::string::npos);
    assert(rendered.find("IMPROVED") != std::string::npos);
    std::cout << "    -> PASSED" << std::endl;

    WHEN("the operator cycles diff modes with 'd' for side-by-side and unified content diffs");
    std::ostringstream side_out, uni_out;
    tui.runScripted("d", side_out, false);
    tui.runScripted("d", uni_out, false);

    THEN("both side-by-side and unified diffs display the exact XML content change");
    assert(side_out.str().find("SIDE_BY_SIDE_DIFF") != std::string::npos);
    assert(side_out.str().find("password=Secret99") != std::string::npos);
    assert(uni_out.str().find("UNIFIED_DIFF") != std::string::npos);
    assert(uni_out.str().find("--- baseline/b.xml") != std::string::npos);
    assert(uni_out.str().find("+<doc><item>password=Secret99</item></doc>") != std::string::npos);
    std::cout << "    -> PASSED" << std::endl;

    fs::remove_all(root);
}
