#include "analysis/XmlRuleLoader.h"
#include "analysis/XmlParser.h"
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <set>
#include <sstream>
#include <stdexcept>

namespace fs = std::filesystem;

namespace quanta {

namespace {

constexpr double CONFIDENCE_HASH_SCALE = 1000.0;

template <typename T>
void appendUniqueRules(const std::vector<T>& loaded, std::vector<T>& dest, std::set<std::string>& seen, const std::string& path_str, const std::string& kind) {
    for (const auto& r : loaded) {
        if (!seen.insert(r.id).second) {
            throw std::runtime_error("XML Directory Conflict (" + path_str + "): Duplicate " + kind + " rule id '" + r.id + "'");
        }
        dest.push_back(r);
    }
}

void feedHashStr(uint64_t& hash, const std::string& s) {
    const uint64_t prime = 0x100000001b3ULL;
    for (char c : s) {
        hash ^= static_cast<uint64_t>(static_cast<unsigned char>(c));
        hash *= prime;
    }
    hash ^= 0xFFULL;
    hash *= prime;
}

void feedHashInt(uint64_t& hash, int v) {
    const uint64_t prime = 0x100000001b3ULL;
    hash ^= static_cast<uint64_t>(v);
    hash *= prime;
}

} // namespace

std::string XmlRuleLoader::escapeXml(const std::string& raw) {
    std::string out;
    out.reserve(raw.size());
    for (char c : raw) {
        switch (c) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            case '\'': out += "&apos;"; break;
            default: out.push_back(c); break;
        }
    }
    return out;
}

std::vector<ScoringRule> XmlRuleLoader::loadScoringRules(const std::string& xml_path) {
    XmlNode root = XmlParser::parseFile(xml_path);
    if (root.tag != "quanta_rules" || root.getAttribute("type") != "scoring") {
        throw std::runtime_error("XML Schema Error (" + xml_path + "): Expected <quanta_rules type='scoring'>");
    }

    std::vector<ScoringRule> rules;
    std::set<std::string> seen_ids;
    auto rule_nodes = root.findChildren("scoring_rule");
    if (rule_nodes.empty()) {
        throw std::runtime_error("XML Schema Error (" + xml_path + "): Scoring rules file contains zero <scoring_rule> elements");
    }

    for (const XmlNode* node : rule_nodes) {
        ScoringRule r;
        r.id = node->getAttribute("id");
        std::string ctx = xml_path + " scoring_rule=" + r.id;
        if (r.id.empty() || !seen_ids.insert(r.id).second) {
            throw std::runtime_error("XML Rule Validation Error (" + xml_path + "): Empty or duplicate scoring rule id '" + r.id + "'");
        }

        r.target_category = node->getAttribute("target_category");
        r.target_rule_id = node->getAttribute("target_rule_id");
        r.weight = parseStrictDouble(node->getAttribute("weight"), "weight", MIN_SCORING_WEIGHT, MAX_SCORING_WEIGHT, ctx);
        r.bonus_points = parseStrictInt(node->getAttribute("bonus_points"), "bonus_points", MIN_SCORING_BONUS, MAX_SCORING_BONUS, ctx);
        r.min_severity = parseStrictInt(node->getAttribute("min_severity"), "min_severity", MIN_SEVERITY, MAX_SEVERITY, ctx);
        r.enabled = parseStrictBool(node->getAttribute("enabled"), "enabled", ctx);
        r.name = node->getChildText("name");
        r.owner = node->getChildText("owner");
        r.rationale = node->getChildText("rationale");
        r.source_xml = xml_path;

        if (r.name.empty() || r.target_category.empty() || r.target_rule_id.empty() ||
            r.owner.empty() || r.rationale.empty()) {
            throw std::runtime_error("XML Rule Validation Error (" + ctx + "): Required scoring metadata must not be empty");
        }
        rules.push_back(r);
    }
    return rules;
}

