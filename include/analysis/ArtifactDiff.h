#ifndef ARTIFACT_DIFF_H
#define ARTIFACT_DIFF_H

#include <string>
#include <vector>

namespace quanta {

enum class DiffLineKind {
    CONTEXT,
    REMOVED,
    ADDED,
    MODIFIED
};

struct DiffLine {
    DiffLineKind kind = DiffLineKind::CONTEXT;
    int left_line_num = 0;
    int right_line_num = 0;
    std::string left_text;
    std::string right_text;
};

struct ArtifactDiffResult {
    std::string relative_path;
    bool left_exists = false;
    bool right_exists = false;
    int added_lines = 0;
    int removed_lines = 0;
    int modified_lines = 0;
    int unchanged_lines = 0;
    std::vector<DiffLine> rows;
};

class ArtifactDiff {
public:
    static std::vector<std::string> splitLines(const std::string& text);

    static ArtifactDiffResult diffTexts(
        const std::string& relative_path,
        bool left_exists,
        const std::string& left_content,
        bool right_exists,
        const std::string& right_content);

    static ArtifactDiffResult diffFiles(
        const std::string& baseline_dir,
        const std::string& candidate_dir,
        const std::string& relative_path);

    static std::vector<DiffLine> filterChangedRows(
        const ArtifactDiffResult& diff,
        int context_radius = 1);

    static std::string toUnifiedDiff(
        const ArtifactDiffResult& diff,
        const std::string& left_label,
        const std::string& right_label);
};

} // namespace quanta

#endif // ARTIFACT_DIFF_H
