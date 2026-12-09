#ifndef TERMINAL_TUI_H
#define TERMINAL_TUI_H

#include "analysis/ArtifactAuditor.h"
#include "analysis/ArtifactDiff.h"
#include "app/ProcessManager.h"
#include "app/TuiWorkspace.h"
#include <iosfwd>
#include <set>
#include <string>
#include <vector>

namespace quanta {

namespace ansi {
constexpr const char* RESET = "\x1b[0m";
constexpr const char* BOLD = "\x1b[1m";
constexpr const char* DIM = "\x1b[2m";
constexpr const char* CYAN = "\x1b[36m";
constexpr const char* GREEN = "\x1b[32m";
constexpr const char* YELLOW = "\x1b[33m";
constexpr const char* RED = "\x1b[31m";
constexpr const char* MAGENTA = "\x1b[35m";
constexpr const char* INVERSE = "\x1b[7m";
} // namespace ansi

constexpr size_t DEFAULT_JOIN_MAX_ITEMS = 4;

enum class TuiView {
    PROCESSES,
    ALERTS,
    RULE_APPLICATIONS,
    SCORING_RULES,
    SCORE_REVIEW,
    EVENTS,
    WORKSPACE,
    DIR_COMPARE
};

enum class RuleGroupTab {
    DETECTION,
    REVISION,
    ALERT,
    SCORING
};

enum class CompareDetailMode {
    VIOLATIONS,
    SIDE_BY_SIDE_DIFF,
    UNIFIED_DIFF
};

enum class TuiKey {
    NONE,
    UP,
    DOWN,
    START,
    PAUSE,
    STOP,
    TERMINATE,
    RELEASE_QUARANTINE,
    STEP_ONE,
    STEP_ALL,
    TOGGLE_AUTO_REVISE,
    CYCLE_RULE_SCOPE,
    TOGGLE_SELECTED_RULE,
    NEXT_RULE_GROUP,
    PREV_RULE_GROUP,
    WEIGHT_UP,
    WEIGHT_DOWN,
    BONUS_UP,
    BONUS_DOWN,
    ADD_SCORING_RULE,
    EDIT_SCORING_RULE,
    SAVE_SCORING_RULES,
    RECALCULATE_SCORES,
    RECORD_MACRO,
    PLAY_MACRO,
    SAVE_MACROS,
    SAVE_PROJECT,
    LOAD_PROJECT,
    ANNOTATE_PROJECT,
    COMMAND_PROMPT,
    SPAWN_PROCESS,
    RELOAD_XML,
    VIEW_PROCESSES,
    VIEW_ALERTS,
    VIEW_RULE_APPS,
    VIEW_SCORING_RULES,
    VIEW_SCORE_REVIEW,
    VIEW_EVENTS,
    VIEW_WORKSPACE,
    VIEW_COMPARE,
    REFRESH_COMPARE,
    SWAP_COMPARE_DIRS,
    CYCLE_COMPARE_FORMAT,
    CYCLE_DIFF_MODE,
    TOGGLE_DIFF_CHANGES_ONLY,
    DIFF_SCROLL_UP,
    DIFF_SCROLL_DOWN,
    QUIT
};

struct TuiActionResult {
    bool keep_running = true;
    bool action_succeeded = true;
    std::string status_message;
};

class TerminalTui {
public:
    explicit TerminalTui(AutonomousProcessManager& manager, bool use_ansi_color = true);

    static TuiKey mapCharToKey(char ch);
    static char mapKeyToChar(TuiKey key);
    TuiActionResult handleKey(TuiKey key);
    TuiActionResult executeCommand(const std::string& command_line);
    std::string renderFrame(bool use_ansi = true) const;

    // Macro recording, saving, loading, and playback
    void startMacroRecording(const std::string& name, const std::string& description = "");
    TuiMacro stopMacroRecording();
    int playMacro(const std::string& name, int repeat = 1);
    void saveMacrosToFile(const std::string& xml_path);
    void loadMacrosFromFile(const std::string& xml_path);

    // Project saving, loading, metadata, and annotations
    void setProjectMetadata(const std::string& name, const std::string& owner, const std::string& description);
    void saveProjectToFile(const std::string& xml_path);
    void loadProjectFromFile(const std::string& xml_path);
    std::string addProjectAnnotation(
        const std::string& target,
        const std::string& tag,
        const std::string& author,
        const std::string& text);

    // Side-by-side artifact directory comparison
    void compareArtifactDirectories(
        const std::string& baseline_dir,
        const std::string& candidate_dir,
        const ArtifactAuditOptions& options = ArtifactAuditOptions{});
    void refreshArtifactComparison();
    void swapArtifactComparisonDirs();
    void cycleCompareFormatFilter();
    void exportArtifactComparison(const std::string& out_path, const std::string& format = "md") const;
    void setCompareDetailMode(CompareDetailMode mode);
    void cycleCompareDetailMode();
    void toggleDiffChangesOnly();
    void scrollCompareDiff(int delta_lines);
    void exportSelectedArtifactDiff(const std::string& out_path) const;

    int runInteractive();
    int runScripted(const std::string& key_sequence, std::ostream& out, bool use_ansi = false);

