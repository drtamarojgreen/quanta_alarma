#include "app/TerminalTui.h"
#include <algorithm>
#include <fstream>
#include <functional>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace quanta {

namespace {

constexpr size_t COMPARE_PANE_WIDTH = 55;
constexpr size_t COMPARE_VISIBLE_ROWS = 8;
constexpr size_t COMPARE_INSPECTOR_ROWS = 4;
constexpr size_t PATH_COL_WIDTH = 22;
constexpr size_t FMT_COL_WIDTH = 4;
constexpr size_t DELTA_COL_WIDTH = 5;
constexpr size_t STATUS_COL_WIDTH = 9;
constexpr size_t VIOL_COL_WIDTH = 3;
constexpr size_t SYN_COL_WIDTH = 4;
constexpr size_t DIR_LABEL_WIDTH = 36;
constexpr size_t LEFT_ROW_VISIBLE_WIDTH = 43;

std::string signedDelta(int value) {
    return (value > 0 ? "+" : "") + std::to_string(value);
}

const ArtifactAuditResult* findArtifactByPath(const DirectoryAuditReport& rep, const std::string& rel_path) {
    for (const auto& a : rep.artifacts) {
        if (a.relative_path == rel_path) return &a;
    }
    return nullptr;
}

std::vector<std::string> formatViolationLines(const ArtifactAuditResult* art) {
    std::vector<std::string> lines;
    if (art == nullptr) {
        lines.push_back("(artifact not present in this directory)");
        return lines;
    }
    for (const auto& f : art->findings) {
        if (f.suppressed) continue;
        lines.push_back("[" + f.rule_id + "] " + f.rule_name + " (sev=" + std::to_string(f.severity) + ")");
    }
    if (lines.empty()) {
        lines.push_back("(no active violations)");
    }
    return lines;
}

void renderCompareInspectorPane(
    std::ostringstream& oss,
    const DirectoryComparisonReport& cmp,
    size_t selected_idx,
    const std::string& pane_rule,
    const std::function<std::string(const std::string&, size_t)>& pad_fn) {
    const auto& deltas = cmp.file_deltas;
    if (deltas.empty()) return;
    const auto& sel = deltas[std::min(selected_idx, deltas.size() - 1)];
    auto left_v = formatViolationLines(findArtifactByPath(cmp.baseline_report, sel.relative_path));
    auto right_v = formatViolationLines(findArtifactByPath(cmp.candidate_report, sel.relative_path));

    oss << pane_rule << "-+-" << pane_rule << "\n"
        << " Selected Artifact Side-by-Side Inspector (" << sel.relative_path << " - " << sel.status
        << " | Score " << sel.baseline_score << "->" << sel.candidate_score
        << " | +" << sel.new_violations << " new / -" << sel.resolved_violations << " resolved):\n";

    size_t rows = std::min(COMPARE_INSPECTOR_ROWS, std::max(left_v.size(), right_v.size()));
    for (size_t r = 0; r < rows; ++r) {
        std::string lv = (r < left_v.size()) ? ("  " + left_v[r]) : "";
        std::string rv = (r < right_v.size()) ? ("  " + right_v[r]) : "";
        oss << pad_fn(lv, COMPARE_PANE_WIDTH) << " | " << pad_fn(rv, COMPARE_PANE_WIDTH) << "\n";
    }
}

} // namespace

void TerminalTui::compareArtifactDirectories(
    const std::string& baseline_dir,
    const std::string& candidate_dir,
    const ArtifactAuditOptions& options) {
    ArtifactAuditor auditor(manager_.mutableEngine(), manager_.mutableScorer(), manager_.mutableAlerter());
    dir_comparison_ = auditor.compareDirectories(baseline_dir, candidate_dir, options);
    compare_options_ = options;
    has_dir_comparison_ = true;
    selected_compare_index_ = 0;
    updateSelectedArtifactDiff();
    active_view_ = TuiView::DIR_COMPARE;
    visited_views_.insert(TuiView::DIR_COMPARE);

    std::ostringstream oss;
    oss << "Compared " << baseline_dir << " vs " << candidate_dir
        << " (new=" << dir_comparison_.new_violations_count
        << ", resolved=" << dir_comparison_.resolved_violations_count
        << ", reg=" << (dir_comparison_.regression_detected ? "YES" : "NO") << ")";
    status_message_ = oss.str();
    manager_.logAuditEvent("COMPARE", "COMPARE_DIRS", status_message_);
}

