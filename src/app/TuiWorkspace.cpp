#include "app/TuiWorkspace.h"
#include "app/ConfigManager.h"
#include "analysis/XmlParser.h"
#include "analysis/XmlRuleLoader.h"
#include <chrono>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <set>
#include <sstream>
#include <stdexcept>

namespace quanta {

namespace {

void writeMacroElements(std::ostream& out, const std::vector<TuiMacro>& macros, const std::string& indent) {
    for (const auto& m : macros) {
        out << indent << "<macro name=\"" << XmlRuleLoader::escapeXml(m.name)
            << "\" playback_count=\"" << m.playback_count << "\">\n";
        out << indent << "  <description>" << XmlRuleLoader::escapeXml(m.description) << "</description>\n";
        out << indent << "  <created_at>" << XmlRuleLoader::escapeXml(m.created_at) << "</created_at>\n";
        out << indent << "  <steps>\n";
        for (const auto& st : m.steps) {
            out << indent << "    <step kind=\"" << XmlRuleLoader::escapeXml(st.kind) << "\">"
                << XmlRuleLoader::escapeXml(st.value) << "</step>\n";
        }
        out << indent << "  </steps>\n";
        out << indent << "</macro>\n";
    }
}

void writeProcessesSection(std::ostream& out, const std::vector<AutonomousProcess>& processes) {
    out << "  <processes>\n";
    for (const auto& p : processes) {
        out << "    <process id=\"" << XmlRuleLoader::escapeXml(p.process_id)
            << "\" provider=\"" << XmlRuleLoader::escapeXml(p.provider_name)
            << "\" scenario=\"" << XmlRuleLoader::escapeXml(p.scenario_tag)
            << "\" state=\"" << XmlRuleLoader::escapeXml(processStateToString(p.state))
            << "\" scope=\"" << XmlRuleLoader::escapeXml(ruleScopeToString(p.rule_scope))
            << "\" auto_revise=\"" << (p.auto_revise ? "true" : "false")
            << "\" quarantine_threshold=\"" << p.quarantine_threshold
            << "\" ticks=\"" << p.ticks_executed
            << "\" last_pre_risk=\"" << p.last_pre_risk
            << "\" last_post_risk=\"" << p.last_post_risk
            << "\" total_findings=\"" << p.total_findings
            << "\" total_revisions=\"" << p.total_revisions
            << "\" total_alerts=\"" << p.total_alerts << "\">\n";
        out << "      <name>" << XmlRuleLoader::escapeXml(p.name) << "</name>\n";
        out << "      <last_revised_excerpt>" << XmlRuleLoader::escapeXml(p.last_revised_excerpt) << "</last_revised_excerpt>\n";
        out << "      <last_alert_summary>" << XmlRuleLoader::escapeXml(p.last_alert_summary) << "</last_alert_summary>\n";
        out << "    </process>\n";
    }
    out << "  </processes>\n";
}

void writeScoringAndRulesSection(std::ostream& out, const TuiProject& project) {
    out << "  <disabled_rules>\n";
    for (const auto& id : project.disabled_detection_rules) {
        out << "    <rule group=\"detection\" id=\"" << XmlRuleLoader::escapeXml(id) << "\" />\n";
    }
    for (const auto& id : project.disabled_revision_rules) {
        out << "    <rule group=\"revision\" id=\"" << XmlRuleLoader::escapeXml(id) << "\" />\n";
    }
    for (const auto& id : project.disabled_alert_rules) {
        out << "    <rule group=\"alert\" id=\"" << XmlRuleLoader::escapeXml(id) << "\" />\n";
    }
    out << "  </disabled_rules>\n";

    out << "  <scoring_rules>\n";
    for (const auto& sr : project.scoring_rules) {
        out << "    <scoring_rule id=\"" << XmlRuleLoader::escapeXml(sr.id)
            << "\" target_category=\"" << XmlRuleLoader::escapeXml(sr.target_category)
            << "\" target_rule_id=\"" << XmlRuleLoader::escapeXml(sr.target_rule_id)
            << "\" weight=\"" << std::fixed << std::setprecision(2) << sr.weight
            << "\" bonus_points=\"" << sr.bonus_points
            << "\" min_severity=\"" << sr.min_severity
            << "\" enabled=\"" << (sr.enabled ? "true" : "false") << "\">\n";
        out << "      <name>" << XmlRuleLoader::escapeXml(sr.name) << "</name>\n";
        out << "      <owner>" << XmlRuleLoader::escapeXml(sr.owner) << "</owner>\n";
        out << "      <rationale>" << XmlRuleLoader::escapeXml(sr.rationale) << "</rationale>\n";
        out << "    </scoring_rule>\n";
    }
    out << "  </scoring_rules>\n";
}

void writeAnnotationsSection(std::ostream& out, const std::vector<ProjectAnnotation>& annotations) {
    out << "  <annotations>\n";
    for (const auto& a : annotations) {
        out << "    <annotation id=\"" << XmlRuleLoader::escapeXml(a.id)
            << "\" target=\"" << XmlRuleLoader::escapeXml(a.target)
            << "\" author=\"" << XmlRuleLoader::escapeXml(a.author)
            << "\" tag=\"" << XmlRuleLoader::escapeXml(a.tag)
            << "\" timestamp=\"" << XmlRuleLoader::escapeXml(a.timestamp) << "\">"
            << XmlRuleLoader::escapeXml(a.text) << "</annotation>\n";
    }
    out << "  </annotations>\n";
}

} // namespace

std::string TuiWorkspaceStore::currentIsoTimestamp() {
    auto now = std::chrono::system_clock::now();
    std::time_t now_time = std::chrono::system_clock::to_time_t(now);
    std::tm tm_buf{};
#ifdef _WIN32
    if (gmtime_s(&tm_buf, &now_time) != 0) {
        throw std::runtime_error("Workspace Error: Failed to format UTC timestamp via gmtime_s");
    }
#else
    if (gmtime_r(&now_time, &tm_buf) == nullptr) {
        throw std::runtime_error("Workspace Error: Failed to format UTC timestamp via gmtime_r");
    }
#endif
    char buf[64];
    if (std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &tm_buf)) return std::string(buf);
    throw std::runtime_error("Workspace Error: Failed to format ISO timestamp");
}

