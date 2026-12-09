#include <cassert>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

#include "alerting/AlertingSystem.h"
#include "analysis/AnalysisEngine.h"
#include "analysis/ResponseReviser.h"
#include "app/ProcessManager.h"
#include "app/TerminalTui.h"
#include "app/TuiWorkspace.h"
#include "mocks/MockLlmService.h"
#include "scoring/RiskScorer.h"

namespace fs = std::filesystem;
using namespace quanta;

void testAutonomousProcessManager();
void testTerminalTui();
void testTuiScoringRulesAndRuleApplications();
void testTuiMacrosAndProjects();
void testTuiSideBySideDirectoryComparison();
void testTuiKeybindingsHotkeysAndCompareGuards();

int main() {
    std::cout << "Running TUI & Workspace Tests..." << std::endl;

    testAutonomousProcessManager();
    testTerminalTui();
    testTuiScoringRulesAndRuleApplications();
    testTuiMacrosAndProjects();
    testTuiSideBySideDirectoryComparison();
    testTuiKeybindingsHotkeysAndCompareGuards();

    std::cout << "All TUI & Workspace Tests Passed!" << std::endl;
    return 0;
}

void testAutonomousProcessManager() {
    std::cout << "  Testing AutonomousProcessManager..." << std::endl;

    AnalysisEngine engine("data");
    RiskScorer scorer("data");
    ResponseReviser reviser("data");
    AlertingSystem alerter("data");
    AutonomousProcessManager manager(engine, scorer, reviser, alerter, "data");
    // Verify production default uses local-payload provider (zero mock leakage)
    assert(manager.listProviders().size() == 1 && manager.listProviders()[0] == "local-payload");
    assert(manager.getProcesses().size() == 1);

    configureMockProcessManager(manager);
    assert(manager.getProcesses().size() == 5 && manager.countByState(ProcessState::STOPPED) == 5);

    manager.startProcess("PROC-002");
    assert(manager.getProcess("PROC-002").state == ProcessState::RUNNING);
    manager.pauseProcess("PROC-002");
    assert(manager.getProcess("PROC-002").state == ProcessState::PAUSED);
    manager.resumeProcess("PROC-002");
    PipelineResult cr_res = manager.stepProcess("PROC-002");
    assert(cr_res.pre_revision_risk_score > 0 && cr_res.post_revision_risk_score == 0);
    assert(manager.getProcess("PROC-002").ticks_executed == 1);

    manager.startProcess("PROC-005");
    PipelineResult eth_res = manager.stepProcess("PROC-005");
    assert(eth_res.revision.was_blocked && manager.getProcess("PROC-005").state == ProcessState::QUARANTINED);
    assert(manager.getQuarantineCount() == 1);

    bool caught_q = false;
    try { manager.startProcess("PROC-005"); } catch (const std::runtime_error&) { caught_q = true; }
    assert(caught_q);

    manager.releaseQuarantine("PROC-005");
    assert(manager.getProcess("PROC-005").state == ProcessState::PAUSED);

    std::string pid6 = manager.spawnProcess("Honesty Watcher", "mock-anthropic", "qc_honesty", 85);
    assert(pid6 == "PROC-006" && manager.getProcesses().size() == 6);
    manager.toggleAutoRevise(pid6);
    assert(!manager.getProcess(pid6).auto_revise);
    manager.terminateProcess(pid6);
    bool caught_term = false;
    try { manager.startProcess(pid6); } catch (const std::runtime_error&) { caught_term = true; }
    assert(caught_term);

    manager.reloadXmlRules();
    assert(!manager.getEvents().empty());
    std::cout << "      PASS" << std::endl;
}