    TuiView getActiveView() const { return active_view_; }
    RuleGroupTab getActiveRuleGroup() const { return active_rule_group_; }
    size_t getSelectedIndex() const { return selected_index_; }
    size_t getSelectedRuleIndex() const { return selected_rule_index_; }
    size_t getSelectedScoringIndex() const { return selected_scoring_index_; }
    size_t getSelectedScoreSnapshotIndex() const { return selected_score_index_; }
    size_t getSelectedMacroIndex() const { return selected_macro_index_; }
    const std::string& getStatusMessage() const { return status_message_; }
    size_t getRenderedViewsCount() const { return visited_views_.size(); }
    int getCommandsHandledCount() const { return commands_handled_; }

    bool isRecordingMacro() const { return is_recording_macro_; }
    const std::vector<TuiMacro>& getMacros() const { return macros_; }
    const TuiProject& getProject() const { return project_; }
    int getTotalMacroPlaybacks() const { return total_macro_playbacks_; }
    bool hasDirectoryComparison() const { return has_dir_comparison_; }
    const DirectoryComparisonReport& getDirectoryComparison() const { return dir_comparison_; }
    size_t getSelectedCompareIndex() const { return selected_compare_index_; }
    const ArtifactAuditOptions& getCompareOptions() const { return compare_options_; }
    CompareDetailMode getCompareDetailMode() const { return compare_detail_mode_; }
    bool isDiffChangesOnly() const { return diff_changes_only_; }
    size_t getDiffScrollOffset() const { return diff_scroll_offset_; }
    const ArtifactDiffResult& getSelectedArtifactDiff() const { return selected_artifact_diff_; }

private:
    AutonomousProcessManager& manager_;
    bool use_ansi_color_ = true;
    TuiView active_view_ = TuiView::PROCESSES;
    RuleGroupTab active_rule_group_ = RuleGroupTab::DETECTION;
    size_t selected_index_ = 0;
    size_t selected_rule_index_ = 0;
    size_t selected_scoring_index_ = 0;
    size_t selected_score_index_ = 0;
    size_t selected_macro_index_ = 0;
    size_t selected_compare_index_ = 0;
    int custom_scoring_counter_ = 1;
    int auto_macro_counter_ = 1;
    int next_annotation_id_ = 1;
    int commands_handled_ = 0;
    int total_macro_playbacks_ = 0;

    bool is_recording_macro_ = false;
    bool is_playing_macro_ = false;
    TuiMacro active_recording_;
    std::vector<TuiMacro> macros_;
    TuiProject project_;
    bool has_dir_comparison_ = false;
    DirectoryComparisonReport dir_comparison_;
    ArtifactAuditOptions compare_options_;
    CompareDetailMode compare_detail_mode_ = CompareDetailMode::VIOLATIONS;
    bool diff_changes_only_ = false;
    size_t diff_scroll_offset_ = 0;
    ArtifactDiffResult selected_artifact_diff_;

    std::string status_message_ = "Ready. Views [1-8], D/X/F compare, R/@/M macro, S/L/N project, : cmd, q quit.";
    std::set<TuiView> visited_views_;

    std::string selectedProcessId() const;
    std::string selectedScoringRuleId() const;
    std::string selectedRuleIdInGroup() const;
    std::string selectedMacroName() const;
    size_t currentRuleGroupSize() const;
    void clampSelections();
    static std::string ruleGroupToString(RuleGroupTab tab);
    static bool isRecordableKey(TuiKey key);
    static bool isRecordableCommand(const std::string& cmd);

    bool handleNavigationAndViewKey(TuiKey key);
    bool handleProcessKey(TuiKey key);
    bool handleRuleAndScoringKey(TuiKey key);
    bool handleWorkspaceKey(TuiKey key, bool& keep_running);
    bool dispatchScoringCommand(const std::string& cmd, const std::map<std::string, std::string>& kv);
    bool dispatchRuleCommand(const std::string& cmd, const std::map<std::string, std::string>& kv);
    bool dispatchWorkspaceCommand(const std::string& cmd, const std::map<std::string, std::string>& kv, bool& keep_running);
    bool dispatchCompareCommand(const std::string& cmd, const std::map<std::string, std::string>& kv);

    std::string colorize(const std::string& text, const std::string& ansi_code, bool use_ansi) const;
    std::string formatStateBadge(ProcessState state, bool use_ansi) const;
    std::string formatRiskBadge(int score, bool use_ansi) const;
    static std::string padOrTruncate(const std::string& s, size_t width);
    static int detectTerminalWidth();
    static std::vector<std::string> tokenizeCommand(const std::string& line);
    static std::string joinIds(const std::vector<std::string>& ids, size_t max_items = DEFAULT_JOIN_MAX_ITEMS);

    void renderProcessesView(std::ostringstream& oss, bool use_ansi) const;
    void renderAlertsView(std::ostringstream& oss, bool use_ansi) const;
    void renderRuleApplicationsView(std::ostringstream& oss, bool use_ansi) const;
    void renderScoringRulesView(std::ostringstream& oss, bool use_ansi) const;
    void renderScoreReviewView(std::ostringstream& oss, bool use_ansi) const;
    void renderEventsView(std::ostringstream& oss, bool use_ansi) const;
    void renderWorkspaceView(std::ostringstream& oss, bool use_ansi) const;
    void renderDirCompareView(std::ostringstream& oss, bool use_ansi) const;
    void updateSelectedArtifactDiff();
    void renderCompareDiffPane(std::ostringstream& oss, bool use_ansi) const;
};

} // namespace quanta

#endif // TERMINAL_TUI_H
