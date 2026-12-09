#include "app/TerminalTui.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace quanta {

namespace {

constexpr double TUI_WEIGHT_STEP = 0.25;
constexpr double TUI_EDIT_WEIGHT_DELTA = 0.15;
constexpr double TUI_MAX_WEIGHT = 5.0;
constexpr double TUI_ROUNDING_SCALE = 100.0;
constexpr int TUI_BONUS_STEP = 5;
constexpr int TUI_EDIT_BONUS_DELTA = 3;
constexpr int TUI_MAX_BONUS = 50;
constexpr double TUI_NEW_RULE_WEIGHT = 1.25;
constexpr int TUI_NEW_RULE_BONUS = 5;
constexpr int TUI_NEW_RULE_MIN_SEVERITY = 6;
constexpr int TUI_RULE_GROUP_COUNT = 4;

} // namespace

bool TerminalTui::handleNavigationAndViewKey(TuiKey key) {
    if (key == TuiKey::UP || key == TuiKey::DOWN) {
        int dir = (key == TuiKey::UP) ? -1 : 1;
        auto moveIdx = [&](size_t& idx, size_t sz) {
            if (dir < 0 && idx > 0) idx--;
            if (dir > 0 && sz > 0 && idx + 1 < sz) idx++;
        };
        if (active_view_ == TuiView::RULE_APPLICATIONS) {
            moveIdx(selected_rule_index_, currentRuleGroupSize());
            status_message_ = "Selected " + ruleGroupToString(active_rule_group_) + " rule " + selectedRuleIdInGroup();
        } else if (active_view_ == TuiView::SCORING_RULES) {
            moveIdx(selected_scoring_index_, manager_.getScorer().getScoringRules().size());
            status_message_ = "Selected scoring rule " + selectedScoringRuleId();
        } else if (active_view_ == TuiView::SCORE_REVIEW) {
            moveIdx(selected_score_index_, manager_.getScoreHistory().size());
            status_message_ = "Selected score snapshot #" + std::to_string(selected_score_index_ + 1);
        } else if (active_view_ == TuiView::WORKSPACE) {
            moveIdx(selected_macro_index_, macros_.size());
            status_message_ = macros_.empty() ? "Workspace: no macros yet" : ("Selected macro " + selectedMacroName());
        } else if (active_view_ == TuiView::DIR_COMPARE) {
            moveIdx(selected_compare_index_, dir_comparison_.file_deltas.size());
            updateSelectedArtifactDiff();
            status_message_ = dir_comparison_.file_deltas.empty()
                ? "Compare: no directories loaded (:compare-dirs base=... cand=...)"
                : ("Compare artifact: " + dir_comparison_.file_deltas[selected_compare_index_].relative_path);
        } else {
            moveIdx(selected_index_, manager_.getProcesses().size());
            status_message_ = "Selected " + selectedProcessId();
        }
        return true;
    }

    auto switchView = [&](TuiView v, const std::string& msg) {
        active_view_ = v;
        visited_views_.insert(v);
        status_message_ = msg;
        return true;
    };
    switch (key) {
        case TuiKey::VIEW_PROCESSES: return switchView(TuiView::PROCESSES, "View: Autonomous Processes");
        case TuiKey::VIEW_ALERTS: return switchView(TuiView::ALERTS, "View: Live XML Alerts");
        case TuiKey::VIEW_RULE_APPS: return switchView(TuiView::RULE_APPLICATIONS, "View: Rule Applications Selector");
        case TuiKey::VIEW_SCORING_RULES: return switchView(TuiView::SCORING_RULES, "View: Scoring Rules Workbench");
        case TuiKey::VIEW_SCORE_REVIEW: return switchView(TuiView::SCORE_REVIEW, "View: Score Review & Breakdown");
        case TuiKey::VIEW_EVENTS: return switchView(TuiView::EVENTS, "View: Process & Rule Event Audit");
        case TuiKey::VIEW_WORKSPACE: return switchView(TuiView::WORKSPACE, "View: Workspace (Macros & Projects)");
        case TuiKey::VIEW_COMPARE: return switchView(TuiView::DIR_COMPARE, "View: Side-by-Side Artifact Directory Comparison");
        default: return false;
    }
}