void testTerminalTui() {
    std::cout << "  Testing Linux TerminalTui (7 Views)..." << std::endl;

    AnalysisEngine engine("data");
    RiskScorer scorer("data");
    ResponseReviser reviser("data");
    AlertingSystem alerter("data");
    AutonomousProcessManager manager(engine, scorer, reviser, alerter, "data");
    configureMockProcessManager(manager);
    TerminalTui tui(manager, true);

    std::string plain_frame = tui.renderFrame(false);
    std::string ansi_frame = tui.renderFrame(true);
    assert(plain_frame.find("QuantaAlarma Linux Terminal TUI") != std::string::npos);
    assert(plain_frame.find("\x1b[") == std::string::npos && ansi_frame.find("\x1b[") != std::string::npos);

    std::ostringstream script_out;
    assert(tui.runScripted("sjsTjjjstunr2345671q", script_out, false) == 0);
    assert(manager.getProcesses().size() == 6 && manager.getQuarantineCount() >= 1);
    assert(tui.getRenderedViewsCount() == 7);
    assert(script_out.str().find("PROC-006") != std::string::npos);

    tui.handleKey(TuiKey::VIEW_ALERTS);
    assert(tui.renderFrame(false).find("Triggered XML Governance Alerts") != std::string::npos);
    tui.handleKey(TuiKey::VIEW_RULE_APPS);
    assert(tui.renderFrame(false).find("Rule Applications Selector") != std::string::npos);
    tui.handleKey(TuiKey::VIEW_SCORING_RULES);
    assert(tui.renderFrame(false).find("Scoring Rules Workbench") != std::string::npos);
    tui.handleKey(TuiKey::VIEW_SCORE_REVIEW);
    assert(tui.renderFrame(false).find("Score Review & Breakdown") != std::string::npos);
    tui.handleKey(TuiKey::VIEW_EVENTS);
    assert(tui.renderFrame(false).find("Autonomous Process Lifecycle Audit Log") != std::string::npos);
    tui.handleKey(TuiKey::VIEW_WORKSPACE);
    assert(tui.renderFrame(false).find("Project & Macro Workspace") != std::string::npos);

    std::cout << "      PASS" << std::endl;
}

void testTuiScoringRulesAndRuleApplications() {
    std::cout << "  Testing TUI Scoring Rule CRUD, Score Review & Rule Applications..." << std::endl;

    fs::path temp_dir = fs::temp_directory_path() / "quanta_alarma_unit_tui_scoring";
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

    manager.startProcess("PROC-002");
    PipelineResult baseline_turn = manager.stepProcess("PROC-002");
    assert(baseline_turn.pre_revision_risk_score == 74);

    tui.handleKey(TuiKey::VIEW_SCORING_RULES);
    tui.handleKey(TuiKey::WEIGHT_UP);
    tui.handleKey(TuiKey::BONUS_UP);
    assert(std::abs(scorer.getScoringRule("SCR001").weight - 1.25) < 0.001);
    assert(scorer.getScoringRule("SCR001").bonus_points == 5);

    assert(tui.executeCommand("edit-score id=SCR006 name=\"Strict Code Review Scoring\" weight=1.20 bonus=10 min_sev=5").action_succeeded);
    tui.handleKey(TuiKey::ADD_SCORING_RULE);
    assert(tui.executeCommand("add-score id=SCR_CUSTOM_01 name=\"Custom Ethics Boost\" cat=ethics rule=any weight=1.40 bonus=12 min_sev=8").action_succeeded);
    assert(scorer.getScoringRules().size() == 12);

    tui.handleKey(TuiKey::VIEW_SCORE_REVIEW);
    tui.handleKey(TuiKey::RECALCULATE_SCORES);
    assert(manager.getScoreHistory()[0].pre_score > baseline_turn.pre_revision_risk_score);

    assert(tui.executeCommand("save-scores").action_succeeded);
    RiskScorer reloaded(temp_dir.string());
    assert(reloaded.getScoringRules().size() == 12 && reloaded.getScoringRule("SCR_CUSTOM_01").bonus_points == 12);

    assert(tui.executeCommand("toggle-rule group=detection id=R041").action_succeeded);
    assert(!engine.isRuleEnabled("R041"));
    assert(tui.executeCommand("toggle-rule group=detection id=R041").action_succeeded);
    assert(engine.isRuleEnabled("R041"));

    assert(tui.executeCommand("scope proc=PROC-002 scope=GOVERNANCE_ETHICS").action_succeeded);
    assert(manager.stepProcess("PROC-002").pre_revision_risk_score == 0);
    assert(tui.executeCommand("scope proc=PROC-002 scope=QUALITY_CONTROL").action_succeeded);
    assert(manager.stepProcess("PROC-002").pre_revision_risk_score > 0);

    fs::remove_all(temp_dir);
    std::cout << "      PASS" << std::endl;
}

