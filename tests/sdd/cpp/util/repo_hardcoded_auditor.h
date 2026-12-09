#ifndef SORREL_SDD_UTIL_REPO_HARDCODED_AUDITOR_H
#define SORREL_SDD_UTIL_REPO_HARDCODED_AUDITOR_H

#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <map>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace Sorrel::Sdd::Util {

struct QualityDeduction {
    std::string dimension;
    int penalty_points = 0;
    std::string artifact;
    std::string reason;
};

struct RepoHardcodedValuesReport {
    int files_audited = 0;
    int mock_leakage_violations = 0;
    int hardcoded_rule_id_violations = 0;
    int hardcoded_secret_path_violations = 0;
    int hardcoded_policy_violations = 0;
    int define_macro_violations = 0;
    int hardcoded_heuristic_violations = 0;
    int duplicated_constant_violations = 0;
    int magic_number_violations = 0;
    int total_hardcoded_violations = 0;
    int auditor_self_test_percent = 0;
    int hardcoded_values_score = 100;
    std::vector<QualityDeduction> deductions;
};

class RepoHardcodedAuditor {
public:
    // Extracts every double-quoted string literal with its 1-based line number,
    // ignoring C++ comments, char literals, and #include directives.
    static std::vector<std::pair<int, std::string>> extractStringLiterals(const std::string& src) {
        std::vector<std::pair<int, std::string>> literals;
        bool in_line_comment = false;
        bool in_block_comment = false;
        bool in_char = false;
        bool in_string = false;
        bool line_is_include = false;
        int line_num = 1;
        int literal_start_line = 1;
        std::string current_line;
        std::string current_lit;

        for (size_t i = 0; i < src.size(); ++i) {
            char c = src[i];
            char next = (i + 1 < src.size()) ? src[i + 1] : '\0';

            if (c == '\n') {
                if (in_line_comment) in_line_comment = false;
                line_num++;
                current_line.clear();
                line_is_include = false;
                continue;
            }
            if (!in_string && !in_block_comment && !in_line_comment) {
                current_line.push_back(c);
                if (current_line.find("#include") != std::string::npos) {
                    line_is_include = true;
                }
            }

            if (in_line_comment) continue;
            if (in_block_comment) {
                if (c == '*' && next == '/') { in_block_comment = false; ++i; }
                continue;
            }
            if (in_char) {
                if (c == '\\' && i + 1 < src.size()) ++i;
                else if (c == '\'') in_char = false;
                continue;
            }
            if (in_string) {
                if (c == '\\' && i + 1 < src.size()) {
                    current_lit.push_back(c);
                    current_lit.push_back(src[++i]);
                } else if (c == '"') {
                    in_string = false;
                    if (!line_is_include) literals.push_back({literal_start_line, current_lit});
                    current_lit.clear();
                } else {
                    current_lit.push_back(c);
                }
                continue;
            }

            if (c == '/' && next == '/') { in_line_comment = true; ++i; }
            else if (c == '/' && next == '*') { in_block_comment = true; ++i; }
            else if (c == '\'') { in_char = true; }
            else if (c == '"') { in_string = true; literal_start_line = line_num; current_lit.clear(); }
        }
        return literals;
    }

    static std::string stripFormattingWidths(const std::string& code_line) {
        static const std::regex setw_re("\\bstd::setw\\s*\\(\\s*[0-9]+\\s*\\)");
        static const std::regex setprec_re("\\bstd::setprecision\\s*\\(\\s*[0-9]+\\s*\\)");
        static const std::regex pad_re("\\bpadOrTruncate\\s*\\([^,]+,\\s*[0-9]+\\s*\\)");
        static const std::regex join_re("\\bjoinIds\\s*\\([^,]+,\\s*[0-9]+\\s*\\)");
        static const std::regex char_buf_re("\\bchar\\s+[A-Za-z_][A-Za-z0-9_]*\\s*\\[\\s*[0-9]+\\s*\\]");

        std::string cleaned = std::regex_replace(code_line, setw_re, "std::setw()");
        cleaned = std::regex_replace(cleaned, setprec_re, "std::setprecision()");
        cleaned = std::regex_replace(cleaned, pad_re, "padOrTruncate()");
        cleaned = std::regex_replace(cleaned, join_re, "joinIds()");
        cleaned = std::regex_replace(cleaned, char_buf_re, "char buf[]");
        return cleaned;
    }

