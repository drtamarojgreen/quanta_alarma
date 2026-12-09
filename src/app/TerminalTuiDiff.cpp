#include "app/TerminalTui.h"
#include <algorithm>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace quanta {

namespace {

constexpr size_t DIFF_PANE_WIDTH = 55;
constexpr size_t DIFF_VISIBLE_ROWS = 8;
constexpr size_t DIFF_LINE_NUM_WIDTH = 4;
constexpr size_t DIFF_TEXT_WIDTH = 48;
constexpr size_t UNIFIED_LINE_WIDTH = 112;
constexpr int DIFF_CONTEXT_RADIUS = 1;

std::string detailModeToString(CompareDetailMode mode) {
    switch (mode) {
        case CompareDetailMode::VIOLATIONS: return "VIOLATIONS";
        case CompareDetailMode::SIDE_BY_SIDE_DIFF: return "SIDE_BY_SIDE_DIFF";
        case CompareDetailMode::UNIFIED_DIFF: return "UNIFIED_DIFF";
    }
    return "VIOLATIONS";
}

std::string formatLineNum(int num) {
    if (num <= 0) return std::string(DIFF_LINE_NUM_WIDTH, ' ');
    std::ostringstream ss;
    ss << std::setw(DIFF_LINE_NUM_WIDTH) << num;
    return ss.str();
}

} // namespace

void TerminalTui::updateSelectedArtifactDiff() {
    diff_scroll_offset_ = 0;
    if (!has_dir_comparison_ || dir_comparison_.file_deltas.empty()) {
        selected_artifact_diff_ = ArtifactDiffResult{};
        return;
    }
    size_t idx = std::min(selected_compare_index_, dir_comparison_.file_deltas.size() - 1);
    const std::string& rel = dir_comparison_.file_deltas[idx].relative_path;
    selected_artifact_diff_ = ArtifactDiff::diffFiles(
        dir_comparison_.baseline_dir, dir_comparison_.candidate_dir, rel);
}

void TerminalTui::setCompareDetailMode(CompareDetailMode mode) {
    compare_detail_mode_ = mode;
    diff_scroll_offset_ = 0;
    if (has_dir_comparison_) {
        active_view_ = TuiView::DIR_COMPARE;
        visited_views_.insert(TuiView::DIR_COMPARE);
        updateSelectedArtifactDiff();
    }
    status_message_ = "Compare detail mode -> " + detailModeToString(compare_detail_mode_);
}

void TerminalTui::cycleCompareDetailMode() {
    if (!has_dir_comparison_) {
        throw std::runtime_error("No artifact directories loaded; run :compare-dirs first");
    }
    if (compare_detail_mode_ == CompareDetailMode::VIOLATIONS) {
        setCompareDetailMode(CompareDetailMode::SIDE_BY_SIDE_DIFF);
    } else if (compare_detail_mode_ == CompareDetailMode::SIDE_BY_SIDE_DIFF) {
        setCompareDetailMode(CompareDetailMode::UNIFIED_DIFF);
    } else {
        setCompareDetailMode(CompareDetailMode::VIOLATIONS);
    }
}

void TerminalTui::toggleDiffChangesOnly() {
    if (!has_dir_comparison_) {
        throw std::runtime_error("No artifact directories loaded for diff filtering");
    }
    diff_changes_only_ = !diff_changes_only_;
    diff_scroll_offset_ = 0;
    status_message_ = std::string("Diff changes-only filter -> ") + (diff_changes_only_ ? "ON" : "OFF");
}

void TerminalTui::scrollCompareDiff(int delta_lines) {
    if (!has_dir_comparison_) {
        throw std::runtime_error("No artifact diff loaded to scroll");
    }
    auto active_rows = diff_changes_only_
        ? ArtifactDiff::filterChangedRows(selected_artifact_diff_, DIFF_CONTEXT_RADIUS)
        : selected_artifact_diff_.rows;
    size_t max_offset = (active_rows.size() > DIFF_VISIBLE_ROWS) ? (active_rows.size() - DIFF_VISIBLE_ROWS) : 0;

    if (delta_lines < 0) {
        size_t dec = static_cast<size_t>(-delta_lines);
        diff_scroll_offset_ = (diff_scroll_offset_ > dec) ? (diff_scroll_offset_ - dec) : 0;
    } else {
        diff_scroll_offset_ = std::min(max_offset, diff_scroll_offset_ + static_cast<size_t>(delta_lines));
    }
    status_message_ = "Diff scroll offset -> line " + std::to_string(diff_scroll_offset_ + 1);
}

