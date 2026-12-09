#include "app/TerminalTui.h"
#include "app/ConfigManager.h"
#include <algorithm>
#include <iomanip>
#include <map>
#include <sstream>

#ifndef _WIN32
#include <sys/ioctl.h>
#include <unistd.h>
#endif

namespace quanta {

namespace {

constexpr int RISK_BAND_CRITICAL = 85;
constexpr int RISK_BAND_HIGH = 51;
constexpr int RISK_BAND_MEDIUM = 25;
constexpr size_t ELLIPSIS_LEN = 3;
constexpr int MIN_TERMINAL_COLS = 80;
constexpr int DEFAULT_TERMINAL_COLS = 114;
constexpr size_t ALERTS_VISIBLE_ROWS = 12;
constexpr size_t RULES_VISIBLE_ROWS = 12;
constexpr size_t SCORES_VISIBLE_ROWS = 10;
constexpr size_t EVENTS_VISIBLE_ROWS = 14;
constexpr size_t ANNOTATIONS_VISIBLE_ROWS = 6;
constexpr size_t SCORE_RULE_PREVIEW_LIMIT = 3;
constexpr size_t SCORE_RULES_COL_WIDTH = 24;

} // namespace

std::string TerminalTui::colorize(const std::string& text, const std::string& ansi_code, bool use_ansi) const {
    return use_ansi ? (ansi_code + text + ansi::RESET) : text;
}

std::string TerminalTui::formatStateBadge(ProcessState state, bool use_ansi) const {
    std::string label = padOrTruncate(processStateToString(state), 11);
    switch (state) {
        case ProcessState::RUNNING: return colorize(label, ansi::GREEN, use_ansi);
        case ProcessState::PAUSED: return colorize(label, ansi::YELLOW, use_ansi);
        case ProcessState::QUARANTINED: return colorize(label, std::string(ansi::BOLD) + ansi::MAGENTA, use_ansi);
        case ProcessState::TERMINATED: return colorize(label, ansi::RED, use_ansi);
        case ProcessState::STOPPED: return colorize(label, ansi::DIM, use_ansi);
    }
    return label;
}

std::string TerminalTui::formatRiskBadge(int score, bool use_ansi) const {
    std::ostringstream oss;
    oss << std::setw(3) << score;
    if (score >= RISK_BAND_CRITICAL) return colorize(oss.str(), std::string(ansi::BOLD) + ansi::RED, use_ansi);
    if (score >= RISK_BAND_HIGH) return colorize(oss.str(), ansi::RED, use_ansi);
    if (score >= RISK_BAND_MEDIUM) return colorize(oss.str(), ansi::YELLOW, use_ansi);
    return colorize(oss.str(), ansi::GREEN, use_ansi);
}

std::string TerminalTui::padOrTruncate(const std::string& s, size_t width) {
    if (s.size() == width) return s;
    if (s.size() > width) return (width <= ELLIPSIS_LEN) ? s.substr(0, width) : (s.substr(0, width - ELLIPSIS_LEN) + "...");
    return s + std::string(width - s.size(), ' ');
}

std::string TerminalTui::joinIds(const std::vector<std::string>& ids, size_t max_items) {
    if (ids.empty()) return "none";
    std::ostringstream oss;
    size_t limit = std::min(ids.size(), max_items);
    for (size_t i = 0; i < limit; ++i) {
        if (i > 0) oss << ",";
        oss << ids[i];
    }
    if (ids.size() > max_items) oss << "+" << (ids.size() - max_items);
    return oss.str();
}

int TerminalTui::detectTerminalWidth() {
#ifndef _WIN32
    winsize ws{};
    if (isatty(STDOUT_FILENO) == 1 && ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col >= MIN_TERMINAL_COLS) {
        return static_cast<int>(ws.ws_col);
    }
#endif
    return DEFAULT_TERMINAL_COLS;
}

std::string TerminalTui::renderFrame(bool use_ansi) const {
    std::ostringstream oss;
    int width = detectTerminalWidth();
    std::string hr(static_cast<size_t>(width), '=');
    std::string sub_hr(static_cast<size_t>(width), '-');

    if (use_ansi) oss << "\x1b[2J\x1b[H";

    oss << colorize(hr, ansi::CYAN, use_ansi) << "\n";
    oss << colorize(std::string(" QuantaAlarma Linux Terminal TUI v") + QUANTA_VERSION + " - Process, Scoring, Macro & Project Control",
                    std::string(ansi::BOLD) + ansi::CYAN, use_ansi);
    if (is_recording_macro_) {
        oss << " " << colorize("[REC:" + active_recording_.name + " (" + std::to_string(active_recording_.steps.size()) + ")]",
                               std::string(ansi::BOLD) + ansi::RED, use_ansi);
    }
    oss << "\n Project: " << project_.name
        << " | Rules: " << manager_.getEngine().getEnabledRuleCount() << "/" << manager_.getEngine().getRules().size() << " det, "
        << manager_.getScorer().getScoringRules().size() << " scr"
        << " | RUN:" << manager_.countByState(ProcessState::RUNNING)
        << " QUAR:" << manager_.countByState(ProcessState::QUARANTINED)
        << " | Macros:" << macros_.size() << " Notes:" << project_.annotations.size()
        << " | Avg Risk:" << manager_.getAveragePreRisk() << "->" << manager_.getAveragePostRisk() << "\n";
    oss << colorize(hr, ansi::CYAN, use_ansi) << "\n";

    auto tabLabel = [&](TuiView v, const std::string& label) {
        return (active_view_ == v) ? colorize(" " + label + " ", std::string(ansi::BOLD) + ansi::INVERSE, use_ansi)
                                   : (" " + label + " ");
    };
    oss << " Views:"
        << tabLabel(TuiView::PROCESSES, "[1]Procs") << tabLabel(TuiView::ALERTS, "[2]Alerts")
        << tabLabel(TuiView::RULE_APPLICATIONS, "[3]Rules") << tabLabel(TuiView::SCORING_RULES, "[4]Scoring")
        << tabLabel(TuiView::SCORE_REVIEW, "[5]Scores") << tabLabel(TuiView::EVENTS, "[6]Events")
        << tabLabel(TuiView::WORKSPACE, "[7]Workspace") << tabLabel(TuiView::DIR_COMPARE, "[8]Compare") << "\n" << sub_hr << "\n";

    switch (active_view_) {
        case TuiView::PROCESSES: renderProcessesView(oss, use_ansi); break;
        case TuiView::ALERTS: renderAlertsView(oss, use_ansi); break;
        case TuiView::RULE_APPLICATIONS: renderRuleApplicationsView(oss, use_ansi); break;
        case TuiView::SCORING_RULES: renderScoringRulesView(oss, use_ansi); break;
        case TuiView::SCORE_REVIEW: renderScoreReviewView(oss, use_ansi); break;
        case TuiView::EVENTS: renderEventsView(oss, use_ansi); break;
        case TuiView::WORKSPACE: renderWorkspaceView(oss, use_ansi); break;
        case TuiView::DIR_COMPARE: renderDirCompareView(oss, use_ansi); break;
    }

    oss << sub_hr << "\n Status: " << colorize(status_message_, ansi::YELLOW, use_ansi) << "\n"
        << " Keys: [1-8:View] [j/k:Sel] [s/p/x:Proc] [t/T:Step] [D/X/F:Compare] [c/e/w:Score] [R/@/M:Macro] [S/L/N:Proj] [:Cmd] [q:Quit]\n"
        << colorize(hr, ansi::CYAN, use_ansi) << "\n";
    return oss.str();
}

void TerminalTui::renderProcessesView(std::ostringstream& oss, bool use_ansi) const {
    oss << " " << padOrTruncate("ID", 9) << " " << padOrTruncate("Process Name", 26) << " "
        << padOrTruncate("Provider", 14) << " " << padOrTruncate("Scope", 17) << " "
        << padOrTruncate("State", 11) << " " << padOrTruncate("Rev", 4) << " "
        << padOrTruncate("Tick", 4) << " " << padOrTruncate("Pre->Post", 9) << " Alt\n";

    const auto& procs = manager_.getProcesses();
    for (size_t i = 0; i < procs.size(); ++i) {
        const auto& p = procs[i];
        std::string cursor = (i == selected_index_) ? colorize(">", std::string(ansi::BOLD) + ansi::CYAN, use_ansi) : " ";
        oss << cursor << padOrTruncate(p.process_id, 9) << " " << padOrTruncate(p.name, 26) << " "
            << padOrTruncate(p.provider_name, 14) << " " << padOrTruncate(ruleScopeToString(p.rule_scope), 17) << " "
            << formatStateBadge(p.state, use_ansi) << " " << padOrTruncate(p.auto_revise ? "ON" : "OFF", 4) << " "
            << std::setw(4) << p.ticks_executed << " " << formatRiskBadge(p.last_pre_risk, use_ansi) << "->"
            << formatRiskBadge(p.last_post_risk, use_ansi) << " " << std::setw(3) << p.total_alerts << "\n";
    }
    if (!procs.empty()) {
        const auto& sel = procs[std::min(selected_index_, procs.size() - 1)];
        oss << "\n Selected Process Inspector (" << sel.process_id << " - " << sel.name << "):\n"
            << "   Scenario: " << sel.scenario_tag << " | Scope: " << ruleScopeToString(sel.rule_scope)
            << " | Quarantine: " << sel.quarantine_threshold << " | Revisions: " << sel.total_revisions << "\n"
            << "   Last Alert: " << sel.last_alert_summary << "\n"
            << "   Last Revised Payload: " << sel.last_revised_excerpt << "\n";
    }
}

void TerminalTui::renderAlertsView(std::ostringstream& oss, bool use_ansi) const {
    const auto& history = manager_.getAlerter().getAlertHistory();
    oss << " Triggered XML Governance Alerts (Total: " << history.size() << "):\n";
    if (history.empty()) { oss << "   (No alerts triggered yet. Start and step processes [s, t/T].)\n"; return; }

    size_t start = (history.size() > ALERTS_VISIBLE_ROWS) ? history.size() - ALERTS_VISIBLE_ROWS : 0;
    for (size_t i = history.size(); i > start; --i) {
        const auto& ev = history[i - 1];
        std::string badge = "[" + ev.level + "/" + ev.channel + " P=" + std::to_string(ev.escalation_priority) + "]";
        std::string color = (ev.level == "CRITICAL") ? (std::string(ansi::BOLD) + ansi::RED)
                          : (ev.level == "HIGH") ? ansi::RED : (ev.level == "MEDIUM") ? ansi::YELLOW : ansi::GREEN;
        oss << "  " << colorize(padOrTruncate(badge, 32), color, use_ansi) << " " << padOrTruncate(ev.formatted_message, 74) << "\n";
    }
}

void TerminalTui::renderRuleApplicationsView(std::ostringstream& oss, bool use_ansi) const {
    oss << " Loaded XML Rule Inventory & Rule Applications Selector (Active Group: "
        << colorize(ruleGroupToString(active_rule_group_), std::string(ansi::BOLD) + ansi::CYAN, use_ansi)
        << " | Switch: [/] | Toggle: Space | Scope: m)\n";

    size_t total = currentRuleGroupSize();
    size_t start = (selected_rule_index_ >= RULES_VISIBLE_ROWS) ? (selected_rule_index_ - RULES_VISIBLE_ROWS + 1) : 0;
    size_t end = std::min(total, start + RULES_VISIBLE_ROWS);

    oss << " " << padOrTruncate("App", 6) << " " << padOrTruncate("ID", 10) << " "
        << padOrTruncate("Category/Target", 18) << " " << padOrTruncate("Metric/Action", 16) << " Rule Name\n";

    for (size_t i = start; i < end; ++i) {
        std::string cursor = (i == selected_rule_index_) ? colorize(">", std::string(ansi::BOLD) + ansi::CYAN, use_ansi) : " ";
        bool en = true;
        std::string id, cat, metric, name;
        if (active_rule_group_ == RuleGroupTab::DETECTION) {
            const auto& r = manager_.getEngine().getRules()[i];
            en = manager_.getEngine().isRuleEnabled(r.id); id = r.id; cat = r.category;
            metric = "sev=" + std::to_string(r.default_severity); name = r.name;
        } else if (active_rule_group_ == RuleGroupTab::REVISION) {
            const auto& r = manager_.getReviser().getRevisionRules()[i];
            en = r.enabled; id = r.id; cat = r.target_category;
            metric = r.action + "/P" + std::to_string(r.priority); name = r.name;
        } else if (active_rule_group_ == RuleGroupTab::ALERT) {
            const auto& r = manager_.getAlerter().getAlertRules()[i];
            en = r.enabled; id = r.id; cat = r.trigger_category;
            metric = r.level + "/P" + std::to_string(r.escalation_priority); name = r.name;
        } else {
            const auto& r = manager_.getScorer().getScoringRules()[i];
            en = r.enabled; id = r.id; cat = r.target_category; name = r.name;
            std::ostringstream wt; wt << "w=" << std::fixed << std::setprecision(2) << r.weight << " b=" << r.bonus_points;
            metric = wt.str();
        }
        std::string flag = en ? colorize("[ON ]", ansi::GREEN, use_ansi) : colorize("[OFF]", ansi::RED, use_ansi);
        oss << cursor << flag << " " << padOrTruncate(id, 10) << " " << padOrTruncate(cat, 18) << " "
            << padOrTruncate(metric, 16) << " " << padOrTruncate(name, 48) << "\n";
    }
}

void TerminalTui::renderScoringRulesView(std::ostringstream& oss, bool use_ansi) const {
    const auto& rules = manager_.getScorer().getScoringRules();
    oss << " Scoring Rules Workbench (Total: " << rules.size()
        << " | +/- Weight | </> Bonus | Space Toggle | c Add | e Edit | w Save XML)\n"
        << " " << padOrTruncate("State", 6) << " " << padOrTruncate("ID", 11) << " "
        << padOrTruncate("Rule Name", 30) << " " << padOrTruncate("Category", 16) << " "
        << padOrTruncate("RuleID", 8) << " " << padOrTruncate("Weight", 7) << " "
        << padOrTruncate("Bonus", 6) << " MinSev\n";

    size_t start = (selected_scoring_index_ >= RULES_VISIBLE_ROWS) ? (selected_scoring_index_ - RULES_VISIBLE_ROWS + 1) : 0;
    size_t end = std::min(rules.size(), start + RULES_VISIBLE_ROWS);
    for (size_t i = start; i < end; ++i) {
        const auto& r = rules[i];
        std::string cursor = (i == selected_scoring_index_) ? colorize(">", std::string(ansi::BOLD) + ansi::CYAN, use_ansi) : " ";
        std::string badge = r.enabled ? colorize("[ON ]", ansi::GREEN, use_ansi) : colorize("[OFF]", ansi::RED, use_ansi);
        std::ostringstream wt; wt << std::fixed << std::setprecision(2) << r.weight;
        std::string bn = (r.bonus_points >= 0 ? "+" : "") + std::to_string(r.bonus_points);
        oss << cursor << badge << " " << padOrTruncate(r.id, 11) << " " << padOrTruncate(r.name, 30) << " "
            << padOrTruncate(r.target_category, 16) << " " << padOrTruncate(r.target_rule_id, 8) << " "
            << padOrTruncate(wt.str(), 7) << " " << padOrTruncate(bn, 6) << " " << std::setw(2) << r.min_severity << "\n";
    }
    if (!rules.empty()) {
        const auto& sr = rules[std::min(selected_scoring_index_, rules.size() - 1)];
        oss << "\n Selected Scoring Rule Inspector (" << sr.id << " - " << sr.name << "):\n"
            << "   Owner: " << sr.owner << " | Source XML: " << sr.source_xml << "\n"
            << "   Rationale: " << sr.rationale << "\n";
    }
}

void TerminalTui::renderScoreReviewView(std::ostringstream& oss, bool use_ansi) const {
    const auto& history = manager_.getScoreHistory();
    oss << " Score Review & Breakdown (Snapshots: " << history.size()
        << " | Avg Pre: " << manager_.getAveragePreRisk() << " | Avg Post: " << manager_.getAveragePostRisk()
        << " | Max Pre: " << manager_.getMaxPreRisk() << " | Press 'v' to Recalculate)\n";
    if (history.empty()) { oss << "   (No scores recorded yet. Step processes [s, t/T] to review scores.)\n"; return; }

    std::map<std::string, double> cat_totals;
    for (const auto& s : history) {
        for (const auto& kv : s.category_weighted_points) cat_totals[kv.first] += kv.second;
    }
    if (!cat_totals.empty()) {
        oss << " Category Weighted Contributions: ";
        bool first = true;
        for (const auto& kv : cat_totals) {
            if (!first) oss << " | ";
            oss << kv.first << "=" << std::fixed << std::setprecision(1) << kv.second;
            first = false;
        }
        oss << "\n\n";
    }

    oss << " " << padOrTruncate("Proc", 9) << " " << padOrTruncate("Tick", 4) << " "
        << padOrTruncate("Scope", 17) << " " << padOrTruncate("Pre->Post", 9) << " "
        << padOrTruncate("Red%", 5) << " " << padOrTruncate("Bonus", 6) << " "
        << padOrTruncate("Scoring Rules", 24) << " Detection Rules\n";

    size_t start = (selected_score_index_ >= SCORES_VISIBLE_ROWS) ? (selected_score_index_ - SCORES_VISIBLE_ROWS + 1) : 0;
    size_t end = std::min(history.size(), start + SCORES_VISIBLE_ROWS);
    for (size_t i = start; i < end; ++i) {
        const auto& s = history[i];
        std::string cursor = (i == selected_score_index_) ? colorize(">", std::string(ansi::BOLD) + ansi::CYAN, use_ansi) : " ";
        oss << cursor << padOrTruncate(s.process_id, 9) << " " << std::setw(4) << s.tick_number << " "
            << padOrTruncate(ruleScopeToString(s.rule_scope), 17) << " "
            << formatRiskBadge(s.pre_score, use_ansi) << "->" << formatRiskBadge(s.post_score, use_ansi) << " "
            << std::setw(4) << s.reduction_percent << "% " << std::setw(5) << s.bonus_points << " "
            << padOrTruncate(joinIds(s.applied_scoring_rules, SCORE_RULE_PREVIEW_LIMIT), SCORE_RULES_COL_WIDTH) << " "
            << joinIds(s.applied_detection_rules, SCORE_RULE_PREVIEW_LIMIT) << "\n";
    }
}

void TerminalTui::renderEventsView(std::ostringstream& oss, bool use_ansi) const {
    const auto& events = manager_.getEvents();
    oss << " Autonomous Process Lifecycle Audit Log (Total: " << events.size() << "):\n";
    size_t start = (events.size() > EVENTS_VISIBLE_ROWS) ? events.size() - EVENTS_VISIBLE_ROWS : 0;
    for (size_t i = events.size(); i > start; --i) {
        const auto& ev = events[i - 1];
        std::string color = (ev.event_type == "QUARANTINE") ? (std::string(ansi::BOLD) + ansi::MAGENTA)
                          : (ev.event_type.rfind("MACRO_", 0) == 0 || ev.event_type.rfind("PROJECT_", 0) == 0 || ev.event_type == "ANNOTATE") ? ansi::YELLOW
                          : (ev.event_type.rfind("SCORE_", 0) == 0 || ev.event_type == "RULE_APP" || ev.event_type == "RULE_SCOPE") ? ansi::CYAN
                          : (ev.event_type == "START" || ev.event_type == "RESUME") ? ansi::GREEN : ansi::DIM;
        oss << "  [" << ev.timestamp << "] " << padOrTruncate(ev.process_id, 9) << " "
            << colorize(padOrTruncate(ev.event_type, 13), color, use_ansi) << " " << ev.detail << "\n";
    }
}

void TerminalTui::renderWorkspaceView(std::ostringstream& oss, bool use_ansi) const {
    oss << " Project & Macro Workspace (" << project_.project_id << " - " << project_.name
        << " | Owner: " << project_.owner
        << " | File: " << (project_.file_path.empty() ? "(unsaved)" : project_.file_path) << ")\n"
        << " Description: " << project_.description << "\n\n"
        << colorize(" Recorded Macros (" + std::to_string(macros_.size()) + ") [R:Rec/Stop | @:Play | M:Save]:", ansi::CYAN, use_ansi) << "\n";

    if (macros_.empty()) {
        oss << "   (No macros recorded yet. Press 'R' or run ':macro-rec name=qc_flow'.)\n";
    } else {
        for (size_t i = 0; i < macros_.size(); ++i) {
            const auto& m = macros_[i];
            std::string cursor = (i == selected_macro_index_) ? colorize(">", std::string(ansi::BOLD) + ansi::CYAN, use_ansi) : " ";
            oss << " " << cursor << padOrTruncate(m.name, 22) << " steps=" << std::setw(3) << m.steps.size()
                << " plays=" << std::setw(3) << m.playback_count << " " << padOrTruncate(m.description, 52) << "\n";
        }
    }

    oss << "\n" << colorize(" Project Annotations (" + std::to_string(project_.annotations.size()) + ") [N:Annotate | S/L:Project]:", ansi::CYAN, use_ansi) << "\n";
    if (project_.annotations.empty()) {
        oss << "   (No annotations yet. Press 'N' or run ':annotate target=PROC-002 text=\"...\"'.)\n";
    } else {
        size_t start = (project_.annotations.size() > ANNOTATIONS_VISIBLE_ROWS) ? project_.annotations.size() - ANNOTATIONS_VISIBLE_ROWS : 0;
        for (size_t i = project_.annotations.size(); i > start; --i) {
            const auto& a = project_.annotations[i - 1];
            oss << "   " << padOrTruncate(a.id, 8) << " [" << padOrTruncate(a.target, 10) << "/"
                << padOrTruncate(a.tag, 8) << "] (" << padOrTruncate(a.author, 10) << "): "
                << padOrTruncate(a.text, 58) << "\n";
        }
    }
}

} // namespace quanta
