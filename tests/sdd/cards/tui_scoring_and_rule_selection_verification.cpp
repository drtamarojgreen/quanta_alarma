#include "alerting/AlertingSystem.h"
#include "analysis/AnalysisEngine.h"
#include "analysis/ResponseReviser.h"
#include "app/ProcessManager.h"
#include "app/TerminalTui.h"
#include "cpp/util/sdd_card.h"
#include "mocks/MockLlmService.h"
#include "scoring/RiskScorer.h"

#include <filesystem>
#include <sstream>
#include <string>

namespace fs = std::filesystem;

SDD_CARD(tui_scoring_and_rule_selection_verification) {
    const std::string src_rules_dir = ctx.repoPath(ctx.given("RulesDir"));
    const std::string proc_id = ctx.given("TargetProcId");
    const std::string tui_script = ctx.given("TuiScript");
    const std::string scope_primary = ctx.given("ScopePrimary");
    const std::string scope_secondary = ctx.given("ScopeSecondary");
    const std::string toggle_rule_id = ctx.given("ToggleRuleId");
    const std::string expected_banner = ctx.given("ExpectedBanner");

    fs::path temp_dir = fs::path("tui_scoring_rules");
    fs::create_directories(temp_dir);
    for (const auto& entry : fs::directory_iterator(src_rules_dir)) {
        if (entry.is_regular_file() && entry.path().extension() == ".xml") {
            fs::copy_file(entry.path(), temp_dir / entry.path().filename());
        }
    }

    quanta::AnalysisEngine engine(temp_dir.string());
    quanta::RiskScorer scorer(temp_dir.string());
    quanta::ResponseReviser reviser(temp_dir.string());
    quanta::AlertingSystem alerter(temp_dir.string());
    quanta::AutonomousProcessManager manager(engine, scorer, reviser, alerter, temp_dir.string());
    quanta::configureMockProcessManager(manager);
    quanta::TerminalTui tui(manager, false);

    manager.startProcess(proc_id);
    quanta::PipelineResult pre_edit_turn = manager.stepProcess(proc_id);
    int baseline_score = pre_edit_turn.pre_revision_risk_score;

    std::ostringstream out;
    tui.runScripted(tui_script, out, false);

    int recalc_score = manager.getScoreHistory()[0].pre_score;
    int score_recalc_delta = recalc_score - baseline_score;

    quanta::RiskScorer disk_scorer(temp_dir.string());

    tui.executeCommand("scope proc=" + proc_id + " scope=" + scope_primary);
    int qc_scope_score = manager.stepProcess(proc_id).pre_revision_risk_score;
    if (manager.getProcess(proc_id).state == quanta::ProcessState::QUARANTINED) {
        manager.releaseQuarantine(proc_id);
        manager.resumeProcess(proc_id);
    }
    tui.executeCommand("scope proc=" + proc_id + " scope=" + scope_secondary);
    int gov_scope_score = manager.stepProcess(proc_id).pre_revision_risk_score;
    int scope_delta = qc_scope_score - gov_scope_score;

    tui.executeCommand("toggle-rule group=detection id=" + toggle_rule_id);
    bool toggled_off = !engine.isRuleEnabled(toggle_rule_id);
    tui.executeCommand("toggle-rule group=detection id=" + toggle_rule_id);
    bool toggled_back_on = engine.isRuleEnabled(toggle_rule_id);

    ctx.actual("PersistedScoringRulesCount", disk_scorer.getScoringRules().size());
    ctx.actual("ScoreRecalcDeltaPoints", score_recalc_delta);
    ctx.actual("RuleApplicationScopeDelta", scope_delta);
    ctx.actual("SecondaryScopeScore", gov_scope_score);
    ctx.actual("RuleToggleOffWorked", toggled_off);
    ctx.actual("RuleToggleBackOnWorked", toggled_back_on);
    ctx.actual("ScoreReviewBannerRendered", out.str().find(expected_banner) != std::string::npos);
}
