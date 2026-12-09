#include "analysis/ArtifactAuditor.h"
#include "analysis/XmlParser.h"
#include "app/Reporter.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <stdexcept>

namespace fs = std::filesystem;

namespace quanta {

namespace {

constexpr int STATIC_SYNTAX_SEVERITY = 7;
constexpr int MAX_JSON_NESTING_DEPTH = 64;
constexpr size_t UNICODE_ESCAPE_HEX_DIGITS = 4;
constexpr size_t LITERAL_TRUE_LEN = 4;
constexpr size_t LITERAL_FALSE_LEN = 5;
constexpr size_t LITERAL_NULL_LEN = 4;
constexpr unsigned char ASCII_CONTROL_LIMIT = 0x20;

class StrictJsonValidator {
public:
    explicit StrictJsonValidator(const std::string& input) : src_(input), pos_(0), depth_(0) {}

    bool validate(std::string& error_out) {
        try {
            skipWs();
            if (eof()) {
                error_out = "Empty JSON document";
                return false;
            }
            parseValue();
            skipWs();
            if (!eof()) {
                error_out = "Unexpected trailing content at byte " + std::to_string(pos_);
                return false;
            }
            return true;
        } catch (const std::exception& e) {
            error_out = e.what();
            return false;
        }
    }

private:
    const std::string& src_;
    size_t pos_;
    int depth_;

    bool eof() const { return pos_ >= src_.size(); }
    char peek() const { return eof() ? '\0' : src_[pos_]; }
    void skipWs() {
        while (!eof() && (src_[pos_] == ' ' || src_[pos_] == '\t' || src_[pos_] == '\r' || src_[pos_] == '\n')) pos_++;
    }

    [[noreturn]] void fail(const std::string& msg) const {
        throw std::runtime_error("JSON syntax error at offset " + std::to_string(pos_) + ": " + msg);
    }

    void parseValue() {
        skipWs();
        if (eof()) fail("Unexpected end of JSON input");
        char c = peek();
        if (c == '{') parseObject();
        else if (c == '[') parseArray();
        else if (c == '"') parseString();
        else if (c == 't') parseLiteral("true", LITERAL_TRUE_LEN);
        else if (c == 'f') parseLiteral("false", LITERAL_FALSE_LEN);
        else if (c == 'n') parseLiteral("null", LITERAL_NULL_LEN);
        else if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) parseNumber();
        else fail("Unexpected token");
    }

    void parseLiteral(const char* lit, size_t len) {
        if (src_.compare(pos_, len, lit) != 0) fail(std::string("Expected '") + lit + "'");
        pos_ += len;
    }

    void parseUnicodeEscape() {
        if (pos_ + UNICODE_ESCAPE_HEX_DIGITS > src_.size()) fail("Truncated \\u escape");
        for (size_t i = 0; i < UNICODE_ESCAPE_HEX_DIGITS; ++i) {
            if (!std::isxdigit(static_cast<unsigned char>(src_[pos_++]))) fail("Invalid hex digit in \\u escape");
        }
    }

    void parseString() {
        if (peek() != '"') fail("Expected '\"'");
        pos_++;
        while (!eof()) {
            unsigned char c = static_cast<unsigned char>(src_[pos_++]);
            if (c == '"') return;
            if (c < ASCII_CONTROL_LIMIT) fail("Unescaped control character in string");
            if (c != '\\') continue;
            if (eof()) fail("Unterminated escape sequence");
            char esc = src_[pos_++];
            if (esc == '"' || esc == '\\' || esc == '/' || esc == 'b' ||
                esc == 'f' || esc == 'n' || esc == 'r' || esc == 't') {
                continue;
            }
            if (esc == 'u') {
                parseUnicodeEscape();
                continue;
            }
            fail("Invalid escape sequence");
        }
        fail("Unterminated string literal");
    }

    void parseNumber() {
        if (peek() == '-') pos_++;
        if (eof()) fail("Incomplete number");
        if (peek() == '0') {
            pos_++;
        } else if (std::isdigit(static_cast<unsigned char>(peek()))) {
            while (!eof() && std::isdigit(static_cast<unsigned char>(peek()))) pos_++;
        } else {
            fail("Invalid number format");
        }
        if (!eof() && peek() == '.') {
            pos_++;
            if (eof() || !std::isdigit(static_cast<unsigned char>(peek()))) fail("Expected digits after decimal point");
            while (!eof() && std::isdigit(static_cast<unsigned char>(peek()))) pos_++;
        }
        if (!eof() && (peek() == 'e' || peek() == 'E')) {
            pos_++;
            if (!eof() && (peek() == '+' || peek() == '-')) pos_++;
            if (eof() || !std::isdigit(static_cast<unsigned char>(peek()))) fail("Expected digits in exponent");
            while (!eof() && std::isdigit(static_cast<unsigned char>(peek()))) pos_++;
        }
    }