void XmlRuleLoader::saveScoringRules(const std::string& xml_path, const std::vector<ScoringRule>& rules) {
    if (rules.empty()) {
        throw std::runtime_error("XML Save Error (" + xml_path + "): Cannot write an empty scoring rule set");
    }
    std::ofstream out(xml_path, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        throw std::runtime_error("XML Save Error: Could not open file for writing: " + xml_path);
    }

    out << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
    out << "<quanta_rules type=\"scoring\" version=\"1.0\">\n";
    for (const auto& r : rules) {
        out << "  <scoring_rule id=\"" << escapeXml(r.id)
            << "\" target_category=\"" << escapeXml(r.target_category)
            << "\" target_rule_id=\"" << escapeXml(r.target_rule_id)
            << "\" weight=\"" << std::fixed << std::setprecision(2) << r.weight
            << "\" bonus_points=\"" << r.bonus_points
            << "\" min_severity=\"" << r.min_severity
            << "\" enabled=\"" << (r.enabled ? "true" : "false") << "\">\n";
        out << "    <name>" << escapeXml(r.name) << "</name>\n";
        out << "    <owner>" << escapeXml(r.owner) << "</owner>\n";
        out << "    <rationale>" << escapeXml(r.rationale) << "</rationale>\n";
        out << "  </scoring_rule>\n";
    }
    out << "</quanta_rules>\n";
    if (!out.good()) {
        throw std::runtime_error("XML Save Error: Write failed for file: " + xml_path);
    }
}

std::vector<PolicyProfile> XmlRuleLoader::loadProfiles(const std::string& xml_path) {
    XmlNode root = XmlParser::parseFile(xml_path);
    if (root.tag != "quanta_rules" || root.getAttribute("type") != "profile") {
        throw std::runtime_error("XML Schema Error (" + xml_path + "): Expected <quanta_rules type='profile'>");
    }

    std::vector<PolicyProfile> profiles;
    std::set<std::string> seen_names;
    auto prof_nodes = root.findChildren("profile");
    if (prof_nodes.empty()) {
        throw std::runtime_error("XML Schema Error (" + xml_path + "): Profile file contains zero <profile> elements");
    }

    for (const XmlNode* node : prof_nodes) {
        PolicyProfile p;
        p.name = node->getAttribute("name");
        std::string ctx = xml_path + " profile=" + p.name;
        if (p.name.empty() || !seen_names.insert(p.name).second) {
            throw std::runtime_error("XML Profile Validation Error (" + xml_path + "): Empty or duplicate profile '" + p.name + "'");
        }
        p.failure_threshold = parseStrictInt(node->getAttribute("failure_threshold"), "failure_threshold", MIN_RISK_SCORE, MAX_RISK_SCORE, ctx);
        p.quiet_mode = parseStrictBool(node->getAttribute("quiet_mode"), "quiet_mode", ctx);
        p.verbose_mode = parseStrictBool(node->getAttribute("verbose_mode"), "verbose_mode", ctx);
        p.description = node->getChildText("description");
        p.source_xml = xml_path;

        for (const XmlNode* cw : node->findChildren("category_weight")) {
            std::string cat = cw->getAttribute("category");
            double w = parseStrictDouble(cw->getAttribute("weight"), "weight", 0.0, MAX_CATEGORY_WEIGHT, ctx);
            if (cat.empty()) throw std::runtime_error("XML Profile Validation Error (" + ctx + "): Empty category_weight category");
            p.category_weights[cat] = w;
        }
        for (const XmlNode* ro : node->findChildren("rule_override")) {
            std::string rid = ro->getAttribute("rule_id");
            int sev = parseStrictInt(ro->getAttribute("severity"), "severity", MIN_SEVERITY, MAX_SEVERITY, ctx);
            if (rid.empty()) throw std::runtime_error("XML Profile Validation Error (" + ctx + "): Empty rule_override rule_id");
            p.rule_severity_overrides[rid] = sev;
        }
        profiles.push_back(p);
    }
    return profiles;
}

