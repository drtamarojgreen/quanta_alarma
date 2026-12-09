#include "app/TerminalTui.h"
#include <algorithm>
#include <cctype>
#include <iomanip>
#include <map>
#include <sstream>
#include <stdexcept>

namespace quanta {

namespace {

constexpr int MAX_MACRO_REPEAT = 20;
constexpr const char* ANN_ID_PREFIX = "ANN-";
constexpr size_t ANN_ID_PREFIX_LEN = 4;

} // namespace

void TerminalTui::startMacroRecording(const std::string& name, const std::string& description) {
    if (is_recording_macro_) {
        throw std::runtime_error("Macro recording is already active ('" + active_recording_.name + "')");
    }
    if (name.empty()) throw std::runtime_error("Macro name must not be empty");

    is_recording_macro_ = true;
    active_recording_ = TuiMacro{};
    active_recording_.name = name;
    active_recording_.description = description.empty() ? "Recorded TUI operator workflow" : description;
    active_recording_.created_at = TuiWorkspaceStore::currentIsoTimestamp();
    manager_.logAuditEvent("MACRO", "MACRO_REC", "Started recording macro '" + name + "'");
}

TuiMacro TerminalTui::stopMacroRecording() {
    if (!is_recording_macro_) throw std::runtime_error("No active macro recording to stop");
    is_recording_macro_ = false;
    TuiMacro finished = active_recording_;
    if (finished.steps.empty()) {
        throw std::runtime_error("Macro '" + finished.name + "' recorded zero steps and was discarded");
    }

    bool replaced = false;
    for (size_t i = 0; i < macros_.size(); ++i) {
        if (macros_[i].name == finished.name) {
            macros_[i] = finished;
            selected_macro_index_ = i;
            replaced = true;
            break;
        }
    }
    if (!replaced) {
        macros_.push_back(finished);
        selected_macro_index_ = macros_.size() - 1;
    }
    project_.macros = macros_;
    manager_.logAuditEvent("MACRO", "MACRO_STOP", "Saved macro '" + finished.name + "' (" + std::to_string(finished.steps.size()) + " step(s))");
    return finished;
}

int TerminalTui::playMacro(const std::string& name, int repeat) {
    if (is_playing_macro_) throw std::runtime_error("Recursive macro playback is not permitted");
    if (repeat < 1 || repeat > MAX_MACRO_REPEAT) throw std::runtime_error("Macro repeat count must be within [1, 20]");

    TuiMacro* target = nullptr;
    for (auto& m : macros_) {
        if (m.name == name) { target = &m; break; }
    }
    if (target == nullptr) throw std::runtime_error("Macro '" + name + "' not found");

    TuiMacro snapshot = *target;
    is_playing_macro_ = true;
    int executed_steps = 0;
    try {
        for (int r = 0; r < repeat; ++r) {
            for (const auto& step : snapshot.steps) {
                if (step.kind == "key" && !step.value.empty()) {
                    handleKey(mapCharToKey(step.value[0]));
                    executed_steps++;
                } else if (step.kind == "cmd") {
                    executeCommand(step.value);
                    executed_steps++;
                }
            }
            target->playback_count++;
            total_macro_playbacks_++;
        }
    } catch (const std::exception&) {
        is_playing_macro_ = false;
        throw;
    }
    is_playing_macro_ = false;
    project_.macros = macros_;
    manager_.logAuditEvent("MACRO", "MACRO_PLAY", "Played macro '" + name + "' x" + std::to_string(repeat));
    return executed_steps;
}

void TerminalTui::saveMacrosToFile(const std::string& xml_path) {
    if (macros_.empty()) throw std::runtime_error("Cannot save macros: no macros recorded or loaded");
    TuiWorkspaceStore::saveMacros(xml_path, macros_);
    manager_.logAuditEvent("MACRO", "MACRO_SAVE", "Saved " + std::to_string(macros_.size()) + " macro(s) to " + xml_path);
}

void TerminalTui::loadMacrosFromFile(const std::string& xml_path) {
    std::vector<TuiMacro> loaded = TuiWorkspaceStore::loadMacros(xml_path);
    for (const auto& m : loaded) {
        auto it = std::find_if(macros_.begin(), macros_.end(), [&](const TuiMacro& e) { return e.name == m.name; });
        if (it != macros_.end()) *it = m;
        else macros_.push_back(m);
    }
    clampSelections();
    project_.macros = macros_;
    manager_.logAuditEvent("MACRO", "MACRO_LOAD", "Loaded " + std::to_string(loaded.size()) + " macro(s) from " + xml_path);
}

void TerminalTui::setProjectMetadata(const std::string& name, const std::string& owner, const std::string& description) {
    if (!name.empty()) project_.name = name;
    if (!owner.empty()) project_.owner = owner;
    if (!description.empty()) project_.description = description;
    manager_.logAuditEvent("PROJECT", "PROJECT_META", "Updated project metadata: '" + project_.name + "'");
}

std::string TerminalTui::addProjectAnnotation(
    const std::string& target,
    const std::string& tag,
    const std::string& author,
    const std::string& text) {
    if (target.empty() || text.empty()) throw std::runtime_error("Annotation Error: target and text must not be empty");
    std::ostringstream id_ss;
    id_ss << "ANN-" << std::setw(3) << std::setfill('0') << next_annotation_id_++;

    ProjectAnnotation ann{
        id_ss.str(), target, author.empty() ? project_.owner : author,
        tag.empty() ? "note" : tag, TuiWorkspaceStore::currentIsoTimestamp(), text};
    project_.annotations.push_back(ann);
    manager_.logAuditEvent("PROJECT", "ANNOTATE", ann.id + " [" + ann.target + "/" + ann.tag + "] " + ann.text);
    return ann.id;
}

void TerminalTui::saveProjectToFile(const std::string& xml_path) {
    project_.rules_dir = manager_.getRulesDir();
    project_.saved_at = TuiWorkspaceStore::currentIsoTimestamp();
    project_.file_path = xml_path;
    project_.processes = manager_.getProcesses();
    project_.disabled_detection_rules = manager_.getDisabledDetectionRuleIds();
    project_.disabled_revision_rules = manager_.getDisabledRevisionRuleIds();
    project_.disabled_alert_rules = manager_.getDisabledAlertRuleIds();
    project_.scoring_rules = manager_.getScorer().getScoringRules();
    project_.macros = macros_;
    TuiWorkspaceStore::saveProject(xml_path, project_);
    manager_.logAuditEvent("PROJECT", "PROJECT_SAVE", "Saved project '" + project_.name + "' to " + xml_path);
}

void TerminalTui::loadProjectFromFile(const std::string& xml_path) {
    TuiProject loaded = TuiWorkspaceStore::loadProject(xml_path);
    if (!loaded.processes.empty()) manager_.restoreProcesses(loaded.processes);
    manager_.restoreDisabledRules(loaded.disabled_detection_rules, loaded.disabled_revision_rules, loaded.disabled_alert_rules);
    if (!loaded.scoring_rules.empty()) manager_.restoreScoringRules(loaded.scoring_rules);

    macros_ = loaded.macros;
    project_ = loaded;

    int max_ann = 0;
    for (const auto& a : project_.annotations) {
        if (a.id.rfind(ANN_ID_PREFIX, 0) == 0 && a.id.size() > ANN_ID_PREFIX_LEN) {
            std::string suf = a.id.substr(ANN_ID_PREFIX_LEN);
            if (!suf.empty() && std::all_of(suf.begin(), suf.end(), [](unsigned char c) { return std::isdigit(c) != 0; })) {
                max_ann = std::max(max_ann, std::stoi(suf));
            }
        }
    }
    next_annotation_id_ = std::max(max_ann + 1, static_cast<int>(project_.annotations.size()) + 1);
    selected_index_ = 0;
    selected_macro_index_ = 0;
    manager_.logAuditEvent("PROJECT", "PROJECT_LOAD", "Loaded project '" + project_.name + "' from " + xml_path);
}

std::vector<std::string> TerminalTui::tokenizeCommand(const std::string& line) {
    std::vector<std::string> tokens;
    std::string current;
    bool in_quotes = false;
    char quote_char = '\0';

    for (char c : line) {
        if (in_quotes) {
            if (c == quote_char) in_quotes = false;
            else current.push_back(c);
        } else if (c == '"' || c == '\'') {
            in_quotes = true;
            quote_char = c;
        } else if (std::isspace(static_cast<unsigned char>(c))) {
            if (!current.empty()) { tokens.push_back(current); current.clear(); }
        } else {
            current.push_back(c);
        }
    }
    if (in_quotes) throw std::runtime_error("Unterminated quoted string in command");
    if (!current.empty()) tokens.push_back(current);
    return tokens;
}

bool TerminalTui::dispatchScoringCommand(const std::string& cmd, const std::map<std::string, std::string>& kv) {
    auto get = [&](const std::string& k, const std::string& def) { return kv.count(k) ? kv.at(k) : def; };
    if (cmd == "add-score") {
        ScoringRule rule;
        rule.id = get("id", "");
        rule.name = get("name", "");
        rule.target_category = get("cat", "any");
        rule.target_rule_id = get("rule", "any");
        rule.weight = kv.count("weight") ? std::stod(kv.at("weight")) : 1.0;
        rule.bonus_points = kv.count("bonus") ? std::stoi(kv.at("bonus")) : 0;
        rule.min_severity = kv.count("min_sev") ? std::stoi(kv.at("min_sev")) : 1;
        rule.enabled = kv.count("enabled") ? (kv.at("enabled") == "true") : true;
        rule.owner = get("owner", "tui-operator");
        rule.rationale = get("rationale", "Added dynamically via QuantaAlarma TUI.");
        rule.source_xml = manager_.getRulesDir() + "/scoring_rules.xml";
        manager_.addScoringRule(rule);
        selected_scoring_index_ = manager_.getScorer().getScoringRules().size() - 1;
        active_view_ = TuiView::SCORING_RULES;
        visited_views_.insert(active_view_);
        status_message_ = "Added scoring rule " + rule.id + " (" + rule.name + ")";
        return true;
    }
    if (cmd == "edit-score") {
        if (!kv.count("id")) throw std::runtime_error("edit-score requires id=<SCORING_RULE_ID>");
        std::string id = kv.at("id");
        ScoringRule edited = manager_.getScorer().getScoringRule(id);
        if (kv.count("name")) edited.name = kv.at("name");
        if (kv.count("cat")) edited.target_category = kv.at("cat");
        if (kv.count("rule")) edited.target_rule_id = kv.at("rule");
        if (kv.count("weight")) edited.weight = std::stod(kv.at("weight"));
        if (kv.count("bonus")) edited.bonus_points = std::stoi(kv.at("bonus"));
        if (kv.count("min_sev")) edited.min_severity = std::stoi(kv.at("min_sev"));
        if (kv.count("enabled")) {
            const std::string& en = kv.at("enabled");
            if (en != "true" && en != "false") throw std::runtime_error("enabled must be 'true' or 'false'");
            edited.enabled = (en == "true");
        }
        if (kv.count("owner")) edited.owner = kv.at("owner");
        if (kv.count("rationale")) edited.rationale = kv.at("rationale");
        manager_.updateScoringRule(id, edited);
        status_message_ = "Updated scoring rule " + id;
        return true;
    }
    if (cmd == "save-scores") { manager_.saveScoringRules(); status_message_ = "Saved scoring rules XML"; return true; }
    if (cmd == "recalc") {
        int updated = manager_.recalculateScoreHistory();
        status_message_ = "Recalculated scores (" + std::to_string(updated) + " snapshot(s) changed)";
        return true;
    }
    return false;
}

bool TerminalTui::dispatchRuleCommand(const std::string& cmd, const std::map<std::string, std::string>& kv) {
    if (cmd == "toggle-rule") {
        if (!kv.count("group") || !kv.count("id")) throw std::runtime_error("toggle-rule requires group= and id=");
        manager_.toggleRuleApplication(kv.at("group"), kv.at("id"));
        status_message_ = "Toggled " + kv.at("group") + " rule " + kv.at("id");
        return true;
    }
    if (cmd == "scope") {
        if (!kv.count("proc") || !kv.count("scope")) throw std::runtime_error("scope requires proc= and scope=");
        RuleApplicationScope parsed = parseRuleScope(kv.at("scope"));
        manager_.setProcessRuleScope(kv.at("proc"), parsed);
        status_message_ = "Set " + kv.at("proc") + " scope to " + ruleScopeToString(parsed);
        return true;
    }
    if (cmd == "reload") { manager_.reloadXmlRules(); status_message_ = "Reloaded all XML rules"; return true; }
    if (cmd == "spawn") {
        if (!kv.count("name") || !kv.count("scenario")) throw std::runtime_error("spawn requires name= and scenario=");
        auto providers = manager_.listProviders();
        std::string provider = kv.count("provider") ? kv.at("provider") : (providers.empty() ? "" : providers.front());
        int threshold = kv.count("threshold") ? std::stoi(kv.at("threshold")) : DEFAULT_QUARANTINE_THRESHOLD;
        std::string pid = manager_.spawnProcess(kv.at("name"), provider, kv.at("scenario"), threshold);
        selected_index_ = manager_.getProcesses().size() - 1;
        status_message_ = "Spawned " + pid + " (" + kv.at("name") + ")";
        return true;
    }
    return false;
}

bool TerminalTui::dispatchWorkspaceCommand(const std::string& cmd, const std::map<std::string, std::string>& kv, bool& keep_running) {
    auto get = [&](const std::string& k, const std::string& def) { return kv.count(k) ? kv.at(k) : def; };
    if (cmd == "macro-rec") {
        std::string name = get("name", "macro_" + std::to_string(auto_macro_counter_++));
        startMacroRecording(name, get("desc", ""));
        status_message_ = "Recording macro '" + name + "'...";
        return true;
    }
    if (cmd == "macro-stop") {
        TuiMacro saved = stopMacroRecording();
        status_message_ = "Recorded macro '" + saved.name + "' (" + std::to_string(saved.steps.size()) + " step(s))";
        return true;
    }
    if (cmd == "macro-play") {
        std::string name = kv.count("name") ? kv.at("name") : selectedMacroName();
        int repeat = kv.count("repeat") ? std::stoi(kv.at("repeat")) : 1;
        int steps = playMacro(name, repeat);
        status_message_ = "Played macro '" + name + "' x" + std::to_string(repeat) + " (" + std::to_string(steps) + " step(s))";
        return true;
    }
    if (cmd == "macro-save") {
        if (!kv.count("path")) throw std::runtime_error("macro-save requires path=");
        saveMacrosToFile(kv.at("path"));
        status_message_ = "Saved macros to " + kv.at("path");
        return true;
    }
    if (cmd == "macro-load") {
        if (!kv.count("path")) throw std::runtime_error("macro-load requires path=");
        loadMacrosFromFile(kv.at("path"));
        status_message_ = "Loaded macros from " + kv.at("path");
        return true;
    }
    if (cmd == "project-meta") { setProjectMetadata(get("name", ""), get("owner", ""), get("desc", "")); status_message_ = "Updated project metadata"; return true; }
    if (cmd == "project-save") {
        std::string path = get("path", project_.file_path);
        if (path.empty()) throw std::runtime_error("project-save requires path=");
        if (kv.count("name") || kv.count("owner") || kv.count("desc")) setProjectMetadata(get("name", ""), get("owner", ""), get("desc", ""));
        saveProjectToFile(path);
        status_message_ = "Saved project '" + project_.name + "' to " + path;
        return true;
    }
    if (cmd == "project-load") {
        if (!kv.count("path")) throw std::runtime_error("project-load requires path=");
        loadProjectFromFile(kv.at("path"));
        status_message_ = "Loaded project '" + project_.name + "' from " + kv.at("path");
        return true;
    }
    if (cmd == "annotate") {
        if (!kv.count("text")) throw std::runtime_error("annotate requires text=");
        std::string ann_id = addProjectAnnotation(get("target", "PROJECT"), get("tag", "note"), get("author", project_.owner), kv.at("text"));
        status_message_ = "Added annotation " + ann_id;
        return true;
    }
    if (cmd == "quit" || cmd == "q") { status_message_ = "Exiting QuantaAlarma TUI."; keep_running = false; return true; }
    return false;
}

TuiActionResult TerminalTui::executeCommand(const std::string& command_line) {
    TuiActionResult res;
    commands_handled_++;

    try {
        std::string trimmed = (!command_line.empty() && command_line[0] == ':') ? command_line.substr(1) : command_line;
        auto tokens = tokenizeCommand(trimmed);
        if (tokens.empty()) { res.status_message = status_message_; return res; }

        const std::string& cmd = tokens[0];
        std::map<std::string, std::string> kv;
        for (size_t i = 1; i < tokens.size(); ++i) {
            size_t eq = tokens[i].find('=');
            if (eq == std::string::npos || eq == 0) throw std::runtime_error("Expected key=value argument, got '" + tokens[i] + "'");
            kv[tokens[i].substr(0, eq)] = tokens[i].substr(eq + 1);
        }

        bool ok = dispatchScoringCommand(cmd, kv) ||
                  dispatchRuleCommand(cmd, kv) ||
                  dispatchWorkspaceCommand(cmd, kv, res.keep_running) ||
                  dispatchCompareCommand(cmd, kv);
        if (!ok) throw std::runtime_error("Unknown command '" + cmd + "'");

        if (is_recording_macro_ && !is_playing_macro_ && isRecordableCommand(cmd)) {
            active_recording_.steps.push_back({"cmd", trimmed});
        }
    } catch (const std::exception& e) {
        res.action_succeeded = false;
        status_message_ = std::string("Command error: ") + e.what();
    }

    res.status_message = status_message_;
    return res;
}

} // namespace quanta