bool TerminalTui::handleProcessKey(TuiKey key) {
    if (key == TuiKey::START) {
        std::string pid = selectedProcessId();
        if (manager_.getProcess(pid).state == ProcessState::PAUSED) {
            manager_.resumeProcess(pid);
            status_message_ = "Resumed " + pid;
        } else {
            manager_.startProcess(pid);
            status_message_ = "Started " + pid;
        }
        return true;
    }
    if (key == TuiKey::PAUSE) { std::string pid = selectedProcessId(); manager_.pauseProcess(pid); status_message_ = "Paused " + pid; return true; }
    if (key == TuiKey::STOP) { std::string pid = selectedProcessId(); manager_.stopProcess(pid); status_message_ = "Stopped " + pid; return true; }
    if (key == TuiKey::TERMINATE) { std::string pid = selectedProcessId(); manager_.terminateProcess(pid); status_message_ = "Terminated " + pid; return true; }
    if (key == TuiKey::RELEASE_QUARANTINE) {
        std::string pid = selectedProcessId();
        manager_.releaseQuarantine(pid);
        status_message_ = "Released " + pid + " from quarantine (state: PAUSED)";
        return true;
    }
    if (key == TuiKey::STEP_ONE) {
        std::string pid = selectedProcessId();
        PipelineResult pr = manager_.stepProcess(pid);
        selected_score_index_ = manager_.getScoreHistory().empty() ? 0 : manager_.getScoreHistory().size() - 1;
        std::ostringstream oss;
        oss << "Stepped " << pid << ": pre=" << pr.pre_revision_risk_score << " -> post=" << pr.post_revision_risk_score;
        status_message_ = oss.str();
        return true;
    }
    if (key == TuiKey::STEP_ALL) {
        int ran = manager_.stepAllRunning();
        if (!manager_.getScoreHistory().empty()) selected_score_index_ = manager_.getScoreHistory().size() - 1;
        status_message_ = "Stepped " + std::to_string(ran) + " running autonomous process(es)";
        return true;
    }
    if (key == TuiKey::TOGGLE_AUTO_REVISE) {
        std::string pid = selectedProcessId();
        manager_.toggleAutoRevise(pid);
        status_message_ = "Set auto_revise=" + std::string(manager_.getProcess(pid).auto_revise ? "ON" : "OFF") + " on " + pid;
        return true;
    }
    if (key == TuiKey::SPAWN_PROCESS) {
        std::string pid = manager_.spawnNextWorker();
        selected_index_ = manager_.getProcesses().size() - 1;
        status_message_ = "Spawned " + pid + " (" + manager_.getProcess(pid).name + ")";
        return true;
    }
    return false;
}