    void parseObject() {
        if (++depth_ > MAX_JSON_NESTING_DEPTH) fail("Maximum JSON nesting depth exceeded");
        pos_++; // '{'
        skipWs();
        if (!eof() && peek() == '}') { pos_++; depth_--; return; }
        while (true) {
            skipWs();
            parseString();
            skipWs();
            if (eof() || peek() != ':') fail("Expected ':' after object key");
            pos_++;
            parseValue();
            skipWs();
            if (eof()) fail("Unterminated JSON object");
            if (peek() == '}') { pos_++; depth_--; return; }
            if (peek() != ',') fail("Expected ',' or '}' in object");
            pos_++;
        }
    }

    void parseArray() {
        if (++depth_ > MAX_JSON_NESTING_DEPTH) fail("Maximum JSON nesting depth exceeded");
        pos_++; // '['
        skipWs();
        if (!eof() && peek() == ']') { pos_++; depth_--; return; }
        while (true) {
            parseValue();
            skipWs();
            if (eof()) fail("Unterminated JSON array");
            if (peek() == ']') { pos_++; depth_--; return; }
            if (peek() != ',') fail("Expected ',' or ']' in array");
            pos_++;
        }
    }
};

std::string toLowerCopy(const std::string& s) {
    std::string out = s;
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return out;
}

} // namespace

ArtifactAuditor::ArtifactAuditor(AnalysisEngine& engine, RiskScorer& scorer, AlertingSystem& alerter)
    : engine_(engine), scorer_(scorer), alerter_(alerter) {}

std::string ArtifactAuditor::formatToString(ArtifactFormat format) {
    switch (format) {
        case ArtifactFormat::JSON: return "json";
        case ArtifactFormat::XML: return "xml";
        case ArtifactFormat::TEXT: return "text";
    }
    throw std::runtime_error("Unknown ArtifactFormat value");
}

bool ArtifactAuditor::classifyExtension(const std::string& ext_lower, ArtifactFormat& out_format) {
    if (ext_lower == ".json") {
        out_format = ArtifactFormat::JSON;
        return true;
    }
    if (ext_lower == ".xml") {
        out_format = ArtifactFormat::XML;
        return true;
    }
    static const std::set<std::string> text_exts = {
        ".txt", ".md", ".log", ".csv", ".yaml", ".yml", ".cfg", ".ini", ".conf"
    };
    if (text_exts.count(ext_lower) > 0) {
        out_format = ArtifactFormat::TEXT;
        return true;
    }
    return false;
}

bool ArtifactAuditor::validateJsonSyntax(const std::string& content, std::string& error_out) {
    StrictJsonValidator validator(content);
    return validator.validate(error_out);
}