void TerminalTui::refreshArtifactComparison() {
    if (!has_dir_comparison_) {
        throw std::runtime_error("No artifact directories loaded; use :compare-dirs base=<dir1> cand=<dir2>");
    }
    size_t prev_idx = selected_compare_index_;
    compareArtifactDirectories(dir_comparison_.baseline_dir, dir_comparison_.candidate_dir, compare_options_);
    if (!dir_comparison_.file_deltas.empty()) {
        selected_compare_index_ = std::min(prev_idx, dir_comparison_.file_deltas.size() - 1);
    }
    updateSelectedArtifactDiff();
    status_message_ = "Refreshed side-by-side comparison (" + std::to_string(dir_comparison_.file_deltas.size()) + " artifact(s))";
}

void TerminalTui::swapArtifactComparisonDirs() {
    if (!has_dir_comparison_) {
        throw std::runtime_error("No artifact directories loaded to swap");
    }
    std::string old_base = dir_comparison_.baseline_dir;
    std::string old_cand = dir_comparison_.candidate_dir;
    compareArtifactDirectories(old_cand, old_base, compare_options_);
    status_message_ = "Swapped side-by-side directories: " + old_cand + " (Left) <-> " + old_base + " (Right)";
}

void TerminalTui::cycleCompareFormatFilter() {
    if (!has_dir_comparison_) {
        throw std::runtime_error("No artifact directories loaded to filter");
    }
    if (compare_options_.filter_format.empty()) compare_options_.filter_format = "json";
    else if (compare_options_.filter_format == "json") compare_options_.filter_format = "xml";
    else if (compare_options_.filter_format == "xml") compare_options_.filter_format = "text";
    else compare_options_.filter_format.clear();

    compareArtifactDirectories(dir_comparison_.baseline_dir, dir_comparison_.candidate_dir, compare_options_);
    std::string label = compare_options_.filter_format.empty() ? "ALL" : compare_options_.filter_format;
    status_message_ = "Compare format filter -> " + label + " (" + std::to_string(dir_comparison_.file_deltas.size()) + " artifact(s))";
}

void TerminalTui::exportArtifactComparison(const std::string& out_path, const std::string& format) const {
    if (!has_dir_comparison_) {
        throw std::runtime_error("No artifact comparison available to export");
    }
    if (out_path.empty()) {
        throw std::runtime_error("Export path must not be empty");
    }
    std::string body;
    if (format == "md") body = ArtifactAuditor::formatComparisonMarkdown(dir_comparison_);
    else if (format == "json") body = ArtifactAuditor::formatComparisonJSON(dir_comparison_, false);
    else if (format == "csv") body = ArtifactAuditor::formatComparisonCSV(dir_comparison_);
    else if (format == "text") body = ArtifactAuditor::formatComparisonText(dir_comparison_, false);
    else throw std::runtime_error("Unsupported export format '" + format + "' (expected md, json, csv, or text)");

    std::ofstream out(out_path, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        throw std::runtime_error("Failed to open comparison export path: " + out_path);
    }
    out << body;
    if (!out.good()) {
        throw std::runtime_error("Failed writing comparison export to: " + out_path);
    }
}

