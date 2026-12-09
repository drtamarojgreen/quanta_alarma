#include "alerting/AlertingSystem.h"
#include "analysis/AnalysisEngine.h"
#include "analysis/ResponseReviser.h"
#include "app/ProcessManager.h"
#include "app/TerminalTui.h"
#include "cpp/util/sdd_card.h"
#include "mocks/MockLlmService.h"
#include "scoring/RiskScorer.h"

#include <cmath>
#include <filesystem>
#include <string>
#include <vector>

namespace fs = std::filesystem;

SDD_CARD(tui_macros_and_projects_verification) {
    const std::string rules_dir = ctx.repoPath(ctx.given("RulesDir"));
    const std::string macro_name = ctx.given("MacroName");
    const std::string macro_desc = ctx.given("MacroDesc");
    const std::string project_name = ctx.given("ProjectName");
    const std::string project_author = ctx.given("ProjectAuthor");
    const std::string project_desc = ctx.given("ProjectDesc");
    const int replay_count = ctx.givenInt("ReplayCount");
    const std::string edit_score_cmd = ctx.given("EditScoreCmd");
    const std::string toggle_rule_id = ctx.given("ToggleRuleId");
    const std::string target_proc_id = ctx.given("TargetProcId");
    const std::string target_scope = ctx.given("TargetScope");
    const std::string scoring_rule_id = ctx.given("ScoringRuleId");
    const std::vector<std::string> annotations = ctx.givenIndexed("Annotation_");

    fs::path temp_dir = fs::path("tui_workspace");
    fs::create_directories(temp_dir);
    std::string macro_file = (temp_dir / "sdd_macros.xml").generic_string();
    std::string project_file = (temp_dir / "sdd_project.xml").generic_string();

    quanta::AnalysisEngine eng1(rules_dir);
    quanta::RiskScorer scr1(rules_dir);
    quanta::ResponseReviser rev1(rules_dir);
    quanta::AlertingSystem alt1(rules_dir);
    quanta::AutonomousProcessManager mgr1(eng1, scr1, rev1, alt1, rules_dir);
    quanta::configureMockProcessManager(mgr1);
    quanta::TerminalTui tui1(mgr1, false);

    tui1.executeCommand("macro-rec name=" + macro_name + " desc=\"" + macro_desc + "\"");
    tui1.handleKey(quanta::TuiKey::DOWN);
    tui1.handleKey(quanta::TuiKey::START);
    tui1.handleKey(quanta::TuiKey::STEP_ONE);
    tui1.executeCommand(edit_score_cmd);
    quanta::TuiMacro recorded = tui1.stopMacroRecording();

    tui1.saveMacrosToFile(macro_file);
    tui1.setProjectMetadata(project_name, project_author, project_desc);
    tui1.executeCommand("toggle-rule group=detection id=" + toggle_rule_id);
    tui1.executeCommand("scope proc=" + target_proc_id + " scope=" + target_scope);
    for (const auto& ann : annotations) {
        size_t p1 = ann.find('|');
        size_t p2 = (p1 == std::string::npos) ? std::string::npos : ann.find('|', p1 + 1);
        if (p1 != std::string::npos && p2 != std::string::npos) {
            tui1.addProjectAnnotation(
                ann.substr(0, p1),
                ann.substr(p1 + 1, p2 - p1 - 1),
                project_author,
                ann.substr(p2 + 1));
        }
    }
    tui1.saveProjectToFile(project_file);

    quanta::AnalysisEngine eng2(rules_dir);
    quanta::RiskScorer scr2(rules_dir);
    quanta::ResponseReviser rev2(rules_dir);
    quanta::AlertingSystem alt2(rules_dir);
    quanta::AutonomousProcessManager mgr2(eng2, scr2, rev2, alt2, rules_dir);
    quanta::configureMockProcessManager(mgr2);
    quanta::TerminalTui tui2(mgr2, false);

    tui2.loadProjectFromFile(project_file);
    tui2.loadMacrosFromFile(macro_file);
    int replayed_steps = tui2.playMacro(macro_name, replay_count);
    tui2.handleKey(quanta::TuiKey::VIEW_WORKSPACE);
    std::string ws_frame = tui2.renderFrame(false);

    int weight_hundredths = static_cast<int>(std::round(scr2.getScoringRule(scoring_rule_id).weight * 100.0));

    ctx.actual("MacroStepsRecorded", recorded.steps.size());
    ctx.actual("MacroStepsReplayed", replayed_steps);
    ctx.actual("ProjectAnnotationsPersisted", tui2.getProject().annotations.size());
    ctx.actual("RestoredProjectName", tui2.getProject().name);
    ctx.actual("RestoredRuleDisabled", !eng2.isRuleEnabled(toggle_rule_id));
    ctx.actual("RestoredProcessScope", quanta::ruleScopeToString(mgr2.getProcess(target_proc_id).rule_scope));
    ctx.actual("RestoredScoringBonus", scr2.getScoringRule(scoring_rule_id).bonus_points);
    ctx.actual("RestoredScoringWeightHundredths", weight_hundredths);
    ctx.actual("WorkspaceFrameShowsMacro", ws_frame.find(macro_name) != std::string::npos);
    ctx.actual("WorkspaceFrameShowsLastAnnotation", ws_frame.find("ANN-003") != std::string::npos);
}
