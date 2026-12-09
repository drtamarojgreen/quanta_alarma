#include "analysis/ArtifactDiff.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace fs = std::filesystem;

namespace quanta {

namespace {

constexpr size_t MAX_LCS_LINES = 512;

enum class RawEditOp {
    EQUAL,
    DELETE_LEFT,
    INSERT_RIGHT
};

struct RawEdit {
    RawEditOp op = RawEditOp::EQUAL;
    int left_num = 0;
    int right_num = 0;
    std::string text;
};

std::string readFileIfPresent(const fs::path& full_path, bool& exists_out) {
    if (!fs::exists(full_path) || !fs::is_regular_file(full_path)) {
        exists_out = false;
        return "";
    }
    std::ifstream in(full_path, std::ios::binary);
    if (!in.is_open()) {
        throw std::runtime_error("ArtifactDiff Error: Failed to open file '" + full_path.generic_string() + "'");
    }
    exists_out = true;
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

std::vector<RawEdit> computeLcsEdits(
    const std::vector<std::string>& left,
    const std::vector<std::string>& right) {
    const size_t n = left.size();
    const size_t m = right.size();
    std::vector<RawEdit> edits;

    // Guard matrix size for very large files by pairing positional runs cleanly
    if (n > MAX_LCS_LINES || m > MAX_LCS_LINES) {
        size_t limit = std::max(n, m);
        for (size_t i = 0; i < limit; ++i) {
            if (i < n && i < m && left[i] == right[i]) {
                edits.push_back({RawEditOp::EQUAL, static_cast<int>(i + 1), static_cast<int>(i + 1), left[i]});
            } else {
                if (i < n) edits.push_back({RawEditOp::DELETE_LEFT, static_cast<int>(i + 1), 0, left[i]});
                if (i < m) edits.push_back({RawEditOp::INSERT_RIGHT, 0, static_cast<int>(i + 1), right[i]});
            }
        }
        return edits;
    }

    const size_t cols = m + 1;
    std::vector<int> dp((n + 1) * cols, 0);
    for (size_t i = n; i > 0; --i) {
        for (size_t j = m; j > 0; --j) {
            if (left[i - 1] == right[j - 1]) {
                dp[(i - 1) * cols + (j - 1)] = dp[i * cols + j] + 1;
            } else {
                dp[(i - 1) * cols + (j - 1)] = std::max(dp[i * cols + (j - 1)], dp[(i - 1) * cols + j]);
            }
        }
    }

    size_t i = 0;
    size_t j = 0;
    while (i < n || j < m) {
        if (i < n && j < m && left[i] == right[j]) {
            edits.push_back({RawEditOp::EQUAL, static_cast<int>(i + 1), static_cast<int>(j + 1), left[i]});
            ++i;
            ++j;
        } else if (i < n && (j == m || dp[(i + 1) * cols + j] >= dp[i * cols + (j + 1)])) {
            edits.push_back({RawEditOp::DELETE_LEFT, static_cast<int>(i + 1), 0, left[i]});
            ++i;
        } else {
            edits.push_back({RawEditOp::INSERT_RIGHT, 0, static_cast<int>(j + 1), right[j]});
            ++j;
        }
    }
    return edits;
}

void flushPendingRuns(
    std::vector<RawEdit>& dels,
    std::vector<RawEdit>& ins,
    ArtifactDiffResult& result) {
    size_t paired = std::min(dels.size(), ins.size());
    for (size_t k = 0; k < paired; ++k) {
        result.rows.push_back({
            DiffLineKind::MODIFIED, dels[k].left_num, ins[k].right_num, dels[k].text, ins[k].text});
        result.modified_lines++;
    }
    for (size_t k = paired; k < dels.size(); ++k) {
        result.rows.push_back({DiffLineKind::REMOVED, dels[k].left_num, 0, dels[k].text, ""});
        result.removed_lines++;
    }
    for (size_t k = paired; k < ins.size(); ++k) {
        result.rows.push_back({DiffLineKind::ADDED, 0, ins[k].right_num, "", ins[k].text});
        result.added_lines++;
    }
    dels.clear();
    ins.clear();
}

} // namespace

std::vector<std::string> ArtifactDiff::splitLines(const std::string& text) {
    std::vector<std::string> lines;
    if (text.empty()) return lines;
    std::istringstream iss(text);
    std::string line;
    while (std::getline(iss, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        lines.push_back(line);
    }
    return lines;
}

ArtifactDiffResult ArtifactDiff::diffTexts(
    const std::string& relative_path,
    bool left_exists,
    const std::string& left_content,
    bool right_exists,
    const std::string& right_content) {
    ArtifactDiffResult result;
    result.relative_path = relative_path;
    result.left_exists = left_exists;
    result.right_exists = right_exists;

    auto left_lines = left_exists ? splitLines(left_content) : std::vector<std::string>{};
    auto right_lines = right_exists ? splitLines(right_content) : std::vector<std::string>{};
    auto edits = computeLcsEdits(left_lines, right_lines);

    std::vector<RawEdit> pending_dels;
    std::vector<RawEdit> pending_ins;

    for (const auto& e : edits) {
        if (e.op == RawEditOp::EQUAL) {
            flushPendingRuns(pending_dels, pending_ins, result);
            result.rows.push_back({DiffLineKind::CONTEXT, e.left_num, e.right_num, e.text, e.text});
            result.unchanged_lines++;
        } else if (e.op == RawEditOp::DELETE_LEFT) {
            pending_dels.push_back(e);
        } else {
            pending_ins.push_back(e);
        }
    }
    flushPendingRuns(pending_dels, pending_ins, result);
    return result;
}

ArtifactDiffResult ArtifactDiff::diffFiles(
    const std::string& baseline_dir,
    const std::string& candidate_dir,
    const std::string& relative_path) {
    if (relative_path.empty()) {
        throw std::runtime_error("ArtifactDiff Error: relative_path must not be empty");
    }
    bool left_exists = false;
    bool right_exists = false;
    std::string left_content = readFileIfPresent(fs::path(baseline_dir) / relative_path, left_exists);
    std::string right_content = readFileIfPresent(fs::path(candidate_dir) / relative_path, right_exists);
    return diffTexts(relative_path, left_exists, left_content, right_exists, right_content);
}

std::vector<DiffLine> ArtifactDiff::filterChangedRows(const ArtifactDiffResult& diff, int context_radius) {
    if (context_radius < 0) context_radius = 0;
    const size_t total = diff.rows.size();
    std::vector<bool> keep(total, false);

    for (size_t i = 0; i < total; ++i) {
        if (diff.rows[i].kind == DiffLineKind::CONTEXT) continue;
        size_t lo = (i > static_cast<size_t>(context_radius)) ? (i - static_cast<size_t>(context_radius)) : 0;
        size_t hi = std::min(total - 1, i + static_cast<size_t>(context_radius));
        for (size_t k = lo; k <= hi; ++k) keep[k] = true;
    }

    std::vector<DiffLine> filtered;
    for (size_t i = 0; i < total; ++i) {
        if (keep[i]) filtered.push_back(diff.rows[i]);
    }
    return filtered;
}

std::string ArtifactDiff::toUnifiedDiff(
    const ArtifactDiffResult& diff,
    const std::string& left_label,
    const std::string& right_label) {
    std::ostringstream ss;
    ss << "--- " << (diff.left_exists ? (left_label + "/" + diff.relative_path) : "/dev/null") << "\n";
    ss << "+++ " << (diff.right_exists ? (right_label + "/" + diff.relative_path) : "/dev/null") << "\n";

    int left_total = diff.unchanged_lines + diff.removed_lines + diff.modified_lines;
    int right_total = diff.unchanged_lines + diff.added_lines + diff.modified_lines;
    int left_start = (left_total > 0) ? 1 : 0;
    int right_start = (right_total > 0) ? 1 : 0;
    ss << "@@ -" << left_start << "," << left_total << " +" << right_start << "," << right_total << " @@\n";

    for (const auto& row : diff.rows) {
        if (row.kind == DiffLineKind::CONTEXT) {
            ss << " " << row.left_text << "\n";
        } else if (row.kind == DiffLineKind::REMOVED) {
            ss << "-" << row.left_text << "\n";
        } else if (row.kind == DiffLineKind::ADDED) {
            ss << "+" << row.right_text << "\n";
        } else {
            ss << "-" << row.left_text << "\n";
            ss << "+" << row.right_text << "\n";
        }
    }
    return ss.str();
}

} // namespace quanta