bool TerminalTui::dispatchCompareCommand(const std::string& cmd, const std::map<std::string, std::string>& kv) {
    if (cmd == "compare-dirs") {
        if (!kv.count("base") || !kv.count("cand")) {
            throw std::runtime_error("compare-dirs requires base=<dir1> and cand=<dir2>");
        }
        ArtifactAuditOptions opts;
        if (kv.count("format") && kv.at("format") != "all") opts.filter_format = kv.at("format");
        if (kv.count("cat")) opts.filter_category = kv.at("cat");
        if (kv.count("min_sev")) opts.min_severity = std::stoi(kv.at("min_sev"));
        compareArtifactDirectories(kv.at("base"), kv.at("cand"), opts);
        return true;
    }
    if (cmd == "compare-swap") {
        swapArtifactComparisonDirs();
        return true;
    }
    if (cmd == "compare-refresh") {
        refreshArtifactComparison();
        return true;
    }
    if (cmd == "compare-filter") {
        if (!has_dir_comparison_) throw std::runtime_error("No active comparison to filter");
        ArtifactAuditOptions next = compare_options_;
        if (kv.count("format")) next.filter_format = (kv.at("format") == "all") ? "" : kv.at("format");
        if (kv.count("cat")) next.filter_category = (kv.at("cat") == "all") ? "" : kv.at("cat");
        if (kv.count("min_sev")) next.min_severity = std::stoi(kv.at("min_sev"));
        compareArtifactDirectories(dir_comparison_.baseline_dir, dir_comparison_.candidate_dir, next);
        return true;
    }
    if (cmd == "compare-export") {
        if (!kv.count("path")) throw std::runtime_error("compare-export requires path=<file>");
        std::string fmt = kv.count("format") ? kv.at("format") : "md";
        exportArtifactComparison(kv.at("path"), fmt);
        status_message_ = "Exported side-by-side comparison (" + fmt + ") to " + kv.at("path");
        manager_.logAuditEvent("COMPARE", "COMPARE_EXPORT", status_message_);
        return true;
    }
    if (cmd == "compare-diff") {
        if (!has_dir_comparison_) throw std::runtime_error("No active directory comparison; run :compare-dirs first");
        if (kv.count("mode")) {
            const std::string& m = kv.at("mode");
            if (m == "side" || m == "side-by-side") setCompareDetailMode(CompareDetailMode::SIDE_BY_SIDE_DIFF);
            else if (m == "unified") setCompareDetailMode(CompareDetailMode::UNIFIED_DIFF);
            else if (m == "violations") setCompareDetailMode(CompareDetailMode::VIOLATIONS);
            else throw std::runtime_error("Unknown compare-diff mode '" + m + "' (expected side, unified, or violations)");
        } else {
            setCompareDetailMode(CompareDetailMode::SIDE_BY_SIDE_DIFF);
        }
        if (kv.count("changes_only")) {
            const std::string& co = kv.at("changes_only");
            if (co != "true" && co != "false") throw std::runtime_error("changes_only must be 'true' or 'false'");
            diff_changes_only_ = (co == "true");
            diff_scroll_offset_ = 0;
        }
        return true;
    }
    if (cmd == "compare-diff-scroll") {
        std::string dir = kv.count("dir") ? kv.at("dir") : "down";
        int step = kv.count("lines") ? std::stoi(kv.at("lines")) : 1;
        if (dir == "top") { diff_scroll_offset_ = 0; status_message_ = "Diff scroll reset to top"; return true; }
        if (dir == "up") { scrollCompareDiff(-step); return true; }
        if (dir == "down") { scrollCompareDiff(step); return true; }
        throw std::runtime_error("compare-diff-scroll dir must be up, down, or top");
    }
    if (cmd == "compare-diff-export") {
        if (!kv.count("path")) throw std::runtime_error("compare-diff-export requires path=<file.diff>");
        exportSelectedArtifactDiff(kv.at("path"));
        status_message_ = "Exported unified diff to " + kv.at("path");
        manager_.logAuditEvent("COMPARE", "DIFF_EXPORT", status_message_);
        return true;
    }
    return false;
}