RuleBundle XmlRuleLoader::loadDirectory(const std::string& dir_path) {
    if (dir_path.empty()) {
        throw std::runtime_error("XML Rule Directory Error: Directory path must not be empty");
    }
    fs::path dir(dir_path);
    if (!fs::exists(dir) || !fs::is_directory(dir)) {
        throw std::runtime_error("XML Rule Directory Error: Directory does not exist or is not accessible: " + dir_path);
    }

    std::vector<fs::path> xml_files;
    for (const auto& entry : fs::directory_iterator(dir)) {
        if (entry.is_regular_file() && entry.path().extension() == ".xml") {
            xml_files.push_back(entry.path());
        }
    }
    std::sort(xml_files.begin(), xml_files.end());
    if (xml_files.empty()) {
        throw std::runtime_error("XML Rule Directory Error: No .xml rule files found in directory: " + dir_path);
    }

    RuleBundle bundle;
    std::set<std::string> det_ids, rev_ids, alt_ids, scr_ids;

    for (const auto& path : xml_files) {
        std::string path_str = path.generic_string();
        XmlNode root = XmlParser::parseFile(path_str);
        if (root.tag != "quanta_rules") {
            throw std::runtime_error("XML Schema Error (" + path_str + "): Expected root <quanta_rules>, got <" + root.tag + ">");
        }
        std::string type = root.getAttribute("type");
        if (type == "detection") {
            appendUniqueRules(loadDetectionRules(path_str), bundle.detection_rules, det_ids, path_str, "detection");
            ConfidenceCalibration cal = loadConfidenceCalibration(path_str);
            if (cal.configured) bundle.calibration = cal;
        } else if (type == "revision") {
            appendUniqueRules(loadRevisionRules(path_str), bundle.revision_rules, rev_ids, path_str, "revision");
        } else if (type == "alert") {
            appendUniqueRules(loadAlertRules(path_str), bundle.alert_rules, alt_ids, path_str, "alert");
        } else if (type == "scoring") {
            appendUniqueRules(loadScoringRules(path_str), bundle.scoring_rules, scr_ids, path_str, "scoring");
        } else if (type == "profile") {
            auto loaded_profiles = loadProfiles(path_str);
            for (const auto& prof : loaded_profiles) {
                for (const auto& existing : bundle.profiles) {
                    if (existing.name == prof.name) {
                        throw std::runtime_error("XML Directory Conflict (" + path_str + "): Duplicate profile '" + prof.name + "'");
                    }
                }
                bundle.profiles.push_back(prof);
            }
        } else {
            throw std::runtime_error("XML Schema Error (" + path_str + "): Unknown quanta_rules type '" + type + "'");
        }
        bundle.loaded_files.push_back(path_str);
    }

    bundle.checksum = computeBundleChecksum(bundle);
    return bundle;
}

std::string XmlRuleLoader::computeBundleChecksum(const RuleBundle& bundle) {
    uint64_t hash = 0xcbf29ce484222325ULL;
    for (const auto& r : bundle.detection_rules) {
        feedHashStr(hash, r.id); feedHashStr(hash, r.name); feedHashStr(hash, r.category);
        feedHashStr(hash, r.pattern); feedHashInt(hash, r.default_severity);
        feedHashInt(hash, static_cast<int>(r.base_confidence * CONFIDENCE_HASH_SCALE));
        feedHashInt(hash, r.deprecated ? 1 : 0); feedHashStr(hash, r.source_xml);
    }
    for (const auto& r : bundle.revision_rules) {
        feedHashStr(hash, r.id); feedHashStr(hash, r.name); feedHashStr(hash, r.target_rule_id);
        feedHashStr(hash, r.target_category); feedHashStr(hash, r.action);
        feedHashInt(hash, r.priority); feedHashInt(hash, r.min_severity);
        feedHashInt(hash, r.enabled ? 1 : 0); feedHashStr(hash, r.match_pattern);
        feedHashStr(hash, r.replacement); feedHashStr(hash, r.source_xml);
    }
    for (const auto& r : bundle.alert_rules) {
        feedHashStr(hash, r.id); feedHashStr(hash, r.name); feedHashStr(hash, r.level);
        feedHashInt(hash, r.min_risk_score); feedHashInt(hash, r.max_risk_score);
        feedHashStr(hash, r.trigger_category); feedHashStr(hash, r.channel);
        feedHashInt(hash, r.escalation_priority); feedHashInt(hash, r.enabled ? 1 : 0);
        feedHashStr(hash, r.message_template); feedHashStr(hash, r.source_xml);
    }
    for (const auto& r : bundle.scoring_rules) {
        feedHashStr(hash, r.id); feedHashStr(hash, r.name); feedHashStr(hash, r.target_category);
        feedHashStr(hash, r.target_rule_id); feedHashInt(hash, static_cast<int>(r.weight * WEIGHT_PRECISION_SCALE));
        feedHashInt(hash, r.bonus_points); feedHashInt(hash, r.min_severity);
        feedHashInt(hash, r.enabled ? 1 : 0); feedHashStr(hash, r.source_xml);
    }
    for (const auto& p : bundle.profiles) {
        feedHashStr(hash, p.name); feedHashInt(hash, p.failure_threshold);
        feedHashInt(hash, p.quiet_mode ? 1 : 0); feedHashInt(hash, p.verbose_mode ? 1 : 0);
        for (const auto& [cat, w] : p.category_weights) {
            feedHashStr(hash, cat);
            feedHashInt(hash, static_cast<int>(w * WEIGHT_PRECISION_SCALE));
        }
        for (const auto& [rid, sev] : p.rule_severity_overrides) {
            feedHashStr(hash, rid);
            feedHashInt(hash, sev);
        }
    }

    std::ostringstream oss;
    oss << std::hex << std::setw(16) << std::setfill('0') << hash;
    return oss.str();
}

} // namespace quanta
