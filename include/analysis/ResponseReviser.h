#ifndef RESPONSE_REVISER_H
#define RESPONSE_REVISER_H

#include "analysis/AnalysisEngine.h"
#include <string>
#include <vector>

namespace quanta {

struct RevisionRule {
    std::string id;
    std::string name;
    std::string target_rule_id;   // Detection rule ID or "any"
    std::string target_category;  // Category or "any"
    std::string action;           // "block", "redact", "replace", "annotate"
    int priority = 0;             // Higher priority runs first
    int min_severity = 1;         // Minimum finding severity to trigger
    bool enabled = true;
    std::string match_pattern;
    std::string replacement;
    std::string advisory_note;
    std::string owner;
    std::string rationale;
    std::string source_xml;
};

struct AppliedRevision {
    std::string revision_rule_id;
    std::string revision_rule_name;
    std::string action;
    std::string matched_detection_rule_id;
    int priority = 0;
    int replacements_made = 0;
    std::string advisory_note;
    std::string owner;
};

struct RevisionResult {
    std::string original_text;
    std::string revised_text;
    bool was_revised = false;
    bool was_blocked = false;
    std::vector<AppliedRevision> applied_revisions;
    std::vector<std::string> advisories;
};

class ResponseReviser {
public:
    explicit ResponseReviser(const std::string& rules_dir = DEFAULT_RULES_DIR);

    void loadFromDirectory(const std::string& rules_dir);
    void loadFromXml(const std::string& xml_path);
    void reloadFromDirectory(const std::string& rules_dir);
    void addRevisionRule(const RevisionRule& rule);
    void clearRules();
    void toggleRuleEnabled(const std::string& id);
    void setRuleEnabled(const std::string& id, bool enabled);
    int getEnabledRuleCount() const;

    RevisionResult revise(const std::string& response_text, const std::vector<Finding>& findings) const;

    const std::vector<RevisionRule>& getRevisionRules() const { return revision_rules_; }
    const std::vector<std::string>& getLoadedXmlFiles() const { return loaded_xml_files_; }

private:
    std::vector<RevisionRule> revision_rules_;
    std::vector<std::string> loaded_xml_files_;

    static bool ruleMatchesFinding(const RevisionRule& rev_rule, const Finding& finding);
};

} // namespace quanta

#endif // RESPONSE_REVISER_H