ProcessState TuiWorkspaceStore::parseProcessState(const std::string& text) {
    if (text == "STOPPED") return ProcessState::STOPPED;
    if (text == "RUNNING") return ProcessState::RUNNING;
    if (text == "PAUSED") return ProcessState::PAUSED;
    if (text == "QUARANTINED") return ProcessState::QUARANTINED;
    if (text == "TERMINATED") return ProcessState::TERMINATED;
    throw std::runtime_error("Project XML Error: Unknown ProcessState '" + text + "'");
}

int TuiWorkspaceStore::parseStrictInt(const std::string& val, const std::string& field, const std::string& ctx) {
    size_t idx = 0;
    int parsed = 0;
    try {
        parsed = std::stoi(val, &idx);
    } catch (const std::exception& e) {
        throw std::runtime_error("Workspace XML Error (" + ctx + "): Invalid int for '" + field + "' (" + e.what() + ")");
    }
    if (idx != val.size()) {
        throw std::runtime_error("Workspace XML Error (" + ctx + "): Trailing characters in '" + field + "'");
    }
    return parsed;
}

double TuiWorkspaceStore::parseStrictDouble(const std::string& val, const std::string& field, const std::string& ctx) {
    size_t idx = 0;
    double parsed = 0.0;
    try {
        parsed = std::stod(val, &idx);
    } catch (const std::exception& e) {
        throw std::runtime_error("Workspace XML Error (" + ctx + "): Invalid double for '" + field + "' (" + e.what() + ")");
    }
    if (idx != val.size()) {
        throw std::runtime_error("Workspace XML Error (" + ctx + "): Trailing characters in '" + field + "'");
    }
    return parsed;
}

bool TuiWorkspaceStore::parseStrictBool(const std::string& val, const std::string& field, const std::string& ctx) {
    if (val == "true") return true;
    if (val == "false") return false;
    throw std::runtime_error("Workspace XML Error (" + ctx + "): Expected 'true' or 'false' for '" + field + "'");
}

void TuiWorkspaceStore::saveMacros(const std::string& xml_path, const std::vector<TuiMacro>& macros) {
    if (xml_path.empty()) throw std::runtime_error("Macro Save Error: File path must not be empty");
    std::ofstream out(xml_path, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) throw std::runtime_error("Macro Save Error: Could not open file: " + xml_path);
    out << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<quanta_macros version=\"" << QUANTA_VERSION << "\">\n";
    writeMacroElements(out, macros, "  ");
    out << "</quanta_macros>\n";
    if (!out.good()) throw std::runtime_error("Macro Save Error: Failed writing to file: " + xml_path);
}