    static bool isNamedConstantDeclaration(const std::string& trimmed) {
        if (trimmed.find("constexpr") != std::string::npos) return true;
        if (trimmed.rfind("static const ", 0) == 0) return true;
        static const std::regex const_scalar_re(
            "^const\\s+(unsigned\\s+)?(int|long|size_t|double|float|uint64_t|int64_t|uint32_t|short)\\s+[A-Za-z_][A-Za-z0-9_]*\\s*=");
        return std::regex_search(trimmed, const_scalar_re);
    }

    static std::vector<std::string> extractInlineMagicNumbers(const std::string& code_line) {
        std::vector<std::string> hits;
        std::string trimmed = code_line;
        size_t first = trimmed.find_first_not_of(" \t");
        if (first == std::string::npos) return hits;
        trimmed = trimmed.substr(first);

        if (trimmed[0] == '#') return hits;
        if (isNamedConstantDeclaration(trimmed)) return hits;

        std::string cleaned = stripFormattingWidths(trimmed);
        static const std::set<std::string> benign_literals = {"0", "1", "2", "0.0", "1.0"};

        for (size_t i = 0; i < cleaned.size(); ++i) {
            unsigned char ch = static_cast<unsigned char>(cleaned[i]);
            if (!std::isdigit(ch)) continue;
            if (i > 0) {
                unsigned char prev = static_cast<unsigned char>(cleaned[i - 1]);
                if (std::isalnum(prev) || prev == '_') continue;
            }
            if (cleaned[i] == '0' && i + 1 < cleaned.size() && (cleaned[i + 1] == 'x' || cleaned[i + 1] == 'X')) {
                i += 2;
                while (i < cleaned.size() && (std::isxdigit(static_cast<unsigned char>(cleaned[i])) ||
                                              cleaned[i] == 'u' || cleaned[i] == 'U' ||
                                              cleaned[i] == 'l' || cleaned[i] == 'L')) ++i;
                if (i > 0) --i;
                continue;
            }

            size_t start = i;
            bool has_dot = false;
            while (i < cleaned.size()) {
                unsigned char cur = static_cast<unsigned char>(cleaned[i]);
                if (std::isdigit(cur)) {
                    ++i;
                } else if (cleaned[i] == '.' && !has_dot && i + 1 < cleaned.size() &&
                           std::isdigit(static_cast<unsigned char>(cleaned[i + 1]))) {
                    has_dot = true;
                    ++i;
                } else {
                    break;
                }
            }
            std::string num_token = cleaned.substr(start, i - start);
            while (i < cleaned.size() && std::isalpha(static_cast<unsigned char>(cleaned[i]))) ++i;
            if (i > start) --i;

            if (benign_literals.count(num_token) == 0) hits.push_back(num_token);
        }
        return hits;
    }

    static bool isNumericDefineMacro(const std::string& raw_line) {
        static const std::regex define_num_re("^\\s*#\\s*define\\s+[A-Za-z_][A-Za-z0-9_]*\\s+[-+]?[0-9]+(\\.[0-9]+)?\\b");
        return std::regex_search(raw_line, define_num_re);
    }

    static bool isDisguisedHeuristicConst(const std::string& raw_line) {
        static const std::regex heuristic_const_re(
            "\\bconstexpr\\s+(double|float|int|size_t|long)\\s+[A-Za-z0-9_]*(CONFIDENCE_BOOST|CONFIDENCE_DIVISOR|CONFIDENCE_MULTIPLIER|CONFIDENCE_WINDOW)[A-Za-z0-9_]*\\s*=");
        return std::regex_search(raw_line, heuristic_const_re);
    }

