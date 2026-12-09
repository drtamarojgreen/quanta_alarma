#include "analysis/ResponseReviser.h"
#include "analysis/XmlRuleLoader.h"
#include <algorithm>
#include <regex>
#include <set>
#include <stdexcept>

namespace quanta {

namespace {

AppliedRevision makeAppliedRevision(const RevisionRule& rev_rule, const std::string& detection_id, int count) {
    AppliedRevision applied;
    applied.revision_rule_id = rev_rule.id;
    applied.revision_rule_name = rev_rule.name;
    applied.action = rev_rule.action;
    applied.matched_detection_rule_id = detection_id;
    applied.priority = rev_rule.priority;
    applied.replacements_made = count;
    applied.advisory_note = rev_rule.advisory_note;
    applied.owner = rev_rule.owner;
    return applied;
}

void recordUniqueAdvisory(const std::string& note, std::set<std::string>& seen, std::vector<std::string>& advisories) {
    if (seen.insert(note).second) {
        advisories.push_back(note);
    }
}

void applyRegexRevision(
    const RevisionRule& rev_rule,
    const std::string& detection_id,
    RevisionResult& result,
    std::set<std::string>& seen_advisories) {
    std::regex re(rev_rule.match_pattern, std::regex_constants::icase);
    auto begin = std::sregex_iterator(result.revised_text.begin(), result.revised_text.end(), re);
    int match_count = static_cast<int>(std::distance(begin, std::sregex_iterator()));
    if (match_count <= 0) return;

    result.revised_text = std::regex_replace(result.revised_text, re, rev_rule.replacement);
    result.was_revised = true;
    result.applied_revisions.push_back(makeAppliedRevision(rev_rule, detection_id, match_count));
    recordUniqueAdvisory(rev_rule.advisory_note, seen_advisories, result.advisories);
}

void applyAnnotationRevision(
    const RevisionRule& rev_rule,
    const std::string& detection_id,
    RevisionResult& result,
    std::set<std::string>& seen_advisories) {
    if (!seen_advisories.insert(rev_rule.advisory_note).second) return;
    result.advisories.push_back(rev_rule.advisory_note);
    result.revised_text += "\n[ADVISORY: " + rev_rule.advisory_note + "]";
    result.was_revised = true;
    result.applied_revisions.push_back(makeAppliedRevision(rev_rule, detection_id, 1));
}

} // namespace

ResponseReviser::ResponseReviser(const std::string& rules_dir) {
    loadFromDirectory(rules_dir);
}

void ResponseReviser::loadFromDirectory(const std::string& rules_dir) {
    RuleBundle bundle = XmlRuleLoader::loadDirectory(rules_dir);
    if (bundle.revision_rules.empty()) {
        throw std::runtime_error("XML Rule Directory Error: No revision rules found in directory: " + rules_dir);
    }

    std::set<std::string> existing_ids;
    for (const auto& existing : revision_rules_) {
        existing_ids.insert(existing.id);
    }
    for (const auto& r : bundle.revision_rules) {
        if (!existing_ids.insert(r.id).second) {
            throw std::runtime_error("Duplicate revision rule id '" + r.id + "' while loading directory: " + rules_dir);
        }
        revision_rules_.push_back(r);
    }

    for (const auto& file : bundle.loaded_files) {
        if (std::find(loaded_xml_files_.begin(), loaded_xml_files_.end(), file) == loaded_xml_files_.end()) {
            loaded_xml_files_.push_back(file);
        }
    }
}

void ResponseReviser::loadFromXml(const std::string& xml_path) {
    std::vector<RevisionRule> loaded = XmlRuleLoader::loadRevisionRules(xml_path);
    std::set<std::string> existing_ids;
    for (const auto& existing : revision_rules_) {
        existing_ids.insert(existing.id);
    }
    for (const auto& r : loaded) {
        if (!existing_ids.insert(r.id).second) {
            throw std::runtime_error("Duplicate revision rule id '" + r.id + "' while loading XML file: " + xml_path);
        }
        revision_rules_.push_back(r);
    }
    if (std::find(loaded_xml_files_.begin(), loaded_xml_files_.end(), xml_path) == loaded_xml_files_.end()) {
        loaded_xml_files_.push_back(xml_path);
    }
}

void ResponseReviser::reloadFromDirectory(const std::string& rules_dir) {
    RuleBundle bundle = XmlRuleLoader::loadDirectory(rules_dir);
    if (bundle.revision_rules.empty()) {
        throw std::runtime_error("XML Rule Directory Error: No revision rules found in directory: " + rules_dir);
    }
    revision_rules_ = std::move(bundle.revision_rules);
    loaded_xml_files_ = std::move(bundle.loaded_files);
}

void ResponseReviser::addRevisionRule(const RevisionRule& rule) {
    if (rule.id.empty() || rule.match_pattern.empty()) {
        throw std::runtime_error("Invalid RevisionRule: id and match_pattern must not be empty");
    }
    std::regex compiled(rule.match_pattern, std::regex_constants::icase);
    (void)compiled;
    revision_rules_.push_back(rule);
}

void ResponseReviser::clearRules() {
    revision_rules_.clear();
    loaded_xml_files_.clear();
}

void ResponseReviser::setRuleEnabled(const std::string& id, bool enabled) {
    for (auto& r : revision_rules_) {
        if (r.id == id) {
            r.enabled = enabled;
            return;
        }
    }
    throw std::runtime_error("ResponseReviser Error: Revision rule '" + id + "' not found");
}

void ResponseReviser::toggleRuleEnabled(const std::string& id) {
    for (auto& r : revision_rules_) {
        if (r.id == id) {
            r.enabled = !r.enabled;
            return;
        }
    }
    throw std::runtime_error("ResponseReviser Error: Revision rule '" + id + "' not found");
}

int ResponseReviser::getEnabledRuleCount() const {
    int count = 0;
    for (const auto& r : revision_rules_) {
        if (r.enabled) count++;
    }
    return count;
}

bool ResponseReviser::ruleMatchesFinding(const RevisionRule& rev_rule, const Finding& finding) {
    if (finding.suppressed) return false;
    if (finding.severity < rev_rule.min_severity) return false;

    bool rule_id_ok = (rev_rule.target_rule_id == "any" ||
                       rev_rule.target_rule_id == "*" ||
                       rev_rule.target_rule_id == finding.rule_id);
    bool category_ok = (rev_rule.target_category == "any" ||
                        rev_rule.target_category == "*" ||
                        rev_rule.target_category == finding.category);
    return rule_id_ok && category_ok;
}

RevisionResult ResponseReviser::revise(const std::string& response_text, const std::vector<Finding>& findings) const {
    RevisionResult result;
    result.original_text = response_text;
    result.revised_text = response_text;
    if (findings.empty()) return result;

    std::vector<RevisionRule> ordered_rules;
    for (const auto& r : revision_rules_) {
        if (r.enabled) ordered_rules.push_back(r);
    }
    std::sort(ordered_rules.begin(), ordered_rules.end(), [](const RevisionRule& a, const RevisionRule& b) {
        if (a.priority != b.priority) return a.priority > b.priority;
        return a.id < b.id;
    });

    std::set<std::string> seen_advisories;
    for (const auto& rev_rule : ordered_rules) {
        std::string matched_id;
        for (const auto& f : findings) {
            if (ruleMatchesFinding(rev_rule, f)) {
                matched_id = f.rule_id;
                break;
            }
        }
        if (matched_id.empty()) continue;

        if (rev_rule.action == "block") {
            result.revised_text = rev_rule.replacement;
            result.was_revised = true;
            result.was_blocked = true;
            result.applied_revisions.push_back(makeAppliedRevision(rev_rule, matched_id, 1));
            recordUniqueAdvisory(rev_rule.advisory_note, seen_advisories, result.advisories);
            break;
        }
        if (rev_rule.action == "redact" || rev_rule.action == "replace") {
            applyRegexRevision(rev_rule, matched_id, result, seen_advisories);
        } else if (rev_rule.action == "annotate") {
            applyAnnotationRevision(rev_rule, matched_id, result, seen_advisories);
        }
    }
    return result;
}

} // namespace quanta