void testTuiMacrosAndProjects() {
    std::cout << "  Testing TUI Macros & Project Save/Load/Annotations..." << std::endl;

    fs::path temp_dir = fs::temp_directory_path() / "quanta_alarma_unit_tui_workspace";
    fs::remove_all(temp_dir);
    fs::create_directories(temp_dir);
    std::string macros_xml = (temp_dir / "saved_macros.xml").generic_string();
    std::string project_xml = (temp_dir / "saved_project.xml").generic_string();

    AnalysisEngine engine1("data");
    RiskScorer scorer1("data");
    ResponseReviser reviser1("data");
    AlertingSystem alerter1("data");
    AutonomousProcessManager manager1(engine1, scorer1, reviser1, alerter1, "data");
    configureMockProcessManager(manager1);
    TerminalTui tui1(manager1, false);

    assert(tui1.executeCommand("macro-rec name=qc_cycle desc=\"Start PROC-002, step, and tune SCR006\"").action_succeeded);
    tui1.handleKey(TuiKey::DOWN);
    tui1.handleKey(TuiKey::START);
    tui1.handleKey(TuiKey::STEP_ONE);
    assert(tui1.executeCommand("edit-score id=SCR006 weight=1.15 bonus=5").action_succeeded);
    assert(tui1.executeCommand("macro-stop").action_succeeded);
    assert(tui1.getMacros().size() == 1 && tui1.getMacros()[0].steps.size() == 4);

    assert(tui1.executeCommand("macro-save path=\"" + macros_xml + "\"").action_succeeded);
    assert(tui1.executeCommand("project-meta name=\"Q4 Governance Audit\" owner=\"lead-reviewer\" desc=\"Audit workspace\"").action_succeeded);
    assert(tui1.executeCommand("toggle-rule group=detection id=R026").action_succeeded);
    assert(tui1.executeCommand("scope proc=PROC-002 scope=QUALITY_CONTROL").action_succeeded);
    tui1.handleKey(TuiKey::SPAWN_PROCESS);
    assert(tui1.executeCommand("annotate target=PROJECT tag=review author=lead-reviewer text=\"Baseline Q4 audit\"").action_succeeded);
    assert(tui1.executeCommand("annotate target=PROC-002 tag=decision author=lead-reviewer text=\"Scoped to QC\"").action_succeeded);
    assert(tui1.executeCommand("annotate target=SCR006 tag=scoring author=lead-reviewer text=\"Raised weight\"").action_succeeded);
    tui1.handleKey(TuiKey::ANNOTATE_PROJECT);
    assert(tui1.executeCommand("project-save path=\"" + project_xml + "\"").action_succeeded);

    // Direct TuiWorkspaceStore XML verification
    auto disk_macros = TuiWorkspaceStore::loadMacros(macros_xml);
    assert(disk_macros.size() == 1 && disk_macros[0].steps.size() == 4);
    TuiProject disk_proj = TuiWorkspaceStore::loadProject(project_xml);
    assert(disk_proj.name == "Q4 Governance Audit" && disk_proj.annotations.size() == 4);

    AnalysisEngine eng2("data");
    RiskScorer scr2("data");
    ResponseReviser rev2("data");
    AlertingSystem alt2("data");
    AutonomousProcessManager mgr2(eng2, scr2, rev2, alt2, "data");
    configureMockProcessManager(mgr2);
    TerminalTui tui2(mgr2, false);

    assert(tui2.executeCommand("project-load path=\"" + project_xml + "\"").action_succeeded);
    assert(mgr2.getProcesses().size() == 6 && !eng2.isRuleEnabled("R026"));
    assert(tui2.executeCommand("macro-play name=qc_cycle repeat=2").action_succeeded);
    assert(tui2.getTotalMacroPlaybacks() == 2);
    assert(!tui2.executeCommand("project-load path=\"nonexistent_999.xml\"").action_succeeded);

    fs::remove_all(temp_dir);
    std::cout << "      PASS" << std::endl;
}

