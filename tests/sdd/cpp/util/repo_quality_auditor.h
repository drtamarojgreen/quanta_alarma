#ifndef SORREL_SDD_UTIL_REPO_QUALITY_AUDITOR_H
#define SORREL_SDD_UTIL_REPO_QUALITY_AUDITOR_H

#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "repo_hardcoded_auditor.h"

namespace Sorrel::Sdd::Util {

struct RepoCodeQualityReport {
    int source_files_audited = 0;
    int header_files_audited = 0;
    int total_prod_lines = 0;
    int max_file_lines = 0;
    std::string largest_file;
    int oversized_files_count = 0;      // > 400 lines
    int long_functions_count = 0;       // > 100 lines
    int max_brace_depth = 0;
    int raw_pointer_violations = 0;
    int empty_catch_violations = 0;
    int unsafe_c_api_violations = 0;
    int header_guard_violations = 0;
    int using_namespace_in_header_violations = 0;
    int todo_markers_in_src = 0;

    int structural_safety_score = 100;  // 0-100
    int maintainability_score = 100;    // 0-100
    std::vector<QualityDeduction> deductions;
};

struct RepoDocsAndHygieneReport {
    int docs_files_audited = 0;
    int binary_artifacts_found = 0;
    int stale_doc_claims_found = 0;
    int doc_placeholders_found = 0;
    int makefile_missing_sources = 0;
    int doc_hygiene_score = 100;        // 0-100
    std::vector<QualityDeduction> deductions;
};

struct RepoTestRigorReport {
    int test_files_audited = 0;
    int total_test_lines = 0;
    int total_assertions_count = 0;
    int prod_headers_total = 0;
    int prod_headers_referenced_in_tests = 0;
    int header_test_coverage_percent = 0;
    int lazy_binary_sdd_cards = 0;
    int legacy_binary_checkout_observations = 0;
    int test_rigor_score = 100;         // 0-100
    std::vector<QualityDeduction> deductions;
};

class RepoQualityAuditor {
public:
    struct ScopedRepoCwd {
        std::filesystem::path original;
        bool active = false;
        explicit ScopedRepoCwd(const std::string& repo_root) {
            if (!repo_root.empty() && repo_root != ".") {
                original = std::filesystem::current_path();
                std::filesystem::current_path(repo_root);
                active = true;
            }
        }
        ~ScopedRepoCwd() {
            if (active) {
                std::error_code ignored;
                std::filesystem::current_path(original, ignored);
            }
        }
    };

    static std::string readWholeFile(const std::string& path) {
        std::ifstream file(path, std::ios::binary);
        if (!file.is_open()) return "";
        std::ostringstream ss;
        ss << file.rdbuf();
        return ss.str();
    }

