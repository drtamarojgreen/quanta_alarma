#ifndef TUI_WORKSPACE_H
#define TUI_WORKSPACE_H

#include "app/ProcessManager.h"
#include "scoring/RiskScorer.h"
#include <string>
#include <vector>

namespace quanta {

struct XmlNode;

struct TuiMacroStep {
    std::string kind;   // "key" or "cmd"
    std::string value;  // single key character or command string
};

struct TuiMacro {
    std::string name;
    std::string description;
    std::string created_at;
    int playback_count = 0;
    std::vector<TuiMacroStep> steps;
};

struct ProjectAnnotation {
    std::string id;
    std::string target;     // e.g. "PROJECT", "PROC-002", "SCR006", "R041"
    std::string author;
    std::string tag;        // e.g. "note", "review", "decision", "incident", "ethics"
    std::string timestamp;
    std::string text;
};

struct TuiProject {
    std::string project_id = "PRJ-001";
    std::string name = "QuantaAlarma Workspace";
    std::string description = "Autonomous process governance and scoring workspace";
    std::string owner = "operator";
    std::string rules_dir = DEFAULT_RULES_DIR;
    std::string saved_at;
    std::string file_path;

    std::vector<AutonomousProcess> processes;
    std::vector<std::string> disabled_detection_rules;
    std::vector<std::string> disabled_revision_rules;
    std::vector<std::string> disabled_alert_rules;
    std::vector<ScoringRule> scoring_rules;
    std::vector<TuiMacro> macros;
    std::vector<ProjectAnnotation> annotations;
};

class TuiWorkspaceStore {
public:
    static void saveMacros(const std::string& xml_path, const std::vector<TuiMacro>& macros);
    static std::vector<TuiMacro> loadMacros(const std::string& xml_path);

    static void saveProject(const std::string& xml_path, const TuiProject& project);
    static TuiProject loadProject(const std::string& xml_path);

    static std::string currentIsoTimestamp();

private:
    static ProcessState parseProcessState(const std::string& text);
    static int parseStrictInt(const std::string& val, const std::string& field, const std::string& ctx);
    static double parseStrictDouble(const std::string& val, const std::string& field, const std::string& ctx);
    static bool parseStrictBool(const std::string& val, const std::string& field, const std::string& ctx);
    static void loadProjectSections(const XmlNode& root, const std::string& xml_path, TuiProject& proj);
    static void loadProjectExtras(const XmlNode& root, const std::string& xml_path, TuiProject& proj);
};

} // namespace quanta

#endif // TUI_WORKSPACE_H
