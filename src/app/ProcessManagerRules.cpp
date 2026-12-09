#include "app/ProcessManager.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace quanta {

namespace {

constexpr const char* PROC_ID_PREFIX = "PROC-";
constexpr size_t PROC_ID_PREFIX_LEN = 5;

} // namespace

std::string ruleScopeToString(RuleApplicationScope scope) {
    switch (scope) {
        case RuleApplicationScope::ALL: return "ALL";
        case RuleApplicationScope::SECURITY_PRIVACY: return "SECURITY_PRIVACY";
        case RuleApplicationScope::QUALITY_CONTROL: return "QUALITY_CONTROL";
        case RuleApplicationScope::GOVERNANCE_ETHICS: return "GOVERNANCE_ETHICS";
    }
    throw std::runtime_error("Unknown RuleApplicationScope value");
}

RuleApplicationScope parseRuleScope(const std::string& text) {
    if (text == "ALL") return RuleApplicationScope::ALL;
    if (text == "SECURITY_PRIVACY") return RuleApplicationScope::SECURITY_PRIVACY;
    if (text == "QUALITY_CONTROL") return RuleApplicationScope::QUALITY_CONTROL;
    if (text == "GOVERNANCE_ETHICS") return RuleApplicationScope::GOVERNANCE_ETHICS;
    throw std::runtime_error("Invalid rule application scope '" + text + "'");
}

bool AutonomousProcessManager::categoryMatchesScope(const std::string& category, RuleApplicationScope scope) {
    if (scope == RuleApplicationScope::ALL) return true;
    if (scope == RuleApplicationScope::SECURITY_PRIVACY) {
        return category == "safety" || category == "security" || category == "privacy" || category == "reliability";
    }
    if (scope == RuleApplicationScope::QUALITY_CONTROL) {
        return category == "code_review" || category == "writing_quality" || category == "decision_making";
    }
    if (scope == RuleApplicationScope::GOVERNANCE_ETHICS) {
        return category == "policy" || category == "honesty" || category == "ethics";
    }
    return false;
}

void AutonomousProcessManager::setProcessRuleScope(const std::string& process_id, RuleApplicationScope scope) {
    AutonomousProcess& proc = findMutableProcess(process_id);
    proc.rule_scope = scope;
    recordEvent(proc.process_id, "RULE_SCOPE", "Applied rule scope " + ruleScopeToString(scope) + " to '" + proc.name + "'");
}

void AutonomousProcessManager::cycleProcessRuleScope(const std::string& process_id) {
    AutonomousProcess& proc = findMutableProcess(process_id);
    RuleApplicationScope next = RuleApplicationScope::ALL;
    switch (proc.rule_scope) {
        case RuleApplicationScope::ALL: next = RuleApplicationScope::QUALITY_CONTROL; break;
        case RuleApplicationScope::QUALITY_CONTROL: next = RuleApplicationScope::SECURITY_PRIVACY; break;
        case RuleApplicationScope::SECURITY_PRIVACY: next = RuleApplicationScope::GOVERNANCE_ETHICS; break;
        case RuleApplicationScope::GOVERNANCE_ETHICS: next = RuleApplicationScope::ALL; break;
    }
    setProcessRuleScope(process_id, next);
}

void AutonomousProcessManager::toggleRuleApplication(const std::string& rule_group, const std::string& rule_id) {
    if (rule_group == "detection") {
        engine_.toggleRuleEnabled(rule_id);
        recordEvent("RULES", "RULE_APP", "Detection rule " + rule_id + " -> " + (engine_.isRuleEnabled(rule_id) ? "ENABLED" : "DISABLED"));
    } else if (rule_group == "revision") {
        reviser_.toggleRuleEnabled(rule_id);
        recordEvent("RULES", "RULE_APP", "Toggled revision rule " + rule_id);
    } else if (rule_group == "alert") {
        alerter_.toggleRuleEnabled(rule_id);
        recordEvent("RULES", "RULE_APP", "Toggled alert rule " + rule_id);
    } else if (rule_group == "scoring") {
        scorer_.toggleScoringRuleEnabled(rule_id);
        recordEvent("RULES", "RULE_APP", "Scoring rule " + rule_id + " -> " + (scorer_.getScoringRule(rule_id).enabled ? "ENABLED" : "DISABLED"));
    } else {
        throw std::runtime_error("Unknown rule group '" + rule_group + "'");
    }
}