    static std::vector<std::string> readLines(const std::string& content) {
        std::vector<std::string> lines;
        std::istringstream iss(content);
        std::string line;
        while (std::getline(iss, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            lines.push_back(line);
        }
        return lines;
    }

    // Strips C++ single-line comments, block comments, string literals, and char literals
    // while preserving line structure so static lexical checks avoid string false positives.
    static std::string stripCppCommentsAndStrings(const std::string& src) {
        std::string out;
        out.reserve(src.size());
        bool in_line_comment = false;
        bool in_block_comment = false;
        bool in_string = false;
        bool in_char = false;

        for (size_t i = 0; i < src.size(); ++i) {
            char c = src[i];
            char next = (i + 1 < src.size()) ? src[i + 1] : '\0';

            if (in_line_comment) {
                if (c == '\n') {
                    in_line_comment = false;
                    out.push_back('\n');
                }
                continue;
            }
            if (in_block_comment) {
                if (c == '*' && next == '/') {
                    in_block_comment = false;
                    ++i;
                } else if (c == '\n') {
                    out.push_back('\n');
                }
                continue;
            }
            if (in_string) {
                if (c == '\\' && i + 1 < src.size()) {
                    ++i;
                } else if (c == '"') {
                    in_string = false;
                } else if (c == '\n') {
                    out.push_back('\n');
                }
                continue;
            }
            if (in_char) {
                if (c == '\\' && i + 1 < src.size()) {
                    ++i;
                } else if (c == '\'') {
                    in_char = false;
                }
                continue;
            }

            if (c == '/' && next == '/') {
                in_line_comment = true;
                ++i;
                continue;
            }
            if (c == '/' && next == '*') {
                in_block_comment = true;
                ++i;
                continue;
            }
            if (c == '"') {
                in_string = true;
                out.push_back(' ');
                continue;
            }
            if (c == '\'') {
                in_char = true;
                out.push_back(' ');
                continue;
            }
            out.push_back(c);
        }
        return out;
    }

    // Extracts only C++ comments so TODO/FIXME/HACK checks ignore test fixture string literals.
    static std::string extractCppComments(const std::string& src) {
        std::string comments;
        bool in_line = false;
        bool in_block = false;
        bool in_str = false;
        bool in_chr = false;

        for (size_t i = 0; i < src.size(); ++i) {
            char c = src[i];
            char next = (i + 1 < src.size()) ? src[i + 1] : '\0';

            if (in_line) {
                if (c == '\n') {
                    in_line = false;
                    comments.push_back('\n');
                } else {
                    comments.push_back(c);
                }
                continue;
            }
            if (in_block) {
                if (c == '*' && next == '/') {
                    in_block = false;
                    comments.push_back('\n');
                    ++i;
                } else {
                    comments.push_back(c);
                }
                continue;
            }
            if (in_str) {
                if (c == '\\' && i + 1 < src.size()) ++i;
                else if (c == '"') in_str = false;
                continue;
            }
            if (in_chr) {
                if (c == '\\' && i + 1 < src.size()) ++i;
                else if (c == '\'') in_chr = false;
                continue;
            }

            if (c == '/' && next == '/') {
                in_line = true;
                ++i;
            } else if (c == '/' && next == '*') {
                in_block = true;
                ++i;
            } else if (c == '"') {
                in_str = true;
            } else if (c == '\'') {
                in_chr = true;
            }
        }
        return comments;
    }

    static std::vector<std::filesystem::path> collectFiles(
        const std::string& root_dir,
        const std::set<std::string>& extensions) {
        namespace fs = std::filesystem;
        std::vector<fs::path> result;
        if (!fs::exists(root_dir) || !fs::is_directory(root_dir)) return result;

        for (const auto& entry : fs::recursive_directory_iterator(root_dir)) {
            if (!entry.is_regular_file()) continue;
            std::string ext = entry.path().extension().string();
            if (extensions.empty() || extensions.count(ext) > 0) {
                result.push_back(entry.path());
            }
        }
        std::sort(result.begin(), result.end());
        return result;
    }

    static RepoCodeQualityReport auditProductionCode(const std::string& repo_root = ".") {
        ScopedRepoCwd guard(repo_root);
        namespace fs = std::filesystem;
        RepoCodeQualityReport rep;

        auto headers = collectFiles("include", {".h", ".hpp"});
        auto sources = collectFiles("src", {".cpp", ".cc"});

        std::vector<fs::path> all_files;
        all_files.insert(all_files.end(), headers.begin(), headers.end());
        all_files.insert(all_files.end(), sources.begin(), sources.end());

        rep.header_files_audited = static_cast<int>(headers.size());
        rep.source_files_audited = static_cast<int>(sources.size());

        static const std::set<std::string> allowed_packages = {"analysis", "scoring", "alerting", "app"};
        static const std::regex raw_ptr_re("\\b(new|delete)\\b");
        static const std::regex empty_catch_re("catch\\s*\\([^)]*\\)\\s*\\{\\s*\\}");
        static const std::regex unsafe_c_re("\\b(strcpy|gets|sprintf|strcat|system)\\s*\\(");
        static const std::regex using_ns_re("\\busing\\s+namespace\\b");
        static const std::regex todo_re("\\b(TODO|FIXME|HACK)\\b");

        int safety_penalties = 0;
        int maint_penalties = 0;

        for (const auto& path : all_files) {
            std::string path_str = path.generic_string();
            std::string raw = readWholeFile(path_str);
            std::string stripped = stripCppCommentsAndStrings(raw);
            auto raw_lines = readLines(raw);
            auto code_lines = readLines(stripped);
            int line_count = static_cast<int>(raw_lines.size());
            rep.total_prod_lines += line_count;

            if (line_count > rep.max_file_lines) {
                rep.max_file_lines = line_count;
                rep.largest_file = path_str;
            }

            // Package discipline check (RESTRICTIONS.md)
            fs::path rel = path.lexically_normal();
            auto it = rel.begin();
            if (it != rel.end()) {
                ++it; // move past "src" or "include"
                if (it == rel.end() || allowed_packages.count(it->string()) == 0) {
                    maint_penalties += 8;
                    rep.deductions.push_back({"maintainability", 8, path_str, "File located outside required packages (analysis, scoring, alerting, app)"});
                }
            }

            // Header-specific checks
            bool is_header = (path.extension() == ".h" || path.extension() == ".hpp");
            if (is_header) {
                bool has_guard = (raw.find("#ifndef") != std::string::npos && raw.find("#define") != std::string::npos) ||
                                 (raw.find("#pragma once") != std::string::npos);
                if (!has_guard) {
                    rep.header_guard_violations++;
                    safety_penalties += 5;
                    rep.deductions.push_back({"structural_safety", 5, path_str, "Missing include guard (#ifndef/#define or #pragma once)"});
                }
                if (std::regex_search(stripped, using_ns_re)) {
                    rep.using_namespace_in_header_violations++;
                    safety_penalties += 10;
                    rep.deductions.push_back({"structural_safety", 10, path_str, "Polluting 'using namespace' directive inside header file"});
                }
            }

            // Raw pointers (new/delete)
            auto ptr_begin = std::sregex_iterator(stripped.begin(), stripped.end(), raw_ptr_re);
            int ptr_hits = static_cast<int>(std::distance(ptr_begin, std::sregex_iterator()));
            if (ptr_hits > 0) {
                rep.raw_pointer_violations += ptr_hits;
                int p = ptr_hits * 15;
                safety_penalties += p;
                rep.deductions.push_back({"structural_safety", p, path_str, "Raw new/delete usage violates RESTRICTIONS.md"});
            }

            // Empty catch blocks
            auto catch_begin = std::sregex_iterator(stripped.begin(), stripped.end(), empty_catch_re);
            int catch_hits = static_cast<int>(std::distance(catch_begin, std::sregex_iterator()));
            if (catch_hits > 0) {
                rep.empty_catch_violations += catch_hits;
                int p = catch_hits * 15;
                safety_penalties += p;
                rep.deductions.push_back({"structural_safety", p, path_str, "Empty catch block violates RESTRICTIONS.md"});
            }

            // Unsafe C APIs
            auto unsafe_begin = std::sregex_iterator(stripped.begin(), stripped.end(), unsafe_c_re);
            int unsafe_hits = static_cast<int>(std::distance(unsafe_begin, std::sregex_iterator()));
            if (unsafe_hits > 0) {
                rep.unsafe_c_api_violations += unsafe_hits;
                int p = unsafe_hits * 15;
                safety_penalties += p;
                rep.deductions.push_back({"structural_safety", p, path_str, "Unsafe C string/process primitive detected"});
            }

            // TODO/FIXME/HACK markers in production code comments (ignores string literals)
            std::string comments_only = extractCppComments(raw);
            auto todo_begin = std::sregex_iterator(comments_only.begin(), comments_only.end(), todo_re);
            int todo_hits = static_cast<int>(std::distance(todo_begin, std::sregex_iterator()));
            if (todo_hits > 0) {
                rep.todo_markers_in_src += todo_hits;
                int p = todo_hits * 3;
                maint_penalties += p;
                rep.deductions.push_back({"maintainability", p, path_str, "Contains " + std::to_string(todo_hits) + " TODO/FIXME/HACK comment marker(s)"});
            }

            // Oversized file modularity check (> 400 lines)
            if (line_count > 400) {
                rep.oversized_files_count++;
                int penalty = std::min(12, 3 + (line_count - 400) / 100);
                maint_penalties += penalty;
                rep.deductions.push_back({
                    "maintainability", penalty, path_str,
                    "Oversized file (" + std::to_string(line_count) + " lines > 400-line modularity threshold)"});
            }

            // Brace nesting depth & function length heuristic (functions starting at depth 1 or 2 inside namespace)
            int depth = 0;
            int file_max_depth = 0;
            int func_start_line = -1;
            int func_entry_depth = 0;
            int file_long_funcs = 0;

            for (size_t li = 0; li < code_lines.size(); ++li) {
                const std::string& cl = code_lines[li];
                for (char c : cl) {
                    if (c == '{') {
                        depth++;
                        if (depth > file_max_depth) file_max_depth = depth;
                        // Heuristic: top-level function inside namespace quanta { ... } opens at depth 2
                        if (func_start_line < 0 && !is_header && depth == 2 && cl.find(')') != std::string::npos) {
                            func_start_line = static_cast<int>(li);
                            func_entry_depth = depth;
                        }
                    } else if (c == '}') {
                        if (func_start_line >= 0 && depth == func_entry_depth) {
                            int span = static_cast<int>(li) - func_start_line + 1;
                            if (span > 100) {
                                rep.long_functions_count++;
                                file_long_funcs++;
                            }
                            func_start_line = -1;
                        }
                        if (depth > 0) depth--;
                    }
                }
            }

            if (file_max_depth > rep.max_brace_depth) {
                rep.max_brace_depth = file_max_depth;
            }
            if (file_long_funcs > 0) {
                int p = std::min(8, file_long_funcs * 2);
                maint_penalties += p;
                rep.deductions.push_back({
                    "maintainability", p, path_str,
                    std::to_string(file_long_funcs) + " long function(s) exceeding 100 lines"});
            }
            if (file_max_depth > 7) {
                int p = 2;
                maint_penalties += p;
                rep.deductions.push_back({
                    "maintainability", p, path_str,
                    "Deep control nesting (max brace depth " + std::to_string(file_max_depth) + " > 7)"});
            }
        }

        rep.structural_safety_score = std::max(0, 100 - safety_penalties);
        rep.maintainability_score = std::max(0, 100 - maint_penalties);
        return rep;
    }

    static RepoDocsAndHygieneReport auditDocsAndHygiene(const std::string& repo_root = ".") {
        ScopedRepoCwd guard(repo_root);
        namespace fs = std::filesystem;
        RepoDocsAndHygieneReport rep;
        int penalties = 0;

        // 1. Check README.md truthfulness against actual codebase state
        std::string readme = readWholeFile("README.md");
        if (readme.empty()) {
            penalties += 20;
            rep.deductions.push_back({"doc_hygiene", 20, "README.md", "README.md missing or empty"});
        } else {
            rep.docs_files_audited++;
            if (readme.find("Pre-development") != std::string::npos ||
                readme.find("no runnable code yet") != std::string::npos ||
                readme.find("initial codebase is a stub") != std::string::npos) {
                rep.stale_doc_claims_found++;
                penalties += 12;
                rep.deductions.push_back({"doc_hygiene", 12, "README.md", "Stale claim: README still describes project as 'Pre-development / stub / no runnable code yet'"});
            }
            if (readme.find("(to be created)") != std::string::npos || readme.find("TODO") != std::string::npos) {
                rep.doc_placeholders_found++;
                penalties += 5;
                rep.deductions.push_back({"doc_hygiene", 5, "README.md", "Contains placeholder text '(to be created)' or 'TODO'"});
            }
        }

        // 2. Audit docs/*.md for placeholders and stale pre-XML claims
        auto doc_files = collectFiles("docs", {".md"});
        for (const auto& df : doc_files) {
            rep.docs_files_audited++;
            std::string text = readWholeFile(df.generic_string());
            if (text.find("TODO") != std::string::npos && df.filename() != "RESTRICTIONS_ENHANCEMENTS.md") {
                rep.doc_placeholders_found++;
                penalties += 4;
                rep.deductions.push_back({"doc_hygiene", 4, df.generic_string(), "Documentation contains TODO placeholder"});
            }
            if (text.find("--mock-llm") != std::string::npos || text.find("(future enhancement)") != std::string::npos) {
                rep.stale_doc_claims_found++;
                penalties += 4;
                rep.deductions.push_back({"doc_hygiene", 4, df.generic_string(), "Stale documentation reference (--mock-llm or obsolete future enhancement claim)"});
            }
        }

        // 3. Verify Makefile lists every non-main src/*.cpp
        std::string makefile = readWholeFile("Makefile");
        auto src_files = collectFiles("src", {".cpp"});
        for (const auto& sf : src_files) {
            std::string rel = sf.generic_string();
            if (makefile.find(rel) == std::string::npos) {
                rep.makefile_missing_sources++;
                penalties += 10;
                rep.deductions.push_back({"doc_hygiene", 10, "Makefile", "Source file not referenced in Makefile: " + rel});
            }
        }

        // 4. Verify zero binary artifacts committed in workspace root / src / include / tests
        static const std::set<std::string> binary_exts = {".exe", ".o", ".obj", ".out", ".dll", ".so", ".a"};
        for (const auto& entry : fs::recursive_directory_iterator(".")) {
            std::string pstr = entry.path().generic_string();
            if (pstr.find("/.git/") != std::string::npos || pstr.find("\\.git\\") != std::string::npos) continue;
            if (!entry.is_regular_file()) continue;
            if (binary_exts.count(entry.path().extension().string()) > 0) {
                rep.binary_artifacts_found++;
                penalties += 10;
                rep.deductions.push_back({"doc_hygiene", 10, pstr, "Binary artifact present in workspace index"});
            }
        }

        // 5. Verify .gitignore exists for repository hygiene
        if (!fs::exists(".gitignore")) {
            penalties += 5;
            rep.deductions.push_back({"doc_hygiene", 5, ".gitignore", "Missing .gitignore file for build artifact hygiene"});
        }

        rep.doc_hygiene_score = std::max(0, 100 - penalties);
        return rep;
    }

    static RepoTestRigorReport auditTestRigor(const std::string& repo_root = ".") {
        ScopedRepoCwd guard(repo_root);
        RepoTestRigorReport rep;
        int penalties = 0;

        auto prod_headers = collectFiles("include", {".h", ".hpp"});
        auto test_files = collectFiles("tests", {".cpp"});

        rep.prod_headers_total = static_cast<int>(prod_headers.size());
        rep.test_files_audited = static_cast<int>(test_files.size());

        std::string combined_tests;
        static const std::regex assert_re("\\b(assert|recordAndVerify|actual)\\s*\\(");

        for (const auto& tf : test_files) {
            std::string content = readWholeFile(tf.generic_string());
            rep.total_test_lines += static_cast<int>(readLines(content).size());
            auto a_begin = std::sregex_iterator(content.begin(), content.end(), assert_re);
            rep.total_assertions_count += static_cast<int>(std::distance(a_begin, std::sregex_iterator()));
            combined_tests += "\n" + content;
        }

        // Measure production header reference coverage in tests/
        for (const auto& hdr : prod_headers) {
            std::string rel = hdr.generic_string();
            const std::string prefix = "include/";
            if (rel.rfind(prefix, 0) == 0) {
                rel = rel.substr(prefix.size());
            }
            if (combined_tests.find(rel) != std::string::npos) {
                rep.prod_headers_referenced_in_tests++;
            } else {
                penalties += 8;
                rep.deductions.push_back({"test_rigor", 8, "include/" + rel, "Production header not directly included in tests/"});
            }
        }

        rep.header_test_coverage_percent = (rep.prod_headers_total > 0)
            ? static_cast<int>(std::round((static_cast<double>(rep.prod_headers_referenced_in_tests) / rep.prod_headers_total) * 100.0))
            : 0;

        // Enforce RESTRICTIONS.md SDD standard: 10-point penalty per SDD card using lazy binary (1/0) @Results
        // Also enforce 1:1 C++ card -> .fact file correspondence in tests/sdd/facts/
        auto sdd_card_files = collectFiles("tests/sdd/cards", {".cpp"});
        static const std::regex lazy_card_result_re("@Results\\s+[a-zA-Z0-9_]*_(active|passed|ok|flag|enabled|exists|available|verified|success|valid|present|done)\\s*==\\s*[01]\\s*$");
        for (const auto& cf : sdd_card_files) {
            std::string card_text = readWholeFile(cf.generic_string());
            for (const auto& line : readLines(card_text)) {
                if (std::regex_search(line, lazy_card_result_re)) {
                    rep.lazy_binary_sdd_cards++;
                    penalties += 10;
                    rep.deductions.push_back({"test_rigor", 10, cf.generic_string(), "Lazy binary (1/0) @Results metric in SDD card"});
                }
            }
            std::filesystem::path expected_fact = std::filesystem::path("tests/sdd/facts") / (cf.stem().string() + ".fact");
            if (!std::filesystem::exists(expected_fact)) {
                penalties += 6;
                rep.deductions.push_back({
                    "test_rigor", 6, cf.generic_string(),
                    "SDD C++ card missing corresponding .fact file: " + expected_fact.generic_string()});
            }
        }
        if (std::filesystem::exists("tests/sdd/facts") && std::filesystem::is_directory("tests/sdd/facts")) {
            for (const auto& entry : std::filesystem::directory_iterator("tests/sdd/facts")) {
                if (!entry.is_regular_file()) continue;
                if (entry.path().extension() != ".fact") {
                    penalties += 6;
                    rep.deductions.push_back({
                        "test_rigor", 6, entry.path().generic_string(),
                        "Non-.fact file in tests/sdd/facts/ (all SDD data files must use .fact extension)"});
                }
            }
        }

        // Audit tests/sdd/sorrel_checkouts.md for legacy binary Observation = 1 entries
        std::string checkouts = readWholeFile("tests/sdd/sorrel_checkouts.md");
        static const std::regex legacy_obs_re("Observation:\\s+[a-zA-Z0-9_]+\\s*=\\s*[01]\\s*$");
        for (const auto& line : readLines(checkouts)) {
            if (std::regex_search(line, legacy_obs_re)) {
                rep.legacy_binary_checkout_observations++;
            }
        }
        if (rep.legacy_binary_checkout_observations > 0) {
            int p = std::min(10, rep.legacy_binary_checkout_observations * 2);
            penalties += p;
            rep.deductions.push_back({
                "test_rigor", p, "tests/sdd/sorrel_checkouts.md",
                std::to_string(rep.legacy_binary_checkout_observations) + " legacy binary '= 1' Observation entries remain in ledger"});
        }

        // Check dedicated test file modularity (single monolithic UnitTests.cpp vs per-module suites)
        std::string unit_tests_content = readWholeFile("tests/UnitTests.cpp");
        int unit_lines = static_cast<int>(readLines(unit_tests_content).size());
        if (unit_lines > 500) {
            penalties += 4;
            rep.deductions.push_back({
                "test_rigor", 4, "tests/UnitTests.cpp",
                "Monolithic unit test file (" + std::to_string(unit_lines) + " lines); splitting per package improves maintainability"});
        }

        rep.test_rigor_score = std::max(0, 100 - penalties);
        return rep;
    }

    static RepoHardcodedValuesReport auditHardcodedValues(const std::string& repo_root = ".") {
        ScopedRepoCwd guard(repo_root);
        return RepoHardcodedAuditor::audit(
            readWholeFile,
            readLines,
            stripCppCommentsAndStrings,
            collectFiles);
    }

    static std::string scoreToGrade(int score) {
        if (score >= 95) return "A+";
        if (score >= 90) return "A";
        if (score >= 85) return "A-";
        if (score >= 80) return "B+";
        if (score >= 75) return "B";
        if (score >= 70) return "C+";
        if (score >= 60) return "C";
        return "D/F";
    }
};

} // namespace Sorrel::Sdd::Util

#endif // SORREL_SDD_UTIL_REPO_QUALITY_AUDITOR_H