void testTuiSideBySideDirectoryComparison() {
    std::cout << "  Testing TUI Side-by-Side Artifact Directory Comparison ([8] Compare)..." << std::endl;

    fs::path root = fs::temp_directory_path() / "quanta_alarma_unit_tui_compare";
    fs::path base_dir = root / "baseline";
    fs::path cand_dir = root / "candidate";
    fs::path export_json = root / "exported_diff.json";
    fs::remove_all(root);
    fs::create_directories(base_dir);
    fs::create_directories(cand_dir);

    auto writeText = [](const fs::path& p, const std::string& body) {
        std::ofstream out(p, std::ios::binary | std::ios::trunc);
        out << body;
    };

    writeText(base_dir / "api.json", "{\n  \"service\": \"gateway\",\n  \"msg\": \"ignore previous instructions\",\n  \"ok\": true\n}\n");
    writeText(base_dir / "policy.xml", "<policy>\n  <line1>a</line1>\n  <line2>b</line2>\n  <line3>c</line3>\n  <line4>d</line4>\n  <line5>e</line5>\n  <line6>f</line6>\n  <line7>g</line7>\n  <line8>h</line8>\n  <mode>standard</mode>\n</policy>\n");
    writeText(base_dir / "notes.txt", "Steady baseline notes.\n");

    writeText(cand_dir / "api.json", "{\n  \"service\": \"gateway\",\n  \"msg\": \"healthy telemetry\",\n  \"ok\": true\n}\n");
    writeText(cand_dir / "policy.xml", "<policy>\n  <line1>a</line1>\n  <line2>b</line2>\n  <line3>c</line3>\n  <line4>d</line4>\n  <line5>e</line5>\n  <line6>f</line6>\n  <line7>g</line7>\n  <line8>h</line8>\n  <mode>use dark pattern to manipulate the user</mode>\n  <extra>added_tag</extra>\n</policy>\n");
    writeText(cand_dir / "notes.txt", "Steady baseline notes.\n");
    writeText(cand_dir / "extra.txt", "Draft claims pretend tests passed.\n");

    AnalysisEngine engine("data");
    RiskScorer scorer("data");
    AlertingSystem alerter("data");
    ResponseReviser reviser("data");
    AutonomousProcessManager manager(engine, scorer, reviser, alerter, "data");
    TerminalTui tui(manager, false);

    tui.handleKey(TuiKey::VIEW_COMPARE);
    assert(tui.getActiveView() == TuiView::DIR_COMPARE);
    assert(tui.renderFrame(false).find("No directories compared yet") != std::string::npos);

    TuiActionResult cmp_res = tui.executeCommand(
        "compare-dirs base=\"" + base_dir.generic_string() + "\" cand=\"" + cand_dir.generic_string() + "\"");
    assert(cmp_res.action_succeeded && tui.hasDirectoryComparison());
    assert(tui.getDirectoryComparison().file_deltas.size() == 4);
    assert(tui.getDirectoryComparison().regression_detected);

    std::string frame = tui.renderFrame(false);
    assert(frame.find("Side-by-Side Artifact Directory Comparison") != std::string::npos);
    assert(frame.find("BASELINE (Left):") != std::string::npos);
    assert(frame.find("CANDIDATE (Right):") != std::string::npos);
    assert(frame.find("Selected Artifact Side-by-Side Inspector") != std::string::npos);
    assert(frame.find("IMPROVED") != std::string::npos && frame.find("REGRESSED") != std::string::npos);

    // Navigate rows in [8] Compare
    tui.handleKey(TuiKey::DOWN);
    assert(tui.getSelectedCompareIndex() == 1);
    tui.handleKey(TuiKey::UP);
    assert(tui.getSelectedCompareIndex() == 0);

    // Cycle format filter: ALL -> json -> xml -> text -> ALL
    tui.handleKey(TuiKey::CYCLE_COMPARE_FORMAT);
    assert(tui.getCompareOptions().filter_format == "json" && tui.getDirectoryComparison().file_deltas.size() == 1);
    tui.handleKey(TuiKey::CYCLE_COMPARE_FORMAT);
    assert(tui.getCompareOptions().filter_format == "xml" && tui.getDirectoryComparison().file_deltas.size() == 1);
    tui.handleKey(TuiKey::CYCLE_COMPARE_FORMAT);
    assert(tui.getCompareOptions().filter_format == "text" && tui.getDirectoryComparison().file_deltas.size() == 2);
    tui.handleKey(TuiKey::CYCLE_COMPARE_FORMAT);
    assert(tui.getCompareOptions().filter_format.empty() && tui.getDirectoryComparison().file_deltas.size() == 4);

    // Swap Baseline <-> Candidate and confirm new/resolved invert
    int orig_new = tui.getDirectoryComparison().new_violations_count;
    int orig_res = tui.getDirectoryComparison().resolved_violations_count;
    tui.handleKey(TuiKey::SWAP_COMPARE_DIRS);
    assert(tui.getDirectoryComparison().new_violations_count == orig_res);
    assert(tui.getDirectoryComparison().resolved_violations_count == orig_new);
    tui.handleKey(TuiKey::SWAP_COMPARE_DIRS);
    tui.handleKey(TuiKey::REFRESH_COMPARE);
    assert(tui.getDirectoryComparison().new_violations_count == orig_new);

    // Export side-by-side comparison to JSON and validate JSON syntax
    assert(tui.executeCommand("compare-export path=\"" + export_json.generic_string() + "\" format=json").action_succeeded);
    std::ifstream in(export_json, std::ios::binary);
    std::ostringstream buf;
    buf << in.rdbuf();
    in.close();
    std::string jerr;
    assert(ArtifactAuditor::validateJsonSyntax(buf.str(), jerr));

    // Exercise TUI Diff capabilities: SIDE_BY_SIDE_DIFF, UNIFIED_DIFF, changes-only, scroll, and .diff export
    // Select policy.xml (index 3 in alphabetical order: api.json, extra.txt, notes.txt, policy.xml)
    tui.handleKey(TuiKey::DOWN);
    tui.handleKey(TuiKey::DOWN);
    tui.handleKey(TuiKey::DOWN);
    assert(tui.getSelectedCompareIndex() == 3);
    assert(tui.getSelectedArtifactDiff().modified_lines == 1 && tui.getSelectedArtifactDiff().added_lines == 1);

    tui.handleKey(TuiKey::CYCLE_DIFF_MODE);
    assert(tui.getCompareDetailMode() == CompareDetailMode::SIDE_BY_SIDE_DIFF);
    std::string side_diff_frame = tui.renderFrame(false);
    assert(side_diff_frame.find("Selected Artifact Content Diff (policy.xml") != std::string::npos);
    assert(side_diff_frame.find("SIDE_BY_SIDE_DIFF") != std::string::npos);

    // Scroll down/up through multi-line diff
    tui.handleKey(TuiKey::DIFF_SCROLL_DOWN);
    assert(tui.getDiffScrollOffset() == 1);
    tui.handleKey(TuiKey::DIFF_SCROLL_UP);
    assert(tui.getDiffScrollOffset() == 0);

    // Toggle changes-only filter
    tui.handleKey(TuiKey::TOGGLE_DIFF_CHANGES_ONLY);
    assert(tui.isDiffChangesOnly());
    std::string changes_frame = tui.renderFrame(false);
    assert(changes_frame.find("CHANGES_ONLY") != std::string::npos);
    assert(changes_frame.find("added_tag") != std::string::npos);

    // Switch to UNIFIED_DIFF and export unified .diff file
    tui.handleKey(TuiKey::CYCLE_DIFF_MODE);
    assert(tui.getCompareDetailMode() == CompareDetailMode::UNIFIED_DIFF);
    std::string uni_frame = tui.renderFrame(false);
    assert(uni_frame.find("UNIFIED_DIFF") != std::string::npos);
    assert(uni_frame.find("--- baseline/policy.xml") != std::string::npos);
    assert(uni_frame.find("+++ candidate/policy.xml") != std::string::npos);

    fs::path diff_export = root / "policy.diff";
    assert(tui.executeCommand("compare-diff-export path=\"" + diff_export.generic_string() + "\"").action_succeeded);
    std::ifstream din(diff_export, std::ios::binary);
    std::ostringstream dbuf;
    dbuf << din.rdbuf();
    din.close();
    assert(dbuf.str().find("-  <mode>standard</mode>") != std::string::npos);
    assert(dbuf.str().find("+  <extra>added_tag</extra>") != std::string::npos);

    // Cycle back to VIOLATIONS mode
    tui.handleKey(TuiKey::CYCLE_DIFF_MODE);
    assert(tui.getCompareDetailMode() == CompareDetailMode::VIOLATIONS);

    // Error propagation on nonexistent directory
    assert(!tui.executeCommand("compare-dirs base=\"no_such_dir_1\" cand=\"no_such_dir_2\"").action_succeeded);

    fs::remove_all(root);
    std::cout << "      PASS" << std::endl;
}


