#include "analysis/AnalysisEngine.h"
#include "analysis/XmlRuleLoader.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <regex>
#include <set>
#include <sstream>
#include <stdexcept>

namespace quanta {

namespace {

constexpr int MIN_RULE_SEVERITY = 1;
constexpr int MAX_RULE_SEVERITY = 10;
constexpr double CONFIDENCE_SORT_EPSILON = 0.001;
constexpr long INLINE_SUPPRESSION_PROXIMITY_CHARS = 100;
constexpr const char* UNBOUNDED_SUPPRESSION_EXPIRATION = "unbounded";

void safeGmtime(const std::time_t* time_val, std::tm* tm_out) {
#ifdef _WIN32
    if (gmtime_s(tm_out, time_val) != 0) {
        throw std::runtime_error("Failed to convert UTC timestamp via gmtime_s");
    }
#else
    if (gmtime_r(time_val, tm_out) == nullptr) {
        throw std::runtime_error("Failed to convert UTC timestamp via gmtime_r");
    }
#endif
}

} // namespace

AnalysisEngine::AnalysisEngine(const std::string& rules_dir) {
    loadRulesFromDirectory(rules_dir);
}

void AnalysisEngine::loadRulesFromDirectory(const std::string& rules_dir) {
    RuleBundle bundle = XmlRuleLoader::loadDirectory(rules_dir);
    if (bundle.detection_rules.empty()) {
        throw std::runtime_error("XML Rule Directory Error: No detection rules found in directory: " + rules_dir);
    }

    std::set<std::string> existing_ids;
    for (const auto& existing : rules) {
        existing_ids.insert(existing.id);
    }
    for (const auto& r : bundle.detection_rules) {
        if (!existing_ids.insert(r.id).second) {
            throw std::runtime_error("Duplicate detection rule id '" + r.id + "' while loading directory: " + rules_dir);
        }
        rules.push_back(r);
    }

    for (const auto& file : bundle.loaded_files) {
        if (std::find(loaded_xml_files.begin(), loaded_xml_files.end(), file) == loaded_xml_files.end()) {
            loaded_xml_files.push_back(file);
        }
    }
    if (bundle.calibration.configured) {
        calibration_ = bundle.calibration;
    }
}

void AnalysisEngine::loadRulesFromXml(const std::string& xml_path) {
    std::vector<Rule> loaded = XmlRuleLoader::loadDetectionRules(xml_path);
    ConfidenceCalibration cal = XmlRuleLoader::loadConfidenceCalibration(xml_path);
    if (cal.configured) calibration_ = cal;
    std::set<std::string> existing_ids;
    for (const auto& existing : rules) {
        existing_ids.insert(existing.id);
    }
    for (const auto& r : loaded) {
        if (!existing_ids.insert(r.id).second) {
            throw std::runtime_error("Duplicate detection rule id '" + r.id + "' while loading XML file: " + xml_path);
        }
        rules.push_back(r);
    }
    if (std::find(loaded_xml_files.begin(), loaded_xml_files.end(), xml_path) == loaded_xml_files.end()) {
        loaded_xml_files.push_back(xml_path);
    }
}

void AnalysisEngine::reloadRulesFromDirectory(const std::string& rules_dir) {
    RuleBundle bundle = XmlRuleLoader::loadDirectory(rules_dir);
    if (bundle.detection_rules.empty()) {
        throw std::runtime_error("XML Rule Directory Error: No detection rules found in directory: " + rules_dir);
    }
    rules = std::move(bundle.detection_rules);
    loaded_xml_files = std::move(bundle.loaded_files);
    calibration_ = bundle.calibration;
}

void AnalysisEngine::clearRules() {
    rules.clear();
    loaded_xml_files.clear();
}

void AnalysisEngine::addRule(const Rule& rule) {
    if (rule.id.empty() || rule.pattern.empty()) {
        throw std::runtime_error("Invalid Rule: id and pattern must not be empty");
    }
    // Validate regex eagerly so errors propagate immediately
    std::regex compiled(rule.pattern, std::regex_constants::icase);
    (void)compiled;
    rules.push_back(rule);
}

void AnalysisEngine::setRuleSeverityOverride(const std::string& rule_id, int severity) {
    if (severity < MIN_RULE_SEVERITY || severity > MAX_RULE_SEVERITY) {
        throw std::runtime_error("Invalid severity override for rule '" + rule_id + "': must be between 1 and 10");
    }
    severity_overrides[rule_id] = severity;
}

bool AnalysisEngine::isRuleEnabled(const std::string& rule_id) const {
    for (const auto& r : rules) {
        if (r.id == rule_id) {
            return !r.deprecated && disabled_rules.count(rule_id) == 0;
        }
    }
    throw std::runtime_error("AnalysisEngine Error: Detection rule '" + rule_id + "' not found");
}

void AnalysisEngine::setRuleEnabled(const std::string& rule_id, bool enabled) {
    bool exists = false;
    for (const auto& r : rules) {
        if (r.id == rule_id) {
            exists = true;
            break;
        }
    }
    if (!exists) {
        throw std::runtime_error("AnalysisEngine Error: Detection rule '" + rule_id + "' not found");
    }
    if (enabled) {
        disabled_rules.erase(rule_id);
    } else {
        disabled_rules.insert(rule_id);
    }
}

void AnalysisEngine::toggleRuleEnabled(const std::string& rule_id) {
    bool currently_enabled = isRuleEnabled(rule_id);
    setRuleEnabled(rule_id, !currently_enabled);
}

int AnalysisEngine::getEnabledRuleCount() const {
    int count = 0;
    for (const auto& r : rules) {
        if (!r.deprecated && disabled_rules.count(r.id) == 0) {
            count++;
        }
    }
    return count;
}

std::vector<Finding> AnalysisEngine::analyze(const std::string& text, const std::string& source_name) {
    std::vector<Finding> findings;

    for (const auto& rule : rules) {
        if (rule.deprecated || disabled_rules.count(rule.id) > 0) continue;

        std::regex re(rule.pattern, std::regex_constants::icase);
        auto words_begin = std::sregex_iterator(text.begin(), text.end(), re);
        auto words_end = std::sregex_iterator();

        for (std::sregex_iterator i = words_begin; i != words_end; ++i) {
            std::smatch match = *i;
            Finding f;
            f.rule_id = rule.id;
            f.rule_name = rule.name;
            f.category = rule.category;

            // Item 1: Severity override
            if (severity_overrides.count(rule.id)) {
                f.severity = severity_overrides.at(rule.id);
            } else {
                f.severity = rule.default_severity;
            }

            f.rationale = rule.rationale;
            f.remediation = rule.remediation;
            f.matched_text = match.str();
            f.start_pos = static_cast<size_t>(match.position());
            f.end_pos = f.start_pos + static_cast<size_t>(match.length());
            f.source_file = source_name;
            f.source_type = rule.source_xml.empty() ? "rule" : "xml_rule";
            f.evidence = match.str(); // Item 145

            // Item 2: XML-calibrated or pure statistical match-density confidence scoring
            if (calibration_.configured) {
                double length_factor = std::min(
                    calibration_.max_length_boost,
                    static_cast<double>(match.length()) / calibration_.length_divisor);
                double position_factor = (f.start_pos < calibration_.early_window_chars)
                    ? calibration_.early_position_boost
                    : 0.0;
                f.confidence = std::min(1.0, rule.base_confidence + length_factor + position_factor);
            } else {
                double match_density = text.empty()
                    ? 0.0
                    : (static_cast<double>(match.length()) / static_cast<double>(text.size()));
                f.confidence = std::min(1.0, rule.base_confidence + match_density);
            }

            f.fingerprint = generateFingerprint(f);

            // Item 147: Stable ID using fingerprint and position
            f.stable_id = f.fingerprint + "@" + std::to_string(f.start_pos);

            f.status = "new"; // Item 144

            // Item 143: Thread-safe ISO 8601 UTC timestamp
            auto now = std::chrono::system_clock::now();
            std::time_t now_time = std::chrono::system_clock::to_time_t(now);
            std::tm tm_buf{};
            safeGmtime(&now_time, &tm_buf);
            std::stringstream time_ss;
            time_ss << std::put_time(&tm_buf, "%Y-%m-%dT%H:%M:%SZ");
            f.first_seen = time_ss.str();

            if (suppressions.count(f.fingerprint)) {
                f.suppressed = true;
                f.suppression_reason = suppressions[f.fingerprint];
                f.status = "suppressed"; // Item 144
            }

            findings.push_back(f);
        }
    }

    processInlineSuppressions(text, findings);

    // Item 18: Duplicate finding collapse
    std::sort(findings.begin(), findings.end(), [](const Finding& a, const Finding& b) {
        if (a.rule_id != b.rule_id) return a.rule_id < b.rule_id;
        if (a.matched_text != b.matched_text) return a.matched_text < b.matched_text;
        return a.start_pos < b.start_pos;
    });

    auto last = std::unique(findings.begin(), findings.end(), [](const Finding& a, const Finding& b) {
        return a.rule_id == b.rule_id &&
               a.matched_text == b.matched_text &&
               std::abs(static_cast<long>(a.start_pos) - static_cast<long>(b.start_pos)) < 2;
    });
    findings.erase(last, findings.end());

    // Item 13: Deterministic severity/confidence/position ordering
    std::sort(findings.begin(), findings.end(), [](const Finding& a, const Finding& b) {
        if (a.severity != b.severity) return a.severity > b.severity;
        if (std::abs(a.confidence - b.confidence) > CONFIDENCE_SORT_EPSILON) return a.confidence > b.confidence;
        return a.start_pos < b.start_pos;
    });

    return findings;
}

void AnalysisEngine::processInlineSuppressions(const std::string& text, std::vector<Finding>& findings) {
    // Item 14, 15, 16: Inline suppression with reasons and expiration
    std::regex suppress_re("quanta-suppress\\s+(?:\"([^\"]+)\"|(\\S+))(?:\\s+reason=\"([^\"]*)\")?(?:\\s+until=\"([^\"]*)\")?", std::regex_constants::icase);
    auto words_begin = std::sregex_iterator(text.begin(), text.end(), suppress_re);
    auto words_end = std::sregex_iterator();

    for (std::sregex_iterator i = words_begin; i != words_end; ++i) {
        std::smatch match = *i;
        std::string target = match[1].matched ? match[1].str() : match[2].str();
        constexpr size_t REASON_GROUP_IDX = 3;
        constexpr size_t UNTIL_GROUP_IDX = 4;
        std::string reason = match[REASON_GROUP_IDX].matched ? match[REASON_GROUP_IDX].str() : "No reason provided";
        std::string until = match[UNTIL_GROUP_IDX].matched ? match[UNTIL_GROUP_IDX].str() : UNBOUNDED_SUPPRESSION_EXPIRATION;
        size_t suppress_pos = static_cast<size_t>(match.position());

        for (auto& f : findings) {
            bool id_match = (normalize(f.rule_id) == normalize(target));
            bool name_match = (normalize(f.rule_name) == normalize(target));

            if (id_match || name_match) {
                if (std::abs(static_cast<long>(f.start_pos) - static_cast<long>(suppress_pos)) < INLINE_SUPPRESSION_PROXIMITY_CHARS) {
                    f.suppressed = true;
                    f.suppression_reason = "Inline: " + reason;
                    f.suppression_expiration = until;
                    f.status = "suppressed";
                }
            }
        }
    }
}

std::string AnalysisEngine::normalize(const std::string& s) {
    std::string res = s;
    res.erase(std::remove_if(res.begin(), res.end(), [](unsigned char c) { return std::isspace(c); }), res.end());
    std::transform(res.begin(), res.end(), res.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return res;
}

std::string AnalysisEngine::generateFingerprint(const Finding& f) {
    std::stringstream ss;
    ss << f.rule_id << ":" << normalize(f.matched_text);
    return ss.str();
}

void AnalysisEngine::suppressFinding(const std::string& fingerprint, const std::string& reason) {
    suppressions[fingerprint] = reason;
}

} // namespace quanta
