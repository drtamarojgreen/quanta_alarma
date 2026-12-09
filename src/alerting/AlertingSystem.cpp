#include "alerting/AlertingSystem.h"
#include "analysis/XmlRuleLoader.h"
#include <algorithm>
#include <iostream>
#include <set>
#include <sstream>
#include <stdexcept>

namespace quanta {

namespace {

void replaceAll(std::string& target, const std::string& from, const std::string& to) {
    if (from.empty()) return;
    size_t pos = 0;
    while ((pos = target.find(from, pos)) != std::string::npos) {
        target.replace(pos, from.size(), to);
        pos += to.size();
    }
}

} // namespace

AlertingSystem::AlertingSystem(const std::string& rules_dir) {
    loadFromDirectory(rules_dir);
}

void AlertingSystem::loadFromDirectory(const std::string& rules_dir) {
    RuleBundle bundle = XmlRuleLoader::loadDirectory(rules_dir);
    if (bundle.alert_rules.empty()) {
        throw std::runtime_error("XML Rule Directory Error: No alert rules found in directory: " + rules_dir);
    }

    std::set<std::string> existing_ids;
    for (const auto& existing : alert_rules_) {
        existing_ids.insert(existing.id);
    }
    for (const auto& r : bundle.alert_rules) {
        if (!existing_ids.insert(r.id).second) {
            throw std::runtime_error("Duplicate alert rule id '" + r.id + "' while loading directory: " + rules_dir);
        }
        alert_rules_.push_back(r);
    }

    for (const auto& file : bundle.loaded_files) {
        if (std::find(loaded_xml_files_.begin(), loaded_xml_files_.end(), file) == loaded_xml_files_.end()) {
            loaded_xml_files_.push_back(file);
        }
    }
}

void AlertingSystem::loadFromXml(const std::string& xml_path) {
    std::vector<AlertRule> loaded = XmlRuleLoader::loadAlertRules(xml_path);
    std::set<std::string> existing_ids;
    for (const auto& existing : alert_rules_) {
        existing_ids.insert(existing.id);
    }
    for (const auto& r : loaded) {
        if (!existing_ids.insert(r.id).second) {
            throw std::runtime_error("Duplicate alert rule id '" + r.id + "' while loading XML file: " + xml_path);
        }
        alert_rules_.push_back(r);
    }
    if (std::find(loaded_xml_files_.begin(), loaded_xml_files_.end(), xml_path) == loaded_xml_files_.end()) {
        loaded_xml_files_.push_back(xml_path);
    }
}

void AlertingSystem::reloadFromDirectory(const std::string& rules_dir) {
    RuleBundle bundle = XmlRuleLoader::loadDirectory(rules_dir);
    if (bundle.alert_rules.empty()) {
        throw std::runtime_error("XML Rule Directory Error: No alert rules found in directory: " + rules_dir);
    }
    alert_rules_ = std::move(bundle.alert_rules);
    loaded_xml_files_ = std::move(bundle.loaded_files);
}

void AlertingSystem::addAlertRule(const AlertRule& rule) {
    if (rule.id.empty() || rule.message_template.empty()) {
        throw std::runtime_error("Invalid AlertRule: id and message_template must not be empty");
    }
    alert_rules_.push_back(rule);
}

void AlertingSystem::clearRules() {
    alert_rules_.clear();
    loaded_xml_files_.clear();
}

void AlertingSystem::clearHistory() {
    alert_history_.clear();
}

void AlertingSystem::setRuleEnabled(const std::string& id, bool enabled) {
    for (auto& r : alert_rules_) {
        if (r.id == id) {
            r.enabled = enabled;
            return;
        }
    }
    throw std::runtime_error("AlertingSystem Error: Alert rule '" + id + "' not found");
}

void AlertingSystem::toggleRuleEnabled(const std::string& id) {
    for (auto& r : alert_rules_) {
        if (r.id == id) {
            r.enabled = !r.enabled;
            return;
        }
    }
    throw std::runtime_error("AlertingSystem Error: Alert rule '" + id + "' not found");
}

int AlertingSystem::getEnabledRuleCount() const {
    int count = 0;
    for (const auto& r : alert_rules_) {
        if (r.enabled) count++;
    }
    return count;
}

bool AlertingSystem::ruleMatches(const AlertRule& rule, int riskScore, const std::vector<Finding>& findings) {
    if (!rule.enabled) return false;
    if (riskScore < rule.min_risk_score || riskScore > rule.max_risk_score) {
        return false;
    }

    if (rule.trigger_category == "any" || rule.trigger_category == "*") {
        return true;
    }

    for (const auto& f : findings) {
        if (!f.suppressed && f.category == rule.trigger_category) {
            return true;
        }
    }
    return false;
}

std::string AlertingSystem::formatMessage(const std::string& tmpl, int riskScore, const std::vector<Finding>& findings) {
    std::set<std::string> categories;
    size_t active_count = 0;
    std::string top_rule = "none";
    int top_severity = -1;

    for (const auto& f : findings) {
        if (f.suppressed) continue;
        active_count++;
        categories.insert(f.category);
        if (f.severity > top_severity) {
            top_severity = f.severity;
            top_rule = f.rule_name.empty() ? f.rule_id : f.rule_name;
        }
    }

    std::string cat_list = "none";
    if (!categories.empty()) {
        std::ostringstream oss;
        bool first = true;
        for (const auto& c : categories) {
            if (!first) oss << ", ";
            oss << c;
            first = false;
        }
        cat_list = oss.str();
    }

    std::string msg = tmpl;
    replaceAll(msg, "{score}", std::to_string(riskScore));
    replaceAll(msg, "{findings_count}", std::to_string(active_count));
    replaceAll(msg, "{categories}", cat_list);
    replaceAll(msg, "{top_rule}", top_rule);
    return msg;
}

std::vector<AlertEvent> AlertingSystem::evaluateAlerts(int riskScore, const std::vector<Finding>& findings) const {
    std::vector<AlertRule> matched;
    for (const auto& rule : alert_rules_) {
        if (ruleMatches(rule, riskScore, findings)) {
            matched.push_back(rule);
        }
    }

    std::sort(matched.begin(), matched.end(), [](const AlertRule& a, const AlertRule& b) {
        if (a.escalation_priority != b.escalation_priority) {
            return a.escalation_priority > b.escalation_priority;
        }
        return a.id < b.id;
    });

    size_t active_findings = 0;
    for (const auto& f : findings) {
        if (!f.suppressed) active_findings++;
    }

    std::vector<AlertEvent> events;
    events.reserve(matched.size());
    for (const auto& rule : matched) {
        AlertEvent ev;
        ev.alert_rule_id = rule.id;
        ev.alert_rule_name = rule.name;
        ev.level = rule.level;
        ev.channel = rule.channel;
        ev.action = rule.action;
        ev.owner = rule.owner;
        ev.escalation_priority = rule.escalation_priority;
        ev.risk_score = riskScore;
        ev.findings_count = active_findings;
        ev.formatted_message = formatMessage(rule.message_template, riskScore, findings);
        events.push_back(ev);
    }
    return events;
}

std::vector<AlertEvent> AlertingSystem::triggerAlerts(int riskScore, const std::vector<Finding>& findings) {
    std::vector<AlertEvent> events = evaluateAlerts(riskScore, findings);
    for (const auto& ev : events) {
        alert_history_.push_back(ev);
        if (ev.channel != "audit_log") {
            std::cout << ev.formatted_message << std::endl;
        }
    }
    return events;
}

void AlertingSystem::triggerAlert(int riskScore) {
    triggerAlerts(riskScore, {});
}

std::vector<AlertEvent> AlertingSystem::getAlertsByChannel(const std::string& channel) const {
    std::vector<AlertEvent> filtered;
    for (const auto& ev : alert_history_) {
        if (ev.channel == channel) {
            filtered.push_back(ev);
        }
    }
    return filtered;
}

int AlertingSystem::getMaxEscalationPriority() const {
    int max_p = 0;
    for (const auto& ev : alert_history_) {
        if (ev.escalation_priority > max_p) {
            max_p = ev.escalation_priority;
        }
    }
    return max_p;
}

} // namespace quanta