bool TerminalTui::handleRuleAndScoringKey(TuiKey key) {
    if (key == TuiKey::CYCLE_RULE_SCOPE) {
        std::string pid = selectedProcessId();
        manager_.cycleProcessRuleScope(pid);
        status_message_ = "Rule scope on " + pid + " -> " + ruleScopeToString(manager_.getProcess(pid).rule_scope);
        return true;
    }
    if (key == TuiKey::NEXT_RULE_GROUP || key == TuiKey::PREV_RULE_GROUP) {
        int idx = static_cast<int>(active_rule_group_);
        idx = (key == TuiKey::NEXT_RULE_GROUP) ? ((idx + 1) % TUI_RULE_GROUP_COUNT) : ((idx + TUI_RULE_GROUP_COUNT - 1) % TUI_RULE_GROUP_COUNT);
        active_rule_group_ = static_cast<RuleGroupTab>(idx);
        selected_rule_index_ = 0;
        status_message_ = "Rule Applications group: " + ruleGroupToString(active_rule_group_);
        return true;
    }
    if (key == TuiKey::TOGGLE_SELECTED_RULE) {
        if (active_view_ == TuiView::SCORING_RULES) {
            std::string sid = selectedScoringRuleId();
            manager_.toggleRuleApplication("scoring", sid);
            status_message_ = "Scoring rule " + sid + " -> " + (manager_.getScorer().getScoringRule(sid).enabled ? "ENABLED" : "DISABLED");
        } else {
            std::string grp = ruleGroupToString(active_rule_group_);
            std::string rid = selectedRuleIdInGroup();
            manager_.toggleRuleApplication(grp, rid);
            status_message_ = "Toggled " + grp + " rule " + rid;
        }
        return true;
    }
    if (key == TuiKey::WEIGHT_UP || key == TuiKey::WEIGHT_DOWN) {
        std::string sid = selectedScoringRuleId();
        manager_.adjustScoringRuleWeight(sid, (key == TuiKey::WEIGHT_UP) ? TUI_WEIGHT_STEP : -TUI_WEIGHT_STEP);
        std::ostringstream oss;
        oss << "Scoring rule " << sid << " weight -> " << std::fixed << std::setprecision(2)
            << manager_.getScorer().getScoringRule(sid).weight;
        status_message_ = oss.str();
        return true;
    }
    if (key == TuiKey::BONUS_UP || key == TuiKey::BONUS_DOWN) {
        std::string sid = selectedScoringRuleId();
        manager_.adjustScoringRuleBonus(sid, (key == TuiKey::BONUS_UP) ? TUI_BONUS_STEP : -TUI_BONUS_STEP);
        status_message_ = "Scoring rule " + sid + " bonus -> " + std::to_string(manager_.getScorer().getScoringRule(sid).bonus_points);
        return true;
    }
    if (key == TuiKey::ADD_SCORING_RULE) {
        const auto& loaded_rules = manager_.getScorer().getScoringRules();
        std::string target_cat = "any";
        std::string owner = "tui-operator";
        if (!loaded_rules.empty()) {
            const auto& base = loaded_rules[static_cast<size_t>(custom_scoring_counter_ - 1) % loaded_rules.size()];
            target_cat = base.target_category;
            owner = base.owner;
        }
        std::ostringstream id_ss;
        id_ss << "SCR_TUI_" << std::setw(2) << std::setfill('0') << custom_scoring_counter_++;
        ScoringRule rule{id_ss.str(), "Custom " + target_cat + " Escalator", target_cat, "any",
                         TUI_NEW_RULE_WEIGHT, TUI_NEW_RULE_BONUS, TUI_NEW_RULE_MIN_SEVERITY,
                         true, owner, "Added interactively via TUI from active XML rule taxonomy.",
                         manager_.getRulesDir() + "/scoring_rules.xml"};
        manager_.addScoringRule(rule);
        selected_scoring_index_ = manager_.getScorer().getScoringRules().size() - 1;
        active_view_ = TuiView::SCORING_RULES;
        visited_views_.insert(active_view_);
        status_message_ = "Added scoring rule " + rule.id + " (" + rule.name + ")";
        return true;
    }
    if (key == TuiKey::EDIT_SCORING_RULE) {
        std::string sid = selectedScoringRuleId();
        ScoringRule edited = manager_.getScorer().getScoringRule(sid);
        edited.weight = std::min(TUI_MAX_WEIGHT, std::round((edited.weight + TUI_EDIT_WEIGHT_DELTA) * TUI_ROUNDING_SCALE) / TUI_ROUNDING_SCALE);
        edited.bonus_points = std::min(TUI_MAX_BONUS, edited.bonus_points + TUI_EDIT_BONUS_DELTA);
        if (edited.rationale.find("[TUI-edited]") == std::string::npos) edited.rationale += " [TUI-edited]";
        manager_.updateScoringRule(sid, edited);
        status_message_ = "Edited scoring rule " + sid;
        return true;
    }
    if (key == TuiKey::SAVE_SCORING_RULES) { manager_.saveScoringRules(); status_message_ = "Saved scoring rules XML"; return true; }
    if (key == TuiKey::RECALCULATE_SCORES) {
        int updated = manager_.recalculateScoreHistory();
        status_message_ = "Recalculated scores (" + std::to_string(updated) + " snapshot(s) updated)";
        return true;
    }
    if (key == TuiKey::RELOAD_XML) { manager_.reloadXmlRules(); status_message_ = "Hot-reloaded XML rules"; return true; }
    return false;
}