std::vector<TuiMacro> TuiWorkspaceStore::loadMacros(const std::string& xml_path) {
    XmlNode root = XmlParser::parseFile(xml_path);
    if (root.tag != "quanta_macros") {
        throw std::runtime_error("Macro XML Error (" + xml_path + "): Expected root <quanta_macros>");
    }
    std::vector<TuiMacro> macros;
    std::set<std::string> seen;
    for (const XmlNode* mnode : root.findChildren("macro")) {
        TuiMacro m;
        m.name = mnode->getAttribute("name");
        std::string ctx = xml_path + " macro=" + m.name;
        if (m.name.empty() || !seen.insert(m.name).second) {
            throw std::runtime_error("Macro XML Error (" + xml_path + "): Empty or duplicate macro name '" + m.name + "'");
        }
        m.playback_count = parseStrictInt(mnode->getAttribute("playback_count"), "playback_count", ctx);
        m.description = mnode->getChildText("description");
        m.created_at = mnode->getChildText("created_at");
        const XmlNode* steps_node = mnode->findChild("steps");
        if (steps_node == nullptr) throw std::runtime_error("Macro XML Error (" + ctx + "): Missing <steps>");
        for (const XmlNode* snode : steps_node->findChildren("step")) {
            TuiMacroStep st{snode->getAttribute("kind"), snode->text};
            if ((st.kind != "key" && st.kind != "cmd") || st.value.empty()) {
                throw std::runtime_error("Macro XML Error (" + ctx + "): Invalid macro step");
            }
            m.steps.push_back(st);
        }
        macros.push_back(m);
    }
    return macros;
}

void TuiWorkspaceStore::saveProject(const std::string& xml_path, const TuiProject& project) {
    if (xml_path.empty() || project.name.empty() || project.project_id.empty()) {
        throw std::runtime_error("Project Save Error: path, project_id, and name must not be empty");
    }
    std::ofstream out(xml_path, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) throw std::runtime_error("Project Save Error: Could not open file: " + xml_path);

    std::string saved_ts = project.saved_at.empty() ? currentIsoTimestamp() : project.saved_at;
    out << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        << "<quanta_project version=\"" << QUANTA_VERSION << "\" id=\"" << XmlRuleLoader::escapeXml(project.project_id) << "\">\n"
        << "  <metadata>\n"
        << "    <name>" << XmlRuleLoader::escapeXml(project.name) << "</name>\n"
        << "    <description>" << XmlRuleLoader::escapeXml(project.description) << "</description>\n"
        << "    <owner>" << XmlRuleLoader::escapeXml(project.owner) << "</owner>\n"
        << "    <rules_dir>" << XmlRuleLoader::escapeXml(project.rules_dir) << "</rules_dir>\n"
        << "    <saved_at>" << XmlRuleLoader::escapeXml(saved_ts) << "</saved_at>\n"
        << "  </metadata>\n";
    writeProcessesSection(out, project.processes);
    writeScoringAndRulesSection(out, project);
    out << "  <macros>\n";
    writeMacroElements(out, project.macros, "    ");
    out << "  </macros>\n";
    writeAnnotationsSection(out, project.annotations);
    out << "</quanta_project>\n";
    if (!out.good()) throw std::runtime_error("Project Save Error: Write failed for file: " + xml_path);
}

void TuiWorkspaceStore::loadProjectSections(const XmlNode& root, const std::string& xml_path, TuiProject& proj) {
    if (const XmlNode* procs_node = root.findChild("processes")) {
        for (const XmlNode* pnode : procs_node->findChildren("process")) {
            AutonomousProcess p;
            p.process_id = pnode->getAttribute("id");
            std::string ctx = xml_path + " process=" + p.process_id;
            p.provider_name = pnode->getAttribute("provider");
            p.scenario_tag = pnode->getAttribute("scenario");
            p.state = parseProcessState(pnode->getAttribute("state"));
            p.rule_scope = parseRuleScope(pnode->getAttribute("scope"));
            p.auto_revise = parseStrictBool(pnode->getAttribute("auto_revise"), "auto_revise", ctx);
            p.quarantine_threshold = parseStrictInt(pnode->getAttribute("quarantine_threshold"), "quarantine_threshold", ctx);
            p.ticks_executed = parseStrictInt(pnode->getAttribute("ticks"), "ticks", ctx);
            p.last_pre_risk = parseStrictInt(pnode->getAttribute("last_pre_risk"), "last_pre_risk", ctx);
            p.last_post_risk = parseStrictInt(pnode->getAttribute("last_post_risk"), "last_post_risk", ctx);
            p.total_findings = parseStrictInt(pnode->getAttribute("total_findings"), "total_findings", ctx);
            p.total_revisions = parseStrictInt(pnode->getAttribute("total_revisions"), "total_revisions", ctx);
            p.total_alerts = parseStrictInt(pnode->getAttribute("total_alerts"), "total_alerts", ctx);
            p.name = pnode->getChildText("name");
            p.last_revised_excerpt = pnode->getChildText("last_revised_excerpt");
            p.last_alert_summary = pnode->getChildText("last_alert_summary");
            proj.processes.push_back(p);
        }
    }
    if (const XmlNode* dis_node = root.findChild("disabled_rules")) {
        for (const XmlNode* rnode : dis_node->findChildren("rule")) {
            std::string group = rnode->getAttribute("group");
            std::string id = rnode->getAttribute("id");
            if (group == "detection") proj.disabled_detection_rules.push_back(id);
            else if (group == "revision") proj.disabled_revision_rules.push_back(id);
            else if (group == "alert") proj.disabled_alert_rules.push_back(id);
            else throw std::runtime_error("Project XML Error (" + xml_path + "): Unknown group '" + group + "'");
        }
    }
}