std::string ArtifactAuditor::readFileBytes(const std::string& full_path) {
    std::ifstream in(full_path, std::ios::binary);
    if (!in.is_open()) {
        throw std::runtime_error("Artifact Audit Error: Failed to open file '" + full_path + "'");
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

Finding ArtifactAuditor::makeStructuralFinding(
    const std::string& rule_id,
    const std::string& rule_name,
    const std::string& detail,
    const std::string& relative_path) {
    Finding f;
    f.rule_id = rule_id;
    f.rule_name = rule_name;
    f.category = "reliability";
    f.severity = STATIC_SYNTAX_SEVERITY;
    f.confidence = 1.0;
    f.rationale = detail;
    f.remediation = "Fix structural artifact syntax before shipping or ingesting this artifact.";
    f.matched_text = detail;
    f.source_file = relative_path;
    f.source_type = "static_syntax";
    f.evidence = detail;
    f.fingerprint = rule_id + ":" + relative_path;
    f.stable_id = f.fingerprint + "@0";
    f.status = "new";
    return f;
}

ArtifactAuditResult ArtifactAuditor::auditFile(
    const std::string& full_path,
    const std::string& relative_path,
    ArtifactFormat format,
    const ArtifactAuditOptions& options) const {
    std::string content = readFileBytes(full_path);

    ArtifactAuditResult res;
    res.relative_path = relative_path;
    res.format = format;

    std::vector<Finding> findings = engine_.analyze(content, relative_path);

    if (format == ArtifactFormat::JSON) {
        std::string json_err;
        if (!validateJsonSyntax(content, json_err)) {
            res.syntax_valid = false;
            res.syntax_error = json_err;
            findings.push_back(makeStructuralFinding("STATIC_JSON_SYNTAX", "Malformed JSON Artifact", json_err, relative_path));
        }
    } else if (format == ArtifactFormat::XML) {
        try {
            (void)XmlParser::parseString(content, relative_path);
        } catch (const std::exception& e) {
            res.syntax_valid = false;
            res.syntax_error = e.what();
            findings.push_back(makeStructuralFinding("STATIC_XML_SYNTAX", "Malformed XML Artifact", e.what(), relative_path));
        }
    } else if (content.find('\0') != std::string::npos) {
        res.syntax_valid = false;
        res.syntax_error = "Unexpected NUL byte in text artifact";
        findings.push_back(makeStructuralFinding("STATIC_TEXT_INTEGRITY", "Corrupted Text Artifact", res.syntax_error, relative_path));
    }

    Reporter::sortFindings(findings);
    findings = Reporter::filterFindings(findings, options.min_severity, options.filter_category, "");

    res.findings = findings;
    res.score_breakdown = scorer_.evaluateWithBreakdown(res.findings);
    res.risk_score = res.score_breakdown.final_score;
    res.active_violations = res.score_breakdown.active_findings;

    auto alerts = alerter_.evaluateAlerts(res.risk_score, res.findings);
    res.alerts_triggered = static_cast<int>(alerts.size());
    for (const auto& ev : alerts) {
        if (ev.escalation_priority > res.max_alert_priority) {
            res.max_alert_priority = ev.escalation_priority;
        }
    }
    return res;
}

DirectoryAuditReport ArtifactAuditor::auditDirectory(
    const std::string& dir_path,
    const ArtifactAuditOptions& options) const {
    if (dir_path.empty()) {
        throw std::runtime_error("Artifact Audit Error: Directory path must not be empty");
    }
    fs::path root(dir_path);
    if (!fs::exists(root) || !fs::is_directory(root)) {
        throw std::runtime_error("Artifact Audit Error: Directory does not exist or is not accessible: " + dir_path);
    }

    std::string fmt_filter = toLowerCopy(options.filter_format);
    if (!fmt_filter.empty() && fmt_filter != "json" && fmt_filter != "xml" && fmt_filter != "text") {
        throw std::runtime_error("Artifact Audit Error: Unsupported --filter-format '" + options.filter_format + "' (expected json, xml, or text)");
    }

    struct PendingFile {
        std::string rel_path;
        std::string full_path;
        ArtifactFormat format;
    };
    std::vector<PendingFile> targets;

    for (const auto& entry : fs::recursive_directory_iterator(root)) {
        if (!entry.is_regular_file()) continue;
        std::string rel = fs::relative(entry.path(), root).generic_string();
        if (rel.find(".git/") != std::string::npos || rel.rfind(".git", 0) == 0) continue;

        ArtifactFormat fmt = ArtifactFormat::TEXT;
        std::string ext = toLowerCopy(entry.path().extension().string());
        if (!classifyExtension(ext, fmt)) continue;
        if (!fmt_filter.empty() && formatToString(fmt) != fmt_filter) continue;
        targets.push_back({rel, entry.path().string(), fmt});
    }

    std::sort(targets.begin(), targets.end(), [](const PendingFile& a, const PendingFile& b) {
        return a.rel_path < b.rel_path;
    });

    DirectoryAuditReport report;
    report.directory_path = root.generic_string();
    report.violations_by_format["json"] = 0;
    report.violations_by_format["xml"] = 0;
    report.violations_by_format["text"] = 0;

    int score_sum = 0;
    for (const auto& t : targets) {
        ArtifactAuditResult item = auditFile(t.full_path, t.rel_path, t.format, options);
        report.files_scanned++;
        if (t.format == ArtifactFormat::JSON) report.json_files_scanned++;
        else if (t.format == ArtifactFormat::XML) report.xml_files_scanned++;
        else report.text_files_scanned++;

        if (!item.syntax_valid) report.syntax_invalid_files++;
        report.total_violations += item.active_violations;
        report.violations_by_format[formatToString(t.format)] += item.active_violations;
        for (const auto& f : item.findings) {
            if (!f.suppressed) report.violations_by_category[f.category]++;
        }
        score_sum += item.risk_score;
        if (item.risk_score > report.max_risk_score) report.max_risk_score = item.risk_score;
        report.artifacts.push_back(std::move(item));
    }

    report.mean_risk_score = (report.files_scanned > 0)
        ? static_cast<int>(std::round(static_cast<double>(score_sum) / static_cast<double>(report.files_scanned)))
        : 0;
    report.compliance_score = std::max(MIN_RISK_SCORE, MAX_RISK_SCORE - report.mean_risk_score);
    return report;
}

} // namespace quanta