bool TerminalTui::handleWorkspaceKey(TuiKey key, bool& keep_running) {
    if (key == TuiKey::RECORD_MACRO) {
        if (!is_recording_macro_) {
            std::string mname = "macro_" + std::to_string(auto_macro_counter_++);
            startMacroRecording(mname, "Interactive TUI recorded macro");
            status_message_ = "Recording macro '" + mname + "'...";
        } else {
            TuiMacro saved = stopMacroRecording();
            status_message_ = "Stored macro '" + saved.name + "' (" + std::to_string(saved.steps.size()) + " step(s))";
        }
        return true;
    }
    if (key == TuiKey::PLAY_MACRO) {
        std::string mname = selectedMacroName();
        int steps = playMacro(mname, 1);
        status_message_ = "Played macro '" + mname + "' (" + std::to_string(steps) + " step(s))";
        return true;
    }
    if (key == TuiKey::SAVE_MACROS) {
        std::string path = project_.file_path.empty() ? (manager_.getRulesDir() + "/tui_macros.xml") : (project_.file_path + ".macros.xml");
        saveMacrosToFile(path);
        status_message_ = "Saved macros to " + path;
        return true;
    }
    if (key == TuiKey::SAVE_PROJECT || key == TuiKey::LOAD_PROJECT) {
        std::string path = project_.file_path.empty() ? (manager_.getRulesDir() + "/quanta_project.xml") : project_.file_path;
        if (key == TuiKey::SAVE_PROJECT) { saveProjectToFile(path); status_message_ = "Saved project to " + path; }
        else { loadProjectFromFile(path); status_message_ = "Loaded project from " + path; }
        return true;
    }
    if (key == TuiKey::ANNOTATE_PROJECT) {
        std::string target = (active_view_ == TuiView::SCORING_RULES) ? selectedScoringRuleId()
                           : (active_view_ == TuiView::PROCESSES) ? selectedProcessId() : "PROJECT";
        std::string ann_id = addProjectAnnotation(target, "review", project_.owner, "Operator checkpoint on " + target);
        status_message_ = "Added annotation " + ann_id + " on " + target;
        return true;
    }
    if (key == TuiKey::REFRESH_COMPARE) {
        refreshArtifactComparison();
        return true;
    }
    if (key == TuiKey::SWAP_COMPARE_DIRS) {
        swapArtifactComparisonDirs();
        return true;
    }
    if (key == TuiKey::CYCLE_COMPARE_FORMAT) {
        cycleCompareFormatFilter();
        return true;
    }
    if (key == TuiKey::CYCLE_DIFF_MODE) {
        cycleCompareDetailMode();
        return true;
    }
    if (key == TuiKey::TOGGLE_DIFF_CHANGES_ONLY) {
        toggleDiffChangesOnly();
        return true;
    }
    if (key == TuiKey::DIFF_SCROLL_UP || key == TuiKey::DIFF_SCROLL_DOWN) {
        scrollCompareDiff((key == TuiKey::DIFF_SCROLL_UP) ? -1 : 1);
        return true;
    }
    if (key == TuiKey::COMMAND_PROMPT) { status_message_ = "Command mode ready (:compare-dirs, :add-score, :edit-score, :macro-*, :project-*, :annotate)"; return true; }
    if (key == TuiKey::QUIT) { status_message_ = "Exiting QuantaAlarma TUI."; keep_running = false; return true; }
    return false;
}

TuiActionResult TerminalTui::handleKey(TuiKey key) {
    TuiActionResult res;
    if (key == TuiKey::NONE) { res.status_message = status_message_; return res; }
    commands_handled_++;

    try {
        clampSelections();
        bool handled = handleNavigationAndViewKey(key) ||
                       handleProcessKey(key) ||
                       handleRuleAndScoringKey(key) ||
                       handleWorkspaceKey(key, res.keep_running);
        (void)handled;
        if (is_recording_macro_ && !is_playing_macro_ && isRecordableKey(key)) {
            active_recording_.steps.push_back({"key", std::string(1, mapKeyToChar(key))});
        }
    } catch (const std::exception& e) {
        res.action_succeeded = false;
        status_message_ = std::string("Action blocked: ") + e.what();
    }
    res.status_message = status_message_;
    return res;
}

} // namespace quanta