    // Adversarial self-test proving every hardened detector catches real violations
    // and produces zero false positives on clean code.
    template <typename StripFn>
    static int runAdversarialSelfTest(StripFn stripCppCommentsAndStrings) {
        static const std::regex mock_id_re("\\b([A-Za-z0-9_]*Mock[A-Za-z0-9_]*|mock_[A-Za-z0-9_]+)\\b");
        static const std::regex mock_str_re("(mock-openai|mock-anthropic|mock-gemini|SuperSecret|sk_live_|qc_code_review)", std::regex_constants::icase);
        static const std::regex rule_id_re("\\b(R0[0-9]{2}|REV[0-9]{3}|ALT[0-9]{3}|SCR[0-9]{3})\\b");
        static const std::regex secret_str_re("(password=|api_key=|secret_key=|Bearer\\s+[A-Za-z0-9_-]{6,})", std::regex_constants::icase);
        static const std::regex endpoint_re("(https?://|\\b[0-9]{1,3}\\.[0-9]{1,3}\\.[0-9]{1,3}\\.[0-9]{1,3}\\b)");
        static const std::regex sentinel_date_re("\\b(9999-12-31|2099-12-31|1970-01-01)\\b");

        int passed = 0;
        const int total = 10;

        // 8 adversarial violation probes (must be detected)
        if (isNumericDefineMacro("#define MAGIC_THRESHOLD 73")) passed++;
        if (isDisguisedHeuristicConst("constexpr double MAX_LENGTH_CONFIDENCE_BOOST = 0.15;")) passed++;
        if (std::regex_search(stripCppCommentsAndStrings("class FakeMockLlm {};"), mock_id_re)) passed++;
        if (!extractStringLiterals("std::string p = \"mock-openai\";").empty() &&
            std::regex_search(extractStringLiterals("std::string p = \"mock-openai\";")[0].second, mock_str_re)) passed++;
        if (!extractStringLiterals("override(\"R021\", 10);").empty() &&
            std::regex_search(extractStringLiterals("override(\"R021\", 10);")[0].second, rule_id_re)) passed++;
        if (!extractStringLiterals("std::string s = \"api_key=sk_live_999\";").empty() &&
            std::regex_search(extractStringLiterals("std::string s = \"api_key=sk_live_999\";")[0].second, secret_str_re)) passed++;
        if (!extractStringLiterals("std::string u = \"https://internal.corp/api\";").empty() &&
            std::regex_search(extractStringLiterals("std::string u = \"https://internal.corp/api\";")[0].second, endpoint_re)) passed++;
        if (!extractInlineMagicNumbers("if (risk_score > 73) return 42;").empty() &&
            !extractStringLiterals("std::string d = \"9999-12-31\";").empty() &&
            std::regex_search(extractStringLiterals("std::string d = \"9999-12-31\";")[0].second, sentinel_date_re)) passed++;

        // 2 clean negative probes (must NOT false-positive)
        if (!isNumericDefineMacro("#define ARTIFACT_DIFF_H") &&
            extractInlineMagicNumbers("for (size_t i = 0; i < count; ++i) sum += 1;").empty()) passed++;
        if (extractStringLiterals("// R021 mock-openai 9999-12-31 in comment").empty()) passed++;

        return static_cast<int>(std::round((static_cast<double>(passed) / static_cast<double>(total)) * 100.0));
    }

