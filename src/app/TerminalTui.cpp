#include "app/TerminalTui.h"
#include <algorithm>
#include <iostream>
#include <stdexcept>

#ifndef _WIN32
#include <sys/select.h>
#include <termios.h>
#include <unistd.h>
#else
#include <conio.h>
#endif

namespace quanta {

namespace {

#ifndef _WIN32
constexpr long ESC_SEQ_TIMEOUT_USEC = 30000;
#else
constexpr int WIN_EXTENDED_KEY_PREFIX = 224;
constexpr int WIN_ARROW_UP = 72;
constexpr int WIN_ARROW_DOWN = 80;
constexpr int WIN_ARROW_LEFT = 75;
constexpr int WIN_ARROW_RIGHT = 77;
#endif

#ifndef _WIN32
class RawTerminalSession {
public:
    RawTerminalSession() {
        active_ = (isatty(STDIN_FILENO) == 1 && isatty(STDOUT_FILENO) == 1);
        if (!active_) return;
        if (tcgetattr(STDIN_FILENO, &orig_termios_) != 0) {
            active_ = false;
            return;
        }
        enableRaw();
        std::cout << "\x1b[?1049h\x1b[?25l" << std::flush;
    }

    ~RawTerminalSession() {
        if (!active_) return;
        std::cout << "\x1b[?25h\x1b[?1049l" << std::flush;
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &orig_termios_);
    }

    bool isTty() const { return active_; }

    std::string promptLine(const std::string& prompt) {
        if (active_) {
            tcsetattr(STDIN_FILENO, TCSAFLUSH, &orig_termios_);
            std::cout << "\x1b[?25h" << prompt << std::flush;
        } else {
            std::cout << prompt << std::flush;
        }
        std::string line;
        std::getline(std::cin, line);
        if (active_) {
            enableRaw();
            std::cout << "\x1b[?25l" << std::flush;
        }
        return line;
    }

    TuiKey readKey() const {
        char c = 0;
        if (read(STDIN_FILENO, &c, 1) <= 0) return TuiKey::QUIT;
        if (c != '\x1b') return TerminalTui::mapCharToKey(c);

        fd_set set;
        FD_ZERO(&set);
        FD_SET(STDIN_FILENO, &set);
        timeval tv{0, ESC_SEQ_TIMEOUT_USEC};
        if (select(STDIN_FILENO + 1, &set, nullptr, nullptr, &tv) <= 0) return TuiKey::QUIT;

        char seq[2] = {0, 0};
        if (read(STDIN_FILENO, &seq[0], 1) == 1 && read(STDIN_FILENO, &seq[1], 1) == 1 && seq[0] == '[') {
            if (seq[1] == 'A') return TuiKey::UP;
            if (seq[1] == 'B') return TuiKey::DOWN;
            if (seq[1] == 'C') return TuiKey::NEXT_RULE_GROUP;
            if (seq[1] == 'D') return TuiKey::PREV_RULE_GROUP;
        }
        return TuiKey::QUIT;
    }

private:
    bool active_ = false;
    termios orig_termios_{};

    void enableRaw() {
        termios raw = orig_termios_;
        raw.c_lflag &= static_cast<tcflag_t>(~(ICANON | ECHO));
        raw.c_cc[VMIN] = 1;
        raw.c_cc[VTIME] = 0;
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw);
    }
};
#endif

} // namespace

TerminalTui::TerminalTui(AutonomousProcessManager& manager, bool use_ansi_color)
    : manager_(manager), use_ansi_color_(use_ansi_color) {
    visited_views_.insert(TuiView::PROCESSES);
    project_.rules_dir = manager_.getRulesDir();
}

std::string TerminalTui::ruleGroupToString(RuleGroupTab tab) {
    switch (tab) {
        case RuleGroupTab::DETECTION: return "detection";
        case RuleGroupTab::REVISION: return "revision";
        case RuleGroupTab::ALERT: return "alert";
        case RuleGroupTab::SCORING: return "scoring";
    }
    return "detection";
}

