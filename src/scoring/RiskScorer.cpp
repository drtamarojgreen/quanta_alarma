#include "scoring/RiskScorer.h"
#include "analysis/XmlRuleLoader.h"
#include <algorithm>
#include <cmath>
#include <set>
#include <stdexcept>

namespace quanta {

RiskScorer::RiskScorer(const std::string& rules_dir) {
    loadFromDirectory(rules_dir);
}

void RiskScorer::validateScoringRule(const ScoringRule& rule) {
    if (rule.id.empty() || rule.name.empty() || rule.target_category.empty() ||
        rule.target_rule_id.empty() || rule.owner.empty() || rule.rationale.empty()) {
        throw std::runtime_error("ScoringRule Validation Error: id, name, target_category, target_rule_id, owner, and rationale must not be empty");
    }
    if (rule.weight < MIN_SCORING_WEIGHT || rule.weight > MAX_SCORING_WEIGHT) {
        throw std::runtime_error("ScoringRule Validation Error (" + rule.id + "): weight must be within [0.1, 5.0]");
    }
    if (rule.bonus_points < MIN_SCORING_BONUS || rule.bonus_points > MAX_SCORING_BONUS) {
        throw std::runtime_error("ScoringRule Validation Error (" + rule.id + "): bonus_points must be within [-20, 50]");
    }
    if (rule.min_severity < MIN_SEVERITY || rule.min_severity > MAX_SEVERITY) {
        throw std::runtime_error("ScoringRule Validation Error (" + rule.id + "): min_severity must be within [1, 10]");
    }
}

void RiskScorer::loadFromDirectory(const std::string& rules_dir) {
    RuleBundle bundle = XmlRuleLoader::loadDirectory(rules_dir);
    if (bundle.scoring_rules.empty()) {
        throw std::runtime_error("XML Rule Directory Error: No scoring rules found in directory: " + rules_dir);
    }

    std::set<std::string> existing_ids;
    for (const auto& existing : scoring_rules_) {
        existing_ids.insert(existing.id);
    }
    for (const auto& r : bundle.scoring_rules) {
        validateScoringRule(r);
        if (!existing_ids.insert(r.id).second) {
            throw std::runtime_error("Duplicate scoring rule id '" + r.id + "' while loading directory: " + rules_dir);
        }
        scoring_rules_.push_back(r);
    }

    for (const auto& file : bundle.loaded_files) {
        if (std::find(loaded_xml_files_.begin(), loaded_xml_files_.end(), file) == loaded_xml_files_.end()) {
            loaded_xml_files_.push_back(file);
        }
    }
}

void RiskScorer::loadFromXml(const std::string& xml_path) {
    std::vector<ScoringRule> loaded = XmlRuleLoader::loadScoringRules(xml_path);
    std::set<std::string> existing_ids;
    for (const auto& existing : scoring_rules_) {
        existing_ids.insert(existing.id);
    }
    for (const auto& r : loaded) {
        validateScoringRule(r);
        if (!existing_ids.insert(r.id).second) {
            throw std::runtime_error("Duplicate scoring rule id '" + r.id + "' while loading XML file: " + xml_path);
        }
        scoring_rules_.push_back(r);
    }
    if (std::find(loaded_xml_files_.begin(), loaded_xml_files_.end(), xml_path) == loaded_xml_files_.end()) {
        loaded_xml_files_.push_back(xml_path);
    }
}

void RiskScorer::reloadFromDirectory(const std::string& rules_dir) {
    RuleBundle bundle = XmlRuleLoader::loadDirectory(rules_dir);
    if (bundle.scoring_rules.empty()) {
        throw std::runtime_error("XML Rule Directory Error: No scoring rules found in directory: " + rules_dir);
    }
    for (const auto& r : bundle.scoring_rules) {
        validateScoringRule(r);
    }
    scoring_rules_ = std::move(bundle.scoring_rules);
    loaded_xml_files_ = std::move(bundle.loaded_files);
}

void RiskScorer::saveScoringRulesToXml(const std::string& xml_path) const {
    XmlRuleLoader::saveScoringRules(xml_path, scoring_rules_);
}

ScoringRule& RiskScorer::findMutableScoringRule(const std::string& id) {
    for (auto& r : scoring_rules_) {
        if (r.id == id) return r;
    }
    throw std::runtime_error("RiskScorer Error: Scoring rule '" + id + "' not found");
}

const ScoringRule& RiskScorer::getScoringRule(const std::string& id) const {
    for (const auto& r : scoring_rules_) {
        if (r.id == id) return r;
    }
    throw std::runtime_error("RiskScorer Error: Scoring rule '" + id + "' not found");
}

void RiskScorer::addScoringRule(const ScoringRule& rule) {
    validateScoringRule(rule);
    for (const auto& existing : scoring_rules_) {
        if (existing.id == rule.id) {
            throw std::runtime_error("RiskScorer Error: Duplicate scoring rule id '" + rule.id + "'");
        }
    }
    scoring_rules_.push_back(rule);
}

void RiskScorer::updateScoringRule(const std::string& id, const ScoringRule& updated) {
    ScoringRule copy = updated;
    copy.id = id;
    validateScoringRule(copy);
    ScoringRule& target = findMutableScoringRule(id);
    if (copy.source_xml.empty()) {
        copy.source_xml = target.source_xml;
    }
    target = copy;
}

void RiskScorer::replaceScoringRules(const std::vector<ScoringRule>& rules) {
    if (rules.empty()) {
        throw std::runtime_error("RiskScorer Error: Cannot replace scoring rules with an empty set");
    }
    std::set<std::string> seen;
    for (const auto& r : rules) {
        validateScoringRule(r);
        if (!seen.insert(r.id).second) {
            throw std::runtime_error("RiskScorer Error: Duplicate scoring rule id '" + r.id + "' in restored set");
        }
    }
    scoring_rules_ = rules;
}

void RiskScorer::adjustScoringRuleWeight(const std::string& id, double delta) {
    ScoringRule& target = findMutableScoringRule(id);
    double next = std::round((target.weight + delta) * WEIGHT_PRECISION_SCALE) / WEIGHT_PRECISION_SCALE;
    if (next < MIN_SCORING_WEIGHT) next = MIN_SCORING_WEIGHT;
    if (next > MAX_SCORING_WEIGHT) next = MAX_SCORING_WEIGHT;
    target.weight = next;
}

void RiskScorer::adjustScoringRuleBonus(const std::string& id, int delta) {
    ScoringRule& target = findMutableScoringRule(id);
    int next = target.bonus_points + delta;
    if (next < MIN_SCORING_BONUS) next = MIN_SCORING_BONUS;
    if (next > MAX_SCORING_BONUS) next = MAX_SCORING_BONUS;
    target.bonus_points = next;
}

void RiskScorer::toggleScoringRuleEnabled(const std::string& id) {
    ScoringRule& target = findMutableScoringRule(id);
    target.enabled = !target.enabled;
}

void RiskScorer::setScoringRuleEnabled(const std::string& id, bool enabled) {
    ScoringRule& target = findMutableScoringRule(id);
    target.enabled = enabled;
}

bool RiskScorer::ruleMatchesFinding(const ScoringRule& srule, const Finding& finding) {
    if (!srule.enabled) return false;
    if (finding.severity < srule.min_severity) return false;
    bool cat_ok = (srule.target_category == "any" || srule.target_category == "*" || srule.target_category == finding.category);
    bool id_ok = (srule.target_rule_id == "any" || srule.target_rule_id == "*" || srule.target_rule_id == finding.rule_id);
    return cat_ok && id_ok;
}

ScoreBreakdown RiskScorer::evaluateWithBreakdown(const std::vector<Finding>& findings) const {
    ScoreBreakdown breakdown;
    if (findings.empty()) return breakdown;

    double total_risk = 0.0;
    std::set<std::string> applied_rule_ids_set;
    std::set<std::string> bonus_applied_rules;

    for (const auto& f : findings) {
        if (f.suppressed) continue;

        double weight = 1.0;
        if (category_weights.count(f.category)) {
            weight = category_weights.at(f.category);
        }

        FindingScoreContribution contrib;
        contrib.rule_id = f.rule_id;
        contrib.rule_name = f.rule_name;
        contrib.category = f.category;
        contrib.severity = f.severity;
        contrib.confidence = f.confidence;

        for (const auto& srule : scoring_rules_) {
            if (ruleMatchesFinding(srule, f)) {
                weight *= srule.weight;
                contrib.applied_scoring_rule_ids.push_back(srule.id);
                applied_rule_ids_set.insert(srule.id);
                if (srule.bonus_points != 0 && bonus_applied_rules.insert(srule.id).second) {
                    breakdown.total_bonus_points += srule.bonus_points;
                }
            }
        }

        contrib.effective_weight = weight;
        contrib.weighted_points = f.severity * f.confidence * weight;

        total_risk += contrib.weighted_points;
        breakdown.category_weighted_points[f.category] += contrib.weighted_points;
        breakdown.contributions.push_back(contrib);
        breakdown.active_findings++;
    }

    if (breakdown.active_findings == 0) return breakdown;

    breakdown.normalized_base_score = (total_risk / (breakdown.active_findings * static_cast<double>(MAX_SEVERITY))) * RISK_SCORE_SCALE;
    double combined = breakdown.normalized_base_score + static_cast<double>(breakdown.total_bonus_points);
    int clamped = std::max(MIN_RISK_SCORE, std::min(MAX_RISK_SCORE, static_cast<int>(std::round(combined))));
    breakdown.final_score = clamped;
    breakdown.applied_scoring_rule_ids.assign(applied_rule_ids_set.begin(), applied_rule_ids_set.end());
    return breakdown;
}

int RiskScorer::calculateRisk(const std::vector<Finding>& findings) const {
    return evaluateWithBreakdown(findings).final_score;
}

void RiskScorer::setSeverityWeight(const std::string& category, double weight) {
    if (weight < 0.0 || weight > MAX_CATEGORY_WEIGHT) {
        throw std::runtime_error("Invalid category severity weight for '" + category + "'");
    }
    category_weights[category] = weight;
}

} // namespace quanta