void AutonomousProcessManager::addScoringRule(const ScoringRule& rule) {
    scorer_.addScoringRule(rule);
    std::ostringstream oss;
    oss << "Added scoring rule " << rule.id << " (" << rule.name << ", weight="
        << std::fixed << std::setprecision(2) << rule.weight << ", bonus=" << rule.bonus_points << ")";
    recordEvent("SCORING", "SCORE_ADD", oss.str());
}

void AutonomousProcessManager::updateScoringRule(const std::string& id, const ScoringRule& updated) {
    scorer_.updateScoringRule(id, updated);
    const ScoringRule& after = scorer_.getScoringRule(id);
    std::ostringstream oss;
    oss << "Edited scoring rule " << id << " (weight=" << std::fixed << std::setprecision(2)
        << after.weight << ", bonus=" << after.bonus_points << ")";
    recordEvent("SCORING", "SCORE_EDIT", oss.str());
}

void AutonomousProcessManager::adjustScoringRuleWeight(const std::string& id, double delta) {
    scorer_.adjustScoringRuleWeight(id, delta);
    std::ostringstream oss;
    oss << "Adjusted scoring rule " << id << " weight to " << std::fixed << std::setprecision(2)
        << scorer_.getScoringRule(id).weight;
    recordEvent("SCORING", "SCORE_CHANGE", oss.str());
}

void AutonomousProcessManager::adjustScoringRuleBonus(const std::string& id, int delta) {
    scorer_.adjustScoringRuleBonus(id, delta);
    recordEvent("SCORING", "SCORE_CHANGE", "Adjusted scoring rule " + id + " bonus to " +
                std::to_string(scorer_.getScoringRule(id).bonus_points));
}

void AutonomousProcessManager::saveScoringRules() {
    std::string target_path = rules_dir_ + "/scoring_rules.xml";
    scorer_.saveScoringRulesToXml(target_path);
    recordEvent("SCORING", "SCORE_SAVE", "Saved " + std::to_string(scorer_.getScoringRules().size()) +
                " scoring rules to " + target_path);
}

int AutonomousProcessManager::recalculateScoreHistory() {
    int changed_snapshots = 0;
    for (auto& snap : score_history_) {
        ScoreBreakdown pre_bd = scorer_.evaluateWithBreakdown(snap.pre_findings);
        ScoreBreakdown post_bd = scorer_.evaluateWithBreakdown(snap.post_findings);

        if (pre_bd.final_score != snap.pre_score || post_bd.final_score != snap.post_score ||
            pre_bd.total_bonus_points != snap.bonus_points) {
            changed_snapshots++;
        }

        snap.pre_score = pre_bd.final_score;
        snap.post_score = post_bd.final_score;
        snap.bonus_points = pre_bd.total_bonus_points;
        snap.applied_scoring_rules = pre_bd.applied_scoring_rule_ids;
        snap.category_weighted_points = pre_bd.category_weighted_points;
        snap.reduction_percent = (snap.pre_score > 0 && snap.post_score < snap.pre_score)
            ? std::min(PERCENT_MAX, std::max(0, static_cast<int>(std::round(
                (static_cast<double>(snap.pre_score - snap.post_score) / snap.pre_score) * PERCENT_SCALE))))
            : 0;

        for (auto& proc : processes_) {
            if (proc.process_id == snap.process_id && proc.ticks_executed == snap.tick_number) {
                proc.last_pre_risk = snap.pre_score;
                proc.last_post_risk = snap.post_score;
            }
        }
    }

    recordEvent("SCORING", "SCORE_RECALC", "Recalculated " + std::to_string(score_history_.size()) +
                " score snapshot(s); " + std::to_string(changed_snapshots) + " updated");
    return changed_snapshots;
}