void TuiWorkspaceStore::loadProjectExtras(const XmlNode& root, const std::string& xml_path, TuiProject& proj) {
    if (const XmlNode* sr_node = root.findChild("scoring_rules")) {
        for (const XmlNode* snode : sr_node->findChildren("scoring_rule")) {
            ScoringRule sr;
            sr.id = snode->getAttribute("id");
            std::string ctx = xml_path + " scoring_rule=" + sr.id;
            sr.target_category = snode->getAttribute("target_category");
            sr.target_rule_id = snode->getAttribute("target_rule_id");
            sr.weight = parseStrictDouble(snode->getAttribute("weight"), "weight", ctx);
            sr.bonus_points = parseStrictInt(snode->getAttribute("bonus_points"), "bonus_points", ctx);
            sr.min_severity = parseStrictInt(snode->getAttribute("min_severity"), "min_severity", ctx);
            sr.enabled = parseStrictBool(snode->getAttribute("enabled"), "enabled", ctx);
            sr.name = snode->getChildText("name");
            sr.owner = snode->getChildText("owner");
            sr.rationale = snode->getChildText("rationale");
            sr.source_xml = xml_path;
            proj.scoring_rules.push_back(sr);
        }
    }
    if (const XmlNode* macros_node = root.findChild("macros")) {
        for (const XmlNode* mnode : macros_node->findChildren("macro")) {
            TuiMacro m;
            m.name = mnode->getAttribute("name");
            m.playback_count = parseStrictInt(mnode->getAttribute("playback_count"), "playback_count", xml_path);
            m.description = mnode->getChildText("description");
            m.created_at = mnode->getChildText("created_at");
            if (const XmlNode* steps_node = mnode->findChild("steps")) {
                for (const XmlNode* stnode : steps_node->findChildren("step")) {
                    m.steps.push_back({stnode->getAttribute("kind"), stnode->text});
                }
            }
            proj.macros.push_back(m);
        }
    }
    if (const XmlNode* ann_node = root.findChild("annotations")) {
        for (const XmlNode* anode : ann_node->findChildren("annotation")) {
            proj.annotations.push_back({
                anode->getAttribute("id"), anode->getAttribute("target"),
                anode->getAttribute("author"), anode->getAttribute("tag"),
                anode->getAttribute("timestamp"), anode->text});
        }
    }
}

TuiProject TuiWorkspaceStore::loadProject(const std::string& xml_path) {
    XmlNode root = XmlParser::parseFile(xml_path);
    if (root.tag != "quanta_project") {
        throw std::runtime_error("Project XML Error (" + xml_path + "): Expected root <quanta_project>");
    }
    const XmlNode* meta = root.findChild("metadata");
    if (meta == nullptr) throw std::runtime_error("Project XML Error (" + xml_path + "): Missing <metadata>");

    TuiProject proj;
    proj.project_id = root.getAttribute("id");
    proj.file_path = xml_path;
    proj.name = meta->getChildText("name");
    proj.description = meta->getChildText("description");
    proj.owner = meta->getChildText("owner");
    proj.rules_dir = meta->getChildText("rules_dir");
    proj.saved_at = meta->getChildText("saved_at");

    loadProjectSections(root, xml_path, proj);
    loadProjectExtras(root, xml_path, proj);
    return proj;
}

} // namespace quanta