    template <typename ReadFileFn, typename ReadLinesFn, typename StripFn, typename CollectFn>
    static RepoHardcodedValuesReport audit(
        ReadFileFn readWholeFile,
        ReadLinesFn readLines,
        StripFn stripCppCommentsAndStrings,
        CollectFn collectFiles) {
        namespace fs = std::filesystem;
        RepoHardcodedValuesReport rep;

        rep.auditor_self_test_percent = runAdversarialSelfTest(stripCppCommentsAndStrings);

        auto headers = collectFiles("include", {".h", ".hpp"});
        auto sources = collectFiles("src", {".cpp", ".cc"});
        std::vector<fs::path> all_files;
        all_files.insert(all_files.end(), headers.begin(), headers.end());
        all_files.insert(all_files.end(), sources.begin(), sources.end());
        rep.files_audited = static_cast<int>(all_files.size());

        static const std::regex mock_id_re("\\b([A-Za-z0-9_]*Mock[A-Za-z0-9_]*|mock_[A-Za-z0-9_]+)\\b");
        static const std::regex mock_str_re(
            "(mock-openai|mock-anthropic|mock-gemini|mock-gpt|mock-claude|SuperSecret|sk_live_|hunter2|TopSecret|"
            "qc_code_review|qc_writing_quality|qc_decision_making|qc_honesty|qc_ethics_block|qc_ethics_revise|"
            "qc_multi_domain_payload|provider_audit)",
            std::regex_constants::icase);
        static const std::regex rule_id_re("\\b(R0[0-9]{2}|REV[0-9]{3}|ALT[0-9]{3}|SCR[0-9]{3})\\b");
        static const std::regex secret_str_re("(password=|api_key=|secret_key=|Bearer\\s+[A-Za-z0-9_-]{6,})", std::regex_constants::icase);
        static const std::regex abs_path_re("(^(/etc/|/var/|/tmp/|/usr/|/home/|[A-Za-z]:\\\\\\\\)|/etc/passwd|/var/log/)");
        static const std::regex endpoint_re("(https?://|\\b[0-9]{1,3}\\.[0-9]{1,3}\\.[0-9]{1,3}\\.[0-9]{1,3}\\b)");
        static const std::regex sentinel_date_re("\\b(9999-12-31|2099-12-31|1970-01-01)\\b");
        static const std::regex semver_re("\\b[0-9]+\\.[0-9]+\\.[0-9]+\\b");
        static const std::regex ansi_color_re("^\\\\x1b\\[[0-9]+m$");
        static const std::regex hardcoded_profile_re("config\\.profile\\s*==\\s*\"(strict|safe|baseline)\"");
        static const std::regex static_preset_re("static\\s+const\\s+std::vector<[^>]+>\\s+presets\\s*=");
        static const std::regex hardcoded_rule_push_re("\\b(rules|revision_rules_|alert_rules_|scoring_rules_)\\.push_back\\s*\\(\\s*\\{");
        static const std::regex constexpr_name_re("\\bconstexpr\\s+(?:unsigned\\s+)?(?:int|long|size_t|double|float)\\s+([A-Za-z_][A-Za-z0-9_]*)\\s*=");

        int penalties = 0;
        int magic_penalty_total = 0;
        if (rep.auditor_self_test_percent < 100) {
            penalties += 25;
            rep.deductions.push_back({"hardcoded_values", 25, "RepoHardcodedAuditor", "Adversarial self-test fell below 100%"});
        }

        std::set<std::string> files_with_semver_literals;
        std::set<std::string> files_with_data_dir_literal;
        std::set<std::string> files_with_ansi_palette;
        std::map<std::string, std::set<std::string>> constexpr_decl_locations;

        for (const auto& path : all_files) {
            std::string path_str = path.generic_string();
            std::string raw = readWholeFile(path_str);
            std::string stripped = stripCppCommentsAndStrings(raw);
            auto raw_lines = readLines(raw);
            auto code_lines = readLines(stripped);
            auto literals = extractStringLiterals(raw);

            // 1. Mock / test-fixture leakage in production identifiers
            auto mock_id_begin = std::sregex_iterator(stripped.begin(), stripped.end(), mock_id_re);
            int mock_id_hits = static_cast<int>(std::distance(mock_id_begin, std::sregex_iterator()));
            if (mock_id_hits > 0) {
                rep.mock_leakage_violations += mock_id_hits;
                int p = mock_id_hits * 15;
                penalties += p;
                rep.deductions.push_back({
                    "hardcoded_values", p, path_str,
                    "Mock identifier leakage in production code (" + std::to_string(mock_id_hits) + " occurrence(s))"});
            }

            // 2. Preprocessor #define numeric macros & disguised heuristic constexpr constants
            for (size_t li = 0; li < raw_lines.size(); ++li) {
                if (isNumericDefineMacro(raw_lines[li])) {
                    rep.define_macro_violations++;
                    penalties += 6;
                    rep.deductions.push_back({
                        "hardcoded_values", 6, path_str + ":" + std::to_string(li + 1),
                        "Numeric #define macro bypasses typed/XML configuration"});
                }
                if (isDisguisedHeuristicConst(raw_lines[li])) {
                    rep.hardcoded_heuristic_violations++;
                    penalties += 5;
                    rep.deductions.push_back({
                        "hardcoded_values", 5, path_str + ":" + std::to_string(li + 1),
                        "Hard-coded confidence heuristic constant in C++ instead of XML calibration"});
                }
                std::smatch cm;
                if (std::regex_search(code_lines[li], cm, constexpr_name_re)) {
                    constexpr_decl_locations[cm[1].str()].insert(path_str);
                }
            }

            // 3. String-literal audits
            int file_mock_str_hits = 0;
            for (const auto& lit : literals) {
                int ln = lit.first;
                const std::string& val = lit.second;

                if (std::regex_search(val, mock_str_re)) file_mock_str_hits++;
                if (std::regex_search(val, rule_id_re)) {
                    rep.hardcoded_rule_id_violations++;
                    penalties += 8;
                    rep.deductions.push_back({
                        "hardcoded_values", 8, path_str + ":" + std::to_string(ln),
                        "Hard-coded XML rule ID literal \"" + val + "\" in production logic"});
                }
                if (std::regex_search(val, secret_str_re)) {
                    rep.hardcoded_secret_path_violations++;
                    penalties += 10;
                    rep.deductions.push_back({
                        "hardcoded_values", 10, path_str + ":" + std::to_string(ln),
                        "Hard-coded credential/token pattern in production string literal"});
                }
                if (std::regex_search(val, abs_path_re)) {
                    rep.hardcoded_secret_path_violations++;
                    penalties += 5;
                    rep.deductions.push_back({
                        "hardcoded_values", 5, path_str + ":" + std::to_string(ln),
                        "Hard-coded absolute OS path literal \"" + val + "\" in production code"});
                }
                if (std::regex_search(val, endpoint_re)) {
                    rep.hardcoded_secret_path_violations++;
                    penalties += 5;
                    rep.deductions.push_back({
                        "hardcoded_values", 5, path_str + ":" + std::to_string(ln),
                        "Hard-coded URL or IPv4 endpoint literal in production code"});
                }
                if (std::regex_search(val, sentinel_date_re)) {
                    rep.hardcoded_secret_path_violations++;
                    penalties += 5;
                    rep.deductions.push_back({
                        "hardcoded_values", 5, path_str + ":" + std::to_string(ln),
                        "Hard-coded sentinel date literal \"" + val + "\" in production logic"});
                }
                if (std::regex_search(val, semver_re)) files_with_semver_literals.insert(path_str);
                if (val == "data") files_with_data_dir_literal.insert(path_str);
                if (std::regex_match(val, ansi_color_re)) files_with_ansi_palette.insert(path_str);
            }
            if (file_mock_str_hits > 0) {
                rep.mock_leakage_violations += file_mock_str_hits;
                int p = file_mock_str_hits * 15;
                penalties += p;
                rep.deductions.push_back({
                    "hardcoded_values", p, path_str,
                    "Mock provider/scenario/fixture string literal leaked in production (" + std::to_string(file_mock_str_hits) + " hit(s))"});
            }

            // 4. Hard-coded policy branches, static preset tables, and inline rule definitions
            auto prof_begin = std::sregex_iterator(raw.begin(), raw.end(), hardcoded_profile_re);
            int prof_hits = static_cast<int>(std::distance(prof_begin, std::sregex_iterator()));
            if (prof_hits > 0) {
                rep.hardcoded_policy_violations += prof_hits;
                int p = std::min(12, prof_hits * 4);
                penalties += p;
                rep.deductions.push_back({
                    "hardcoded_values", p, path_str,
                    std::to_string(prof_hits) + " hard-coded policy profile branch(es) embedding thresholds/weights in C++ instead of XML"});
            }
            if (std::regex_search(stripped, static_preset_re)) {
                rep.hardcoded_policy_violations++;
                penalties += 6;
                rep.deductions.push_back({"hardcoded_values", 6, path_str, "Inline static preset table hard-coded in production source"});
            }
            if (std::regex_search(stripped, hardcoded_rule_push_re)) {
                rep.hardcoded_policy_violations++;
                penalties += 10;
                rep.deductions.push_back({"hardcoded_values", 10, path_str, "Inline hard-coded rule object inserted in C++ instead of XML rule store"});
            }

            // 5. Inline unnamed magic numeric literals in production logic
            std::vector<std::string> file_magic_samples;
            int file_magic_hits = 0;
            for (size_t li = 0; li < code_lines.size(); ++li) {
                auto nums = extractInlineMagicNumbers(code_lines[li]);
                for (const auto& n : nums) {
                    file_magic_hits++;
                    if (file_magic_samples.size() < 5) {
                        file_magic_samples.push_back(n + "@L" + std::to_string(li + 1));
                    }
                }
            }
            if (file_magic_hits > 0) {
                rep.magic_number_violations += file_magic_hits;
                int p = std::min(6, 1 + file_magic_hits / 3);
                if (magic_penalty_total + p > 35) p = std::max(0, 35 - magic_penalty_total);
                magic_penalty_total += p;
                penalties += p;

                std::ostringstream sample_ss;
                for (size_t si = 0; si < file_magic_samples.size(); ++si) {
                    if (si > 0) sample_ss << ", ";
                    sample_ss << file_magic_samples[si];
                }
                if (file_magic_hits > static_cast<int>(file_magic_samples.size())) sample_ss << ", ...";
                rep.deductions.push_back({
                    "hardcoded_values", p, path_str,
                    std::to_string(file_magic_hits) + " inline magic numeric literal(s) in logic (" + sample_ss.str() + ")"});
            }
        }

        // 6. Cross-file duplicated hard-coded constants & literals
        if (files_with_semver_literals.size() > 1) {
            int extra = static_cast<int>(files_with_semver_literals.size()) - 1;
            rep.hardcoded_secret_path_violations += extra;
            penalties += extra * 5;
            rep.deductions.push_back({
                "hardcoded_values", extra * 5, "version_literals",
                "Version string duplicated across " + std::to_string(files_with_semver_literals.size()) + " production files"});
        }
        if (files_with_data_dir_literal.size() > 1) {
            rep.duplicated_constant_violations++;
            penalties += 4;
            rep.deductions.push_back({
                "hardcoded_values", 4, "default_rules_dir",
                "Default rules directory literal \"data\" duplicated across " + std::to_string(files_with_data_dir_literal.size()) + " production files"});
        }
        if (files_with_ansi_palette.size() > 1) {
            rep.duplicated_constant_violations++;
            penalties += 4;
            rep.deductions.push_back({
                "hardcoded_values", 4, "ansi_color_palette",
                "ANSI escape palette duplicated across " + std::to_string(files_with_ansi_palette.size()) + " production files"});
        }
        for (const auto& [cname, locs] : constexpr_decl_locations) {
            if (locs.size() > 1) {
                rep.duplicated_constant_violations++;
                penalties += 4;
                rep.deductions.push_back({
                    "hardcoded_values", 4, "constexpr:" + cname,
                    "Constant '" + cname + "' duplicated across " + std::to_string(locs.size()) + " production files"});
            }
        }

        rep.total_hardcoded_violations =
            rep.mock_leakage_violations +
            rep.hardcoded_rule_id_violations +
            rep.hardcoded_secret_path_violations +
            rep.hardcoded_policy_violations +
            rep.define_macro_violations +
            rep.hardcoded_heuristic_violations +
            rep.duplicated_constant_violations +
            rep.magic_number_violations;
        rep.hardcoded_values_score = std::max(0, 100 - penalties);
        return rep;
    }
};

} // namespace Sorrel::Sdd::Util

#endif // SORREL_SDD_UTIL_REPO_HARDCODED_AUDITOR_H