TuiKey TerminalTui::mapCharToKey(char ch) {
    switch (ch) {
        case 'k': return TuiKey::UP;
        case 'j': return TuiKey::DOWN;
        case 's': return TuiKey::START;
        case 'p': return TuiKey::PAUSE;
        case 'x': return TuiKey::STOP;
        case 'K': return TuiKey::TERMINATE;
        case 'u': return TuiKey::RELEASE_QUARANTINE;
        case 't': return TuiKey::STEP_ONE;
        case 'T': return TuiKey::STEP_ALL;
        case 'a': return TuiKey::TOGGLE_AUTO_REVISE;
        case 'm': return TuiKey::CYCLE_RULE_SCOPE;
        case ' ': return TuiKey::TOGGLE_SELECTED_RULE;
        case ']': case '\t': return TuiKey::NEXT_RULE_GROUP;
        case '[': return TuiKey::PREV_RULE_GROUP;
        case '+': case '=': return TuiKey::WEIGHT_UP;
        case '-': return TuiKey::WEIGHT_DOWN;
        case '>': case '.': return TuiKey::BONUS_UP;
        case '<': case ',': return TuiKey::BONUS_DOWN;
        case 'c': return TuiKey::ADD_SCORING_RULE;
        case 'e': return TuiKey::EDIT_SCORING_RULE;
        case 'w': return TuiKey::SAVE_SCORING_RULES;
        case 'v': return TuiKey::RECALCULATE_SCORES;
        case 'R': return TuiKey::RECORD_MACRO;
        case '@': return TuiKey::PLAY_MACRO;
        case 'M': return TuiKey::SAVE_MACROS;
        case 'S': return TuiKey::SAVE_PROJECT;
        case 'L': return TuiKey::LOAD_PROJECT;
        case 'N': return TuiKey::ANNOTATE_PROJECT;
        case ':': return TuiKey::COMMAND_PROMPT;
        case 'n': return TuiKey::SPAWN_PROCESS;
        case 'r': return TuiKey::RELOAD_XML;
        case '1': return TuiKey::VIEW_PROCESSES;
        case '2': return TuiKey::VIEW_ALERTS;
        case '3': return TuiKey::VIEW_RULE_APPS;
        case '4': return TuiKey::VIEW_SCORING_RULES;
        case '5': return TuiKey::VIEW_SCORE_REVIEW;
        case '6': return TuiKey::VIEW_EVENTS;
        case '7': return TuiKey::VIEW_WORKSPACE;
        case '8': return TuiKey::VIEW_COMPARE;
        case 'D': return TuiKey::REFRESH_COMPARE;
        case 'X': return TuiKey::SWAP_COMPARE_DIRS;
        case 'F': return TuiKey::CYCLE_COMPARE_FORMAT;
        case 'd': return TuiKey::CYCLE_DIFF_MODE;
        case 'C': return TuiKey::TOGGLE_DIFF_CHANGES_ONLY;
        case '{': return TuiKey::DIFF_SCROLL_UP;
        case '}': return TuiKey::DIFF_SCROLL_DOWN;
        case 'q': case 'Q': return TuiKey::QUIT;
        default: return TuiKey::NONE;
    }
}

char TerminalTui::mapKeyToChar(TuiKey key) {
    switch (key) {
        case TuiKey::UP: return 'k';
        case TuiKey::DOWN: return 'j';
        case TuiKey::START: return 's';
        case TuiKey::PAUSE: return 'p';
        case TuiKey::STOP: return 'x';
        case TuiKey::TERMINATE: return 'K';
        case TuiKey::RELEASE_QUARANTINE: return 'u';
        case TuiKey::STEP_ONE: return 't';
        case TuiKey::STEP_ALL: return 'T';
        case TuiKey::TOGGLE_AUTO_REVISE: return 'a';
        case TuiKey::CYCLE_RULE_SCOPE: return 'm';
        case TuiKey::TOGGLE_SELECTED_RULE: return ' ';
        case TuiKey::NEXT_RULE_GROUP: return ']';
        case TuiKey::PREV_RULE_GROUP: return '[';
        case TuiKey::WEIGHT_UP: return '+';
        case TuiKey::WEIGHT_DOWN: return '-';
        case TuiKey::BONUS_UP: return '>';
        case TuiKey::BONUS_DOWN: return '<';
        case TuiKey::ADD_SCORING_RULE: return 'c';
        case TuiKey::EDIT_SCORING_RULE: return 'e';
        case TuiKey::SAVE_SCORING_RULES: return 'w';
        case TuiKey::RECALCULATE_SCORES: return 'v';
        case TuiKey::SPAWN_PROCESS: return 'n';
        case TuiKey::RELOAD_XML: return 'r';
        case TuiKey::VIEW_PROCESSES: return '1';
        case TuiKey::VIEW_ALERTS: return '2';
        case TuiKey::VIEW_RULE_APPS: return '3';
        case TuiKey::VIEW_SCORING_RULES: return '4';
        case TuiKey::VIEW_SCORE_REVIEW: return '5';
        case TuiKey::VIEW_EVENTS: return '6';
        case TuiKey::VIEW_WORKSPACE: return '7';
        case TuiKey::VIEW_COMPARE: return '8';
        case TuiKey::REFRESH_COMPARE: return 'D';
        case TuiKey::SWAP_COMPARE_DIRS: return 'X';
        case TuiKey::CYCLE_COMPARE_FORMAT: return 'F';
        case TuiKey::CYCLE_DIFF_MODE: return 'd';
        case TuiKey::TOGGLE_DIFF_CHANGES_ONLY: return 'C';
        case TuiKey::DIFF_SCROLL_UP: return '{';
        case TuiKey::DIFF_SCROLL_DOWN: return '}';
        default: return '\0';
    }
}