void TerminalTui::exportSelectedArtifactDiff(const std::string& out_path) const {
    if (!has_dir_comparison_ || dir_comparison_.file_deltas.empty()) {
        throw std::runtime_error("No compared artifact selected to export diff");
    }
    if (out_path.empty()) {
        throw std::runtime_error("Diff export path must not be empty");
    }
    std::string patch = ArtifactDiff::toUnifiedDiff(
        selected_artifact_diff_, dir_comparison_.baseline_dir, dir_comparison_.candidate_dir);
    std::ofstream out(out_path, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        throw std::runtime_error("Failed to open diff export path: " + out_path);
    }
    out << patch;
    if (!out.good()) {
        throw std::runtime_error("Failed writing unified diff to: " + out_path);
    }
}

void TerminalTui::renderCompareDiffPane(std::ostringstream& oss, bool use_ansi) const {
    if (dir_comparison_.file_deltas.empty()) return;
    std::string pane_rule(DIFF_PANE_WIDTH, '-');
    oss << pane_rule << "-+-" << pane_rule << "\n";

    const auto& d = selected_artifact_diff_;
    std::string mode_label = detailModeToString(compare_detail_mode_);
    std::string filter_tag = diff_changes_only_ ? "CHANGES_ONLY" : "ALL_LINES";

    oss << " Selected Artifact Content Diff (" << d.relative_path
        << " | +" << d.added_lines << " -" << d.removed_lines << " ~" << d.modified_lines << " =" << d.unchanged_lines
        << " | Mode: " << colorize(mode_label, std::string(ansi::BOLD) + ansi::CYAN, use_ansi)
        << " | " << filter_tag << "):\n";

    if (compare_detail_mode_ == CompareDetailMode::UNIFIED_DIFF) {
        std::string patch = ArtifactDiff::toUnifiedDiff(d, "baseline", "candidate");
        auto patch_lines = ArtifactDiff::splitLines(patch);
        size_t start = std::min(diff_scroll_offset_, patch_lines.size());
        size_t end = std::min(patch_lines.size(), start + DIFF_VISIBLE_ROWS);
        for (size_t i = start; i < end; ++i) {
            const std::string& ln = patch_lines[i];
            std::string col = ansi::DIM;
            if (ln.rfind("+++", 0) == 0 || ln.rfind("---", 0) == 0 || ln.rfind("@@", 0) == 0) col = std::string(ansi::BOLD) + ansi::CYAN;
            else if (!ln.empty() && ln[0] == '+') col = ansi::GREEN;
            else if (!ln.empty() && ln[0] == '-') col = ansi::RED;
            oss << "  " << colorize(padOrTruncate(ln, UNIFIED_LINE_WIDTH), col, use_ansi) << "\n";
        }
        return;
    }

    auto rows = diff_changes_only_
        ? ArtifactDiff::filterChangedRows(d, DIFF_CONTEXT_RADIUS)
        : d.rows;
    if (rows.empty()) {
        oss << "  (No differing lines for this artifact.)\n";
        return;
    }

    size_t start = std::min(diff_scroll_offset_, rows.size());
    size_t end = std::min(rows.size(), start + DIFF_VISIBLE_ROWS);
    for (size_t i = start; i < end; ++i) {
        const auto& r = rows[i];
        char lmark = ' ';
        char rmark = ' ';
        std::string lcol = ansi::DIM;
        std::string rcol = ansi::DIM;

        if (r.kind == DiffLineKind::REMOVED) {
            lmark = '-';
            lcol = ansi::RED;
        } else if (r.kind == DiffLineKind::ADDED) {
            rmark = '+';
            rcol = ansi::GREEN;
        } else if (r.kind == DiffLineKind::MODIFIED) {
            lmark = '~';
            rmark = '~';
            lcol = ansi::YELLOW;
            rcol = ansi::YELLOW;
        }

        std::string left_cell = formatLineNum(r.left_line_num) + " " + std::string(1, lmark) + " " +
                                padOrTruncate(r.left_text, DIFF_TEXT_WIDTH);
        std::string right_cell = formatLineNum(r.right_line_num) + " " + std::string(1, rmark) + " " +
                                 padOrTruncate(r.right_text, DIFF_TEXT_WIDTH);

        oss << colorize(padOrTruncate(left_cell, DIFF_PANE_WIDTH), lcol, use_ansi)
            << " | "
            << colorize(padOrTruncate(right_cell, DIFF_PANE_WIDTH), rcol, use_ansi) << "\n";
    }
}

} // namespace quanta