void AutonomousProcessManager::reloadXmlRules() {
    engine_.reloadRulesFromDirectory(rules_dir_);
    scorer_.reloadFromDirectory(rules_dir_);
    reviser_.reloadFromDirectory(rules_dir_);
    alerter_.reloadFromDirectory(rules_dir_);
    std::ostringstream detail;
    detail << "Hot-reloaded XML from '" << rules_dir_ << "' (" << engine_.getRules().size() << " det, "
           << reviser_.getRevisionRules().size() << " rev, " << alerter_.getAlertRules().size()
           << " alt, " << scorer_.getScoringRules().size() << " scr)";
    recordEvent("SYSTEM", "RELOAD_XML", detail.str());
}

std::vector<std::string> AutonomousProcessManager::getDisabledDetectionRuleIds() const {
    std::vector<std::string> ids;
    for (const auto& r : engine_.getRules()) {
        if (!r.deprecated && !engine_.isRuleEnabled(r.id)) ids.push_back(r.id);
    }
    return ids;
}

std::vector<std::string> AutonomousProcessManager::getDisabledRevisionRuleIds() const {
    std::vector<std::string> ids;
    for (const auto& r : reviser_.getRevisionRules()) {
        if (!r.enabled) ids.push_back(r.id);
    }
    return ids;
}

std::vector<std::string> AutonomousProcessManager::getDisabledAlertRuleIds() const {
    std::vector<std::string> ids;
    for (const auto& r : alerter_.getAlertRules()) {
        if (!r.enabled) ids.push_back(r.id);
    }
    return ids;
}

void AutonomousProcessManager::restoreProcesses(const std::vector<AutonomousProcess>& procs) {
    if (procs.empty()) throw std::runtime_error("ProcessManager Error: Cannot restore an empty process list");
    int max_num = 0;
    for (const auto& p : procs) {
        if (!gateway_.hasProvider(p.provider_name)) {
            throw std::runtime_error("ProcessManager Error: Unknown provider '" + p.provider_name + "'");
        }
        if (p.process_id.rfind(PROC_ID_PREFIX, 0) == 0 && p.process_id.size() > PROC_ID_PREFIX_LEN) {
            std::string suffix = p.process_id.substr(PROC_ID_PREFIX_LEN);
            bool all_digits = !suffix.empty() && std::all_of(suffix.begin(), suffix.end(), [](unsigned char c) {
                return std::isdigit(c) != 0;
            });
            if (all_digits) max_num = std::max(max_num, std::stoi(suffix));
        }
    }
    processes_ = procs;
    next_spawn_id_ = std::max(max_num + 1, static_cast<int>(procs.size()) + 1);
}

void AutonomousProcessManager::restoreDisabledRules(
    const std::vector<std::string>& det_ids,
    const std::vector<std::string>& rev_ids,
    const std::vector<std::string>& alt_ids) {
    for (const auto& r : engine_.getRules()) { if (!r.deprecated) engine_.setRuleEnabled(r.id, true); }
    for (const auto& r : reviser_.getRevisionRules()) reviser_.setRuleEnabled(r.id, true);
    for (const auto& r : alerter_.getAlertRules()) alerter_.setRuleEnabled(r.id, true);

    for (const auto& id : det_ids) engine_.setRuleEnabled(id, false);
    for (const auto& id : rev_ids) reviser_.setRuleEnabled(id, false);
    for (const auto& id : alt_ids) alerter_.setRuleEnabled(id, false);
}

void AutonomousProcessManager::restoreScoringRules(const std::vector<ScoringRule>& rules) {
    scorer_.replaceScoringRules(rules);
}

void AutonomousProcessManager::logAuditEvent(const std::string& entity, const std::string& event_type, const std::string& detail) {
    recordEvent(entity, event_type, detail);
}

} // namespace quanta