void TerminalTui::renderDirCompareView(std::ostringstream& oss, bool use_ansi) const {
    std::string filt = compare_options_.filter_format.empty() ? "ALL" : compare_options_.filter_format;
    oss << " Side-by-Side Artifact Directory Comparison [Filter: " << filt
        << " | d:DiffMode | C:Changes | {/}:Scroll | D:Refresh | X:Swap | F:Format]\n";

    if (!has_dir_comparison_) {
        oss << "   (No directories compared yet.)\n"
            << "   Run ':compare-dirs base=<dir1> cand=<dir2>' or launch with '--compare-dirs <dir1> <dir2>'.\n";
        return;
    }

    const auto& b_rep = dir_comparison_.baseline_report;
    const auto& c_rep = dir_comparison_.candidate_report;
    std::string reg_badge = dir_comparison_.regression_detected
        ? colorize("REGRESSION:YES", std::string(ansi::BOLD) + ansi::RED, use_ansi)
        : colorize("REGRESSION:NO", ansi::GREEN, use_ansi);

    oss << " Summary: " << reg_badge
        << " | Violations " << dir_comparison_.baseline_total_violations << "->" << dir_comparison_.candidate_total_violations
        << " (net " << signedDelta(dir_comparison_.net_violation_delta)
        << ", +" << dir_comparison_.new_violations_count << "/-" << dir_comparison_.resolved_violations_count
        << ") | Mean Risk " << b_rep.mean_risk_score << "->" << c_rep.mean_risk_score
        << " (" << signedDelta(dir_comparison_.mean_risk_delta) << ")\n";

    std::string left_hdr = " BASELINE (Left):  " + padOrTruncate(dir_comparison_.baseline_dir, DIR_LABEL_WIDTH);
    std::string right_hdr = " CANDIDATE (Right): " + padOrTruncate(dir_comparison_.candidate_dir, DIR_LABEL_WIDTH);
    oss << colorize(padOrTruncate(left_hdr, COMPARE_PANE_WIDTH), std::string(ansi::BOLD) + ansi::CYAN, use_ansi)
        << " | "
        << colorize(padOrTruncate(right_hdr, COMPARE_PANE_WIDTH), std::string(ansi::BOLD) + ansi::CYAN, use_ansi) << "\n";

    std::ostringstream l_stat, r_stat;
    l_stat << " Files:" << b_rep.files_scanned << " (J:" << b_rep.json_files_scanned
           << " X:" << b_rep.xml_files_scanned << " T:" << b_rep.text_files_scanned
           << ") BadSyn:" << b_rep.syntax_invalid_files << " Mean:" << b_rep.mean_risk_score
           << " Max:" << b_rep.max_risk_score;
    r_stat << " Files:" << c_rep.files_scanned << " (J:" << c_rep.json_files_scanned
           << " X:" << c_rep.xml_files_scanned << " T:" << c_rep.text_files_scanned
           << ") BadSyn:" << c_rep.syntax_invalid_files << " Mean:" << c_rep.mean_risk_score
           << " Max:" << c_rep.max_risk_score;
    oss << padOrTruncate(l_stat.str(), COMPARE_PANE_WIDTH) << " | "
        << padOrTruncate(r_stat.str(), COMPARE_PANE_WIDTH) << "\n";

    std::string pane_rule(COMPARE_PANE_WIDTH, '-');
    oss << pane_rule << "-+-" << pane_rule << "\n";
    oss << padOrTruncate(" Artifact (Left)        Fmt   Scr Viol Syn", COMPARE_PANE_WIDTH) << " | "
        << padOrTruncate("Artifact (Right)       Scr Viol Syn  Delta Status", COMPARE_PANE_WIDTH) << "\n";

    const auto& deltas = dir_comparison_.file_deltas;
    size_t start = (selected_compare_index_ >= COMPARE_VISIBLE_ROWS) ? (selected_compare_index_ - COMPARE_VISIBLE_ROWS + 1) : 0;
    size_t end = std::min(deltas.size(), start + COMPARE_VISIBLE_ROWS);

    for (size_t i = start; i < end; ++i) {
        const auto& fd = deltas[i];
        const ArtifactAuditResult* b_art = findArtifactByPath(b_rep, fd.relative_path);
        const ArtifactAuditResult* c_art = findArtifactByPath(c_rep, fd.relative_path);

        std::string cursor = (i == selected_compare_index_) ? colorize(">", std::string(ansi::BOLD) + ansi::CYAN, use_ansi) : " ";
        std::ostringstream l_row, r_row;
        if (b_art != nullptr) {
            l_row << padOrTruncate(fd.relative_path, PATH_COL_WIDTH) << " "
                  << padOrTruncate(fd.format, FMT_COL_WIDTH) << " "
                  << formatRiskBadge(b_art->risk_score, use_ansi) << "  "
                  << std::setw(VIOL_COL_WIDTH) << b_art->active_violations << "  "
                  << padOrTruncate(b_art->syntax_valid ? "OK" : "FAIL", SYN_COL_WIDTH);
        } else {
            l_row << padOrTruncate("(absent)", PATH_COL_WIDTH) << " "
                  << padOrTruncate(fd.format, FMT_COL_WIDTH) << "   -    -  --  ";
        }

        std::string st_color = (fd.status == "REGRESSED") ? (std::string(ansi::BOLD) + ansi::RED)
                             : (fd.status == "IMPROVED") ? ansi::GREEN
                             : (fd.status == "ADDED" || fd.status == "REMOVED") ? ansi::YELLOW : ansi::DIM;
        if (c_art != nullptr) {
            r_row << padOrTruncate(fd.relative_path, PATH_COL_WIDTH) << " "
                  << formatRiskBadge(c_art->risk_score, use_ansi) << "  "
                  << std::setw(VIOL_COL_WIDTH) << c_art->active_violations << "  "
                  << padOrTruncate(c_art->syntax_valid ? "OK" : "FAIL", SYN_COL_WIDTH) << " "
                  << std::setw(DELTA_COL_WIDTH) << signedDelta(fd.score_delta) << " "
                  << colorize(padOrTruncate(fd.status, STATUS_COL_WIDTH), st_color, use_ansi);
        } else {
            r_row << padOrTruncate("(absent)", PATH_COL_WIDTH) << "   -    -  --   "
                  << std::setw(DELTA_COL_WIDTH) << signedDelta(fd.score_delta) << " "
                  << colorize(padOrTruncate(fd.status, STATUS_COL_WIDTH), st_color, use_ansi);
        }

        std::string left_gap(COMPARE_PANE_WIDTH - LEFT_ROW_VISIBLE_WIDTH, ' ');
        oss << cursor << l_row.str() << left_gap << " | " << r_row.str() << "\n";
    }

    if (compare_detail_mode_ == CompareDetailMode::VIOLATIONS) {
        renderCompareInspectorPane(oss, dir_comparison_, selected_compare_index_, pane_rule, padOrTruncate);
    } else {
        renderCompareDiffPane(oss, use_ansi);
    }
}

} // namespace quanta