bool TerminalTui::isRecordableKey(TuiKey key) {
    switch (key) {
        case TuiKey::NONE: case TuiKey::QUIT: case TuiKey::RECORD_MACRO:
        case TuiKey::PLAY_MACRO: case TuiKey::SAVE_MACROS: case TuiKey::COMMAND_PROMPT:
            return false;
        default:
            return mapKeyToChar(key) != '\0';
    }
}

bool TerminalTui::isRecordableCommand(const std::string& cmd) {
    return cmd != "macro-rec" && cmd != "macro-stop" && cmd != "macro-play" &&
           cmd != "macro-save" && cmd != "macro-load" && cmd != "quit" && cmd != "q";
}

void TerminalTui::clampSelections() {
    if (!manager_.getProcesses().empty() && selected_index_ >= manager_.getProcesses().size()) {
        selected_index_ = manager_.getProcesses().size() - 1;
    }
    if (!manager_.getScorer().getScoringRules().empty() && selected_scoring_index_ >= manager_.getScorer().getScoringRules().size()) {
        selected_scoring_index_ = manager_.getScorer().getScoringRules().size() - 1;
    }
    if (!manager_.getScoreHistory().empty() && selected_score_index_ >= manager_.getScoreHistory().size()) {
        selected_score_index_ = manager_.getScoreHistory().size() - 1;
    }
    if (!macros_.empty() && selected_macro_index_ >= macros_.size()) {
        selected_macro_index_ = macros_.size() - 1;
    }
    if (!dir_comparison_.file_deltas.empty() && selected_compare_index_ >= dir_comparison_.file_deltas.size()) {
        selected_compare_index_ = dir_comparison_.file_deltas.size() - 1;
    }
    size_t rg = currentRuleGroupSize();
    if (rg > 0 && selected_rule_index_ >= rg) selected_rule_index_ = rg - 1;
}

std::string TerminalTui::selectedProcessId() const {
    const auto& procs = manager_.getProcesses();
    if (procs.empty()) throw std::runtime_error("No autonomous processes registered");
    return procs[std::min(selected_index_, procs.size() - 1)].process_id;
}

std::string TerminalTui::selectedScoringRuleId() const {
    const auto& rules = manager_.getScorer().getScoringRules();
    if (rules.empty()) throw std::runtime_error("No scoring rules loaded");
    return rules[std::min(selected_scoring_index_, rules.size() - 1)].id;
}

std::string TerminalTui::selectedMacroName() const {
    if (macros_.empty()) throw std::runtime_error("No macros recorded or loaded");
    return macros_[std::min(selected_macro_index_, macros_.size() - 1)].name;
}

size_t TerminalTui::currentRuleGroupSize() const {
    switch (active_rule_group_) {
        case RuleGroupTab::DETECTION: return manager_.getEngine().getRules().size();
        case RuleGroupTab::REVISION: return manager_.getReviser().getRevisionRules().size();
        case RuleGroupTab::ALERT: return manager_.getAlerter().getAlertRules().size();
        case RuleGroupTab::SCORING: return manager_.getScorer().getScoringRules().size();
    }
    return 0;
}