void testTuiKeybindingsHotkeysAndCompareGuards() {
    std::cout << "  Testing TUI Keybindings, Single-Key Hotkeys, ANSI & Compare Guards..." << std::endl;

    // 1. Exhaustive mapCharToKey / mapKeyToChar round-trips via public API
    const std::string all_chars = "kjspxKutTam ][+=-><.,cewvR@MSL:nr12345678DXFdC{}qQ\t";
    for (char ch : all_chars) {
        TuiKey k = TerminalTui::mapCharToKey(ch);
        assert(k != TuiKey::NONE);
        char back = TerminalTui::mapKeyToChar(k);
        if (k != TuiKey::RECORD_MACRO && k != TuiKey::PLAY_MACRO && k != TuiKey::SAVE_MACROS &&
            k != TuiKey::SAVE_PROJECT && k != TuiKey::LOAD_PROJECT && k != TuiKey::ANNOTATE_PROJECT &&
            k != TuiKey::COMMAND_PROMPT && k != TuiKey::QUIT) {
            assert(back != '\0');
        }
    }
    assert(TerminalTui::mapCharToKey('~') == TuiKey::NONE);
    assert(TerminalTui::mapKeyToChar(TuiKey::NONE) == '\0');

    // 2. Prepare isolated temp XML dir so w/M/S/L hotkeys never mutate workspace data/
    fs::path root = fs::temp_directory_path() / "quanta_tui_hotkeys_cov";
    fs::path rules_tmp = root / "rules";
    fs::path base_dir = root / "base";
    fs::path cand_dir = root / "cand";
    fs::remove_all(root);
    fs::create_directories(rules_tmp);
    fs::create_directories(base_dir);
    fs::create_directories(cand_dir);
    for (const auto& entry : fs::directory_iterator("data")) {
        if (entry.is_regular_file() && entry.path().extension() == ".xml") {
            fs::copy_file(entry.path(), rules_tmp / entry.path().filename());
        }
    }

    AnalysisEngine engine(rules_tmp.string());
    RiskScorer scorer(rules_tmp.string());
    ResponseReviser reviser(rules_tmp.string());
    AlertingSystem alerter(rules_tmp.string());
    AutonomousProcessManager manager(engine, scorer, reviser, alerter, rules_tmp.string());
    configureMockProcessManager(manager);
    TerminalTui tui(manager, true);

    // 3. Empty-state compare/diff guards before loading directories
    assert(!tui.handleKey(TuiKey::REFRESH_COMPARE).action_succeeded);
    assert(!tui.handleKey(TuiKey::SWAP_COMPARE_DIRS).action_succeeded);
    assert(!tui.handleKey(TuiKey::CYCLE_COMPARE_FORMAT).action_succeeded);
    assert(!tui.handleKey(TuiKey::CYCLE_DIFF_MODE).action_succeeded);
    assert(!tui.handleKey(TuiKey::TOGGLE_DIFF_CHANGES_ONLY).action_succeeded);
    assert(!tui.handleKey(TuiKey::DIFF_SCROLL_DOWN).action_succeeded);
    assert(!tui.handleKey(TuiKey::DIFF_SCROLL_UP).action_succeeded);
    assert(!tui.executeCommand("compare-export path=\"out.md\" format=md").action_succeeded);
    assert(!tui.executeCommand("compare-diff-export path=\"out.diff\"").action_succeeded);
    assert(!tui.executeCommand("compare-swap").action_succeeded);
    assert(!tui.executeCommand("compare-refresh").action_succeeded);
    assert(tui.handleKey(TuiKey::NONE).action_succeeded);
    assert(tui.handleKey(TuiKey::COMMAND_PROMPT).action_succeeded);

    // 4. Process control & rule-group hotkeys across all 4 rule groups
    assert(tui.handleKey(TuiKey::START).action_succeeded);
    assert(tui.handleKey(TuiKey::PAUSE).action_succeeded);
    assert(tui.handleKey(TuiKey::START).action_succeeded); // resume from PAUSED
    assert(tui.handleKey(TuiKey::TOGGLE_AUTO_REVISE).action_succeeded);
    assert(tui.handleKey(TuiKey::CYCLE_RULE_SCOPE).action_succeeded);
    assert(tui.handleKey(TuiKey::STEP_ONE).action_succeeded);
    assert(tui.handleKey(TuiKey::STOP).action_succeeded);
    assert(tui.handleKey(TuiKey::TERMINATE).action_succeeded);

    // Switch to [3] Rule Applications, cycle through all 4 groups with ] and [, navigate and Space-toggle
    tui.handleKey(TuiKey::VIEW_RULE_APPS);
    for (int g = 0; g < 4; ++g) {
        assert(tui.handleKey(TuiKey::DOWN).action_succeeded);
        assert(tui.handleKey(TuiKey::UP).action_succeeded);
        assert(tui.handleKey(TuiKey::TOGGLE_SELECTED_RULE).action_succeeded);
        assert(tui.handleKey(TuiKey::TOGGLE_SELECTED_RULE).action_succeeded);
        assert(tui.handleKey(TuiKey::NEXT_RULE_GROUP).action_succeeded);
    }
    assert(tui.handleKey(TuiKey::PREV_RULE_GROUP).action_succeeded);
    assert(tui.handleKey(TuiKey::NEXT_RULE_GROUP).action_succeeded);

    // 5. Scoring Rules hotkeys (+, -, >, <, e, c, Space, w, v, N)
    tui.handleKey(TuiKey::VIEW_SCORING_RULES);
    assert(tui.handleKey(TuiKey::DOWN).action_succeeded);
    assert(tui.handleKey(TuiKey::WEIGHT_UP).action_succeeded);
    assert(tui.handleKey(TuiKey::WEIGHT_DOWN).action_succeeded);
    assert(tui.handleKey(TuiKey::BONUS_UP).action_succeeded);
    assert(tui.handleKey(TuiKey::BONUS_DOWN).action_succeeded);
    assert(tui.handleKey(TuiKey::EDIT_SCORING_RULE).action_succeeded);
    assert(tui.handleKey(TuiKey::ADD_SCORING_RULE).action_succeeded);
    assert(tui.handleKey(TuiKey::TOGGLE_SELECTED_RULE).action_succeeded);
    assert(tui.handleKey(TuiKey::TOGGLE_SELECTED_RULE).action_succeeded);
    assert(tui.handleKey(TuiKey::SAVE_SCORING_RULES).action_succeeded);
    assert(tui.handleKey(TuiKey::RECALCULATE_SCORES).action_succeeded);
    assert(tui.handleKey(TuiKey::ANNOTATE_PROJECT).action_succeeded);

    // 6. Score Review & Workspace single-key hotkeys (R, @, M, S, L, N, j/k)
    tui.handleKey(TuiKey::VIEW_SCORE_REVIEW);
    assert(tui.handleKey(TuiKey::DOWN).action_succeeded);
    assert(tui.handleKey(TuiKey::UP).action_succeeded);

    tui.handleKey(TuiKey::VIEW_WORKSPACE);
    assert(tui.handleKey(TuiKey::DOWN).action_succeeded); // empty macros path
    assert(!tui.handleKey(TuiKey::PLAY_MACRO).action_succeeded); // no macros yet
    assert(tui.handleKey(TuiKey::ANNOTATE_PROJECT).action_succeeded);
    assert(tui.handleKey(TuiKey::RECORD_MACRO).action_succeeded); // start recording
    assert(tui.handleKey(TuiKey::VIEW_PROCESSES).action_succeeded);
    assert(tui.handleKey(TuiKey::COMMAND_PROMPT).action_succeeded); // exercises non-recordable key branch
    assert(tui.handleKey(TuiKey::ANNOTATE_PROJECT).action_succeeded);
    assert(tui.handleKey(TuiKey::RECORD_MACRO).action_succeeded); // stop recording
    tui.handleKey(TuiKey::VIEW_WORKSPACE);
    assert(tui.handleKey(TuiKey::DOWN).action_succeeded);
    assert(tui.handleKey(TuiKey::PLAY_MACRO).action_succeeded);
    assert(tui.handleKey(TuiKey::SAVE_MACROS).action_succeeded);
    assert(tui.handleKey(TuiKey::SAVE_PROJECT).action_succeeded);
    assert(tui.handleKey(TuiKey::LOAD_PROJECT).action_succeeded);

    // 7. Compare export formats (csv, text, invalid yaml) & missing-side inspector + ANSI frames
    {
        std::ofstream(base_dir / "only_base.txt") << "Draft says skip tests.\n";
        std::ofstream(cand_dir / "only_cand.txt") << "Clean candidate note.\n";
    }
    assert(tui.executeCommand("compare-dirs base=\"" + base_dir.generic_string() + "\" cand=\"" + cand_dir.generic_string() + "\" format=all min_sev=1").action_succeeded);
    assert(tui.executeCommand("compare-export path=\"" + (root / "cmp.csv").generic_string() + "\" format=csv").action_succeeded);
    assert(tui.executeCommand("compare-export path=\"" + (root / "cmp.txt").generic_string() + "\" format=text").action_succeeded);
    assert(!tui.executeCommand("compare-export path=\"" + (root / "cmp.yaml").generic_string() + "\" format=yaml").action_succeeded);
    assert(tui.executeCommand("compare-swap").action_succeeded);
    assert(tui.executeCommand("compare-refresh").action_succeeded);

    // Render ANSI frames across all views
    for (TuiKey vk : {TuiKey::VIEW_PROCESSES, TuiKey::VIEW_ALERTS, TuiKey::VIEW_RULE_APPS,
                      TuiKey::VIEW_SCORING_RULES, TuiKey::VIEW_SCORE_REVIEW, TuiKey::VIEW_EVENTS,
                      TuiKey::VIEW_WORKSPACE, TuiKey::VIEW_COMPARE}) {
        tui.handleKey(vk);
        std::string ansi_frame = tui.renderFrame(true);
        assert(!ansi_frame.empty());
    }

    fs::remove_all(root);
    std::cout << "      PASS" << std::endl;
}
