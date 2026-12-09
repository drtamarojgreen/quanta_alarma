#include "analysis/XmlRuleLoader.h"
#include "analysis/XmlParser.h"
#include <regex>
#include <set>
#include <sstream>
#include <stdexcept>

namespace quanta {

namespace {

constexpr int MAX_REVISION_PRIORITY = 1000;
constexpr int MAX_ESCALATION_PRIORITY = 100;
constexpr double MAX_CALIBRATION_DIVISOR = 10000.0;
constexpr int MAX_CALIBRATION_WINDOW = 10000;

} // namespace

ConfidenceCalibration XmlRuleLoader::loadConfidenceCalibration(const std::string& xml_path) {
    XmlNode root = XmlParser::parseFile(xml_path);
    ConfidenceCalibration cal;
    const XmlNode* cal_node = root.findChild("calibration");
    if (cal_node == nullptr) return cal;

    std::string ctx = xml_path + " calibration";
    cal.max_length_boost = parseStrictDouble(cal_node->getAttribute("max_length_boost"), "max_length_boost", 0.0, 1.0, ctx);
    cal.length_divisor = parseStrictDouble(cal_node->getAttribute("length_divisor"), "length_divisor", 1.0, MAX_CALIBRATION_DIVISOR, ctx);
    cal.early_window_chars = static_cast<size_t>(
        parseStrictInt(cal_node->getAttribute("early_window_chars"), "early_window_chars", 0, MAX_CALIBRATION_WINDOW, ctx));
    cal.early_position_boost = parseStrictDouble(cal_node->getAttribute("early_position_boost"), "early_position_boost", 0.0, 1.0, ctx);
    cal.configured = true;
    return cal;
}

int XmlRuleLoader::parseStrictInt(const std::string& value, const std::string& field_name, int min_val, int max_val, const std::string& context) {
    size_t idx = 0;
    int parsed = 0;
    try {
        parsed = std::stoi(value, &idx);
    } catch (const std::exception& e) {
        throw std::runtime_error("XML Rule Validation Error (" + context + "): Invalid integer for '" +
                                 field_name + "' = '" + value + "' (" + e.what() + ")");
    }
    if (idx != value.size()) {
        throw std::runtime_error("XML Rule Validation Error (" + context + "): Trailing characters in integer '" +
                                 field_name + "' = '" + value + "'");
    }
    if (parsed < min_val || parsed > max_val) {
        throw std::runtime_error("XML Rule Validation Error (" + context + "): '" + field_name + "' = " +
                                 std::to_string(parsed) + " out of range [" + std::to_string(min_val) + ", " +
                                 std::to_string(max_val) + "]");
    }
    return parsed;
}

double XmlRuleLoader::parseStrictDouble(const std::string& value, const std::string& field_name, double min_val, double max_val, const std::string& context) {
    size_t idx = 0;
    double parsed = 0.0;
    try {
        parsed = std::stod(value, &idx);
    } catch (const std::exception& e) {
        throw std::runtime_error("XML Rule Validation Error (" + context + "): Invalid decimal for '" +
                                 field_name + "' = '" + value + "' (" + e.what() + ")");
    }
    if (idx != value.size()) {
        throw std::runtime_error("XML Rule Validation Error (" + context + "): Trailing characters in decimal '" +
                                 field_name + "' = '" + value + "'");
    }
    if (parsed < min_val || parsed > max_val) {
        std::ostringstream oss;
        oss << "XML Rule Validation Error (" << context << "): '" << field_name << "' = " << parsed
            << " out of range [" << min_val << ", " << max_val << "]";
        throw std::runtime_error(oss.str());
    }
    return parsed;
}

bool XmlRuleLoader::parseStrictBool(const std::string& value, const std::string& field_name, const std::string& context) {
    if (value == "true") return true;
    if (value == "false") return false;
    throw std::runtime_error("XML Rule Validation Error (" + context + "): Expected 'true' or 'false' for '" +
                             field_name + "', got '" + value + "'");
}

void XmlRuleLoader::validateRegex(const std::string& pattern, const std::string& rule_id, const std::string& source_path) {
    if (pattern.empty()) {
        throw std::runtime_error("XML Rule Validation Error (" + source_path + ", rule " + rule_id +
                                 "): Regex pattern must not be empty");
    }
    try {
        std::regex compiled(pattern, std::regex_constants::icase);
        (void)compiled;
    } catch (const std::regex_error& e) {
        throw std::runtime_error("XML Rule Validation Error (" + source_path + ", rule " + rule_id +
                                 "): Invalid regex pattern '" + pattern + "' (" + e.what() + ")");
    }
}

std::vector<Rule> XmlRuleLoader::loadDetectionRules(const std::string& xml_path) {
    XmlNode root = XmlParser::parseFile(xml_path);
    if (root.tag != "quanta_rules" || root.getAttribute("type") != "detection") {
        throw std::runtime_error("XML Schema Error (" + xml_path + "): Expected <quanta_rules type='detection'>");
    }

    std::vector<Rule> rules;
    std::set<std::string> seen_ids;
    auto rule_nodes = root.findChildren("rule");
    if (rule_nodes.empty()) {
        throw std::runtime_error("XML Schema Error (" + xml_path + "): Detection rules file contains zero <rule> elements");
    }

    for (const XmlNode* node : rule_nodes) {
        Rule r;
        r.id = node->getAttribute("id");
        std::string ctx = xml_path + " rule=" + r.id;
        if (r.id.empty() || !seen_ids.insert(r.id).second) {
            throw std::runtime_error("XML Rule Validation Error (" + xml_path + "): Empty or duplicate detection rule id '" + r.id + "'");
        }

        r.category = node->getAttribute("category");
        r.default_severity = parseStrictInt(node->getAttribute("severity"), "severity", MIN_SEVERITY, MAX_SEVERITY, ctx);
        r.base_confidence = parseStrictDouble(node->getAttribute("base_confidence"), "base_confidence", 0.0, 1.0, ctx);
        r.deprecated = parseStrictBool(node->getAttribute("deprecated"), "deprecated", ctx);
        r.name = node->getChildText("name");
        r.pattern = node->getChildText("pattern");
        r.rationale = node->getChildText("rationale");
        r.remediation = node->getChildText("remediation");
        r.owner = node->getChildText("owner");
        r.false_positives = node->getChildText("false_positives");
        r.false_negatives = node->getChildText("false_negatives");
        r.source_xml = xml_path;

        if (r.name.empty() || r.category.empty() || r.rationale.empty() || r.remediation.empty() || r.owner.empty()) {
            throw std::runtime_error("XML Rule Validation Error (" + ctx + "): Required metadata fields must not be empty");
        }
        validateRegex(r.pattern, r.id, xml_path);

        const XmlNode* changelog_node = node->findChild("changelog");
        if (changelog_node == nullptr) {
            throw std::runtime_error("XML Rule Validation Error (" + ctx + "): Missing required <changelog> element");
        }
        for (const XmlNode* entry : changelog_node->findChildren("entry")) {
            if (!entry->text.empty()) r.changelog.push_back(entry->text);
        }
        if (r.changelog.empty()) {
            throw std::runtime_error("XML Rule Validation Error (" + ctx + "): <changelog> must contain at least one <entry>");
        }
        rules.push_back(r);
    }
    return rules;
}

std::vector<RevisionRule> XmlRuleLoader::loadRevisionRules(const std::string& xml_path) {
    XmlNode root = XmlParser::parseFile(xml_path);
    if (root.tag != "quanta_rules" || root.getAttribute("type") != "revision") {
        throw std::runtime_error("XML Schema Error (" + xml_path + "): Expected <quanta_rules type='revision'>");
    }

    static const std::set<std::string> valid_actions = {"block", "redact", "replace", "annotate"};
    std::vector<RevisionRule> rules;
    std::set<std::string> seen_ids;
    auto rule_nodes = root.findChildren("revision_rule");
    if (rule_nodes.empty()) {
        throw std::runtime_error("XML Schema Error (" + xml_path + "): Revision rules file contains zero <revision_rule> elements");
    }

    for (const XmlNode* node : rule_nodes) {
        RevisionRule r;
        r.id = node->getAttribute("id");
        std::string ctx = xml_path + " revision_rule=" + r.id;
        if (r.id.empty() || !seen_ids.insert(r.id).second) {
            throw std::runtime_error("XML Rule Validation Error (" + xml_path + "): Empty or duplicate revision rule id '" + r.id + "'");
        }

        r.target_rule_id = node->getAttribute("target_rule_id");
        r.target_category = node->getAttribute("target_category");
        r.action = node->getAttribute("action");
        if (valid_actions.count(r.action) == 0) {
            throw std::runtime_error("XML Rule Validation Error (" + ctx + "): Unsupported revision action '" + r.action + "'");
        }

        r.priority = parseStrictInt(node->getAttribute("priority"), "priority", 0, MAX_REVISION_PRIORITY, ctx);
        r.min_severity = parseStrictInt(node->getAttribute("min_severity"), "min_severity", MIN_SEVERITY, MAX_SEVERITY, ctx);
        r.enabled = parseStrictBool(node->getAttribute("enabled"), "enabled", ctx);
        r.name = node->getChildText("name");
        r.match_pattern = node->getChildText("match_pattern");
        r.replacement = node->getChildText("replacement");
        r.advisory_note = node->getChildText("advisory_note");
        r.owner = node->getChildText("owner");
        r.rationale = node->getChildText("rationale");
        r.source_xml = xml_path;

        if (r.name.empty() || r.advisory_note.empty() || r.owner.empty() || r.rationale.empty()) {
            throw std::runtime_error("XML Rule Validation Error (" + ctx + "): Required revision metadata must not be empty");
        }
        if ((r.action == "block" || r.action == "redact" || r.action == "replace") && r.replacement.empty()) {
            throw std::runtime_error("XML Rule Validation Error (" + ctx + "): Action '" + r.action + "' requires a non-empty <replacement>");
        }
        validateRegex(r.match_pattern, r.id, xml_path);
        rules.push_back(r);
    }
    return rules;
}

std::vector<AlertRule> XmlRuleLoader::loadAlertRules(const std::string& xml_path) {
    XmlNode root = XmlParser::parseFile(xml_path);
    if (root.tag != "quanta_rules" || root.getAttribute("type") != "alert") {
        throw std::runtime_error("XML Schema Error (" + xml_path + "): Expected <quanta_rules type='alert'>");
    }

    static const std::set<std::string> valid_levels = {"LOW", "MEDIUM", "HIGH", "CRITICAL"};
    std::vector<AlertRule> rules;
    std::set<std::string> seen_ids;
    auto rule_nodes = root.findChildren("alert_rule");
    if (rule_nodes.empty()) {
        throw std::runtime_error("XML Schema Error (" + xml_path + "): Alert rules file contains zero <alert_rule> elements");
    }

    for (const XmlNode* node : rule_nodes) {
        AlertRule r;
        r.id = node->getAttribute("id");
        std::string ctx = xml_path + " alert_rule=" + r.id;
        if (r.id.empty() || !seen_ids.insert(r.id).second) {
            throw std::runtime_error("XML Rule Validation Error (" + xml_path + "): Empty or duplicate alert rule id '" + r.id + "'");
        }

        r.level = node->getAttribute("level");
        if (valid_levels.count(r.level) == 0) {
            throw std::runtime_error("XML Rule Validation Error (" + ctx + "): Unsupported alert level '" + r.level + "'");
        }
        r.min_risk_score = parseStrictInt(node->getAttribute("min_risk_score"), "min_risk_score", MIN_RISK_SCORE, MAX_RISK_SCORE, ctx);
        r.max_risk_score = parseStrictInt(node->getAttribute("max_risk_score"), "max_risk_score", r.min_risk_score, MAX_RISK_SCORE, ctx);
        r.trigger_category = node->getAttribute("trigger_category");
        r.channel = node->getAttribute("channel");
        r.escalation_priority = parseStrictInt(node->getAttribute("escalation_priority"), "escalation_priority", 0, MAX_ESCALATION_PRIORITY, ctx);
        r.enabled = parseStrictBool(node->getAttribute("enabled"), "enabled", ctx);
        r.name = node->getChildText("name");
        r.message_template = node->getChildText("message_template");
        r.action = node->getChildText("action");
        r.owner = node->getChildText("owner");
        r.rationale = node->getChildText("rationale");
        r.source_xml = xml_path;

        if (r.name.empty() || r.message_template.empty() || r.action.empty() || r.channel.empty() ||
            r.trigger_category.empty() || r.owner.empty() || r.rationale.empty()) {
            throw std::runtime_error("XML Rule Validation Error (" + ctx + "): Required alert rule metadata must not be empty");
        }
        rules.push_back(r);
    }
    return rules;
}

} // namespace quanta