std::string TerminalTui::selectedRuleIdInGroup() const {
    size_t sz = currentRuleGroupSize();
    if (sz == 0) throw std::runtime_error("Selected rule group has no loaded rules");
    size_t idx = std::min(selected_rule_index_, sz - 1);
    switch (active_rule_group_) {
        case RuleGroupTab::DETECTION: return manager_.getEngine().getRules()[idx].id;
        case RuleGroupTab::REVISION: return manager_.getReviser().getRevisionRules()[idx].id;
        case RuleGroupTab::ALERT: return manager_.getAlerter().getAlertRules()[idx].id;
        case RuleGroupTab::SCORING: return manager_.getScorer().getScoringRules()[idx].id;
    }
    throw std::runtime_error("Unknown rule group tab");
}

int TerminalTui::runScripted(const std::string& key_sequence, std::ostream& out, bool use_ansi) {
    bool running = true;
    for (size_t i = 0; i < key_sequence.size() && running; ++i) {
        if (key_sequence[i] == ':') {
            size_t end_pos = key_sequence.find(';', i + 1);
            std::string cmd = (end_pos == std::string::npos)
                ? key_sequence.substr(i + 1)
                : key_sequence.substr(i + 1, end_pos - i - 1);
            running = executeCommand(cmd).keep_running;
            if (end_pos == std::string::npos) break;
            i = end_pos;
            continue;
        }
        running = handleKey(mapCharToKey(key_sequence[i])).keep_running;
    }
    out << renderFrame(use_ansi);
    return 0;
}

int TerminalTui::runInteractive() {
#ifndef _WIN32
    RawTerminalSession session;
    bool ansi = use_ansi_color_ && session.isTty();
    bool running = true;
    while (running) {
        std::cout << renderFrame(ansi) << std::flush;
        TuiKey key = session.readKey();
        if (key == TuiKey::COMMAND_PROMPT) {
            running = executeCommand(session.promptLine(":")).keep_running;
        } else if (key == TuiKey::EDIT_SCORING_RULE && active_view_ == TuiView::SCORING_RULES && session.isTty()) {
            std::string sid = selectedScoringRuleId();
            std::string line = session.promptLine("Edit " + sid + " (weight= bonus= min_sev= name=): ");
            if (!line.empty()) running = executeCommand("edit-score id=" + sid + " " + line).keep_running;
        } else if (key == TuiKey::ADD_SCORING_RULE && active_view_ == TuiView::SCORING_RULES && session.isTty()) {
            std::string line = session.promptLine("Add scoring rule (id= name= cat= weight= bonus=) [Enter=preset]: ");
            running = line.empty() ? handleKey(key).keep_running : executeCommand("add-score " + line).keep_running;
        } else if (key == TuiKey::ANNOTATE_PROJECT && session.isTty()) {
            std::string line = session.promptLine("Annotate (target= tag= text=) [Enter=quick]: ");
            running = line.empty() ? handleKey(key).keep_running : executeCommand("annotate " + line).keep_running;
        } else {
            running = handleKey(key).keep_running;
        }
    }
    return 0;
#else
    bool running = true;
    while (running) {
        std::cout << renderFrame(use_ansi_color_) << std::flush;
        int ch = _getch();
        if (ch == 0 || ch == WIN_EXTENDED_KEY_PREFIX) {
            int arrow = _getch();
            if (arrow == WIN_ARROW_UP) running = handleKey(TuiKey::UP).keep_running;
            else if (arrow == WIN_ARROW_DOWN) running = handleKey(TuiKey::DOWN).keep_running;
            else if (arrow == WIN_ARROW_LEFT) running = handleKey(TuiKey::PREV_RULE_GROUP).keep_running;
            else if (arrow == WIN_ARROW_RIGHT) running = handleKey(TuiKey::NEXT_RULE_GROUP).keep_running;
            continue;
        }
        TuiKey key = mapCharToKey(static_cast<char>(ch));
        if (key == TuiKey::COMMAND_PROMPT) {
            std::cout << ":" << std::flush;
            std::string cmd;
            std::getline(std::cin, cmd);
            running = executeCommand(cmd).keep_running;
        } else {
            running = handleKey(key).keep_running;
        }
    }
    return 0;
#endif
}

} // namespace quanta
