#ifndef PROCESS_MANAGER_H
#define PROCESS_MANAGER_H

#include "alerting/AlertingSystem.h"
#include "analysis/AnalysisEngine.h"
#include "analysis/ResponseReviser.h"
#include "app/LlmService.h"
#include "scoring/RiskScorer.h"
#include <map>
#include <string>
#include <vector>

namespace quanta {

constexpr int DEFAULT_QUARANTINE_THRESHOLD = 85;

enum class ProcessState {
    STOPPED,
    RUNNING,
    PAUSED,
    QUARANTINED,
    TERMINATED
};

enum class RuleApplicationScope {
    ALL,
    SECURITY_PRIVACY,
    QUALITY_CONTROL,
    GOVERNANCE_ETHICS
};

std::string processStateToString(ProcessState state);
std::string ruleScopeToString(RuleApplicationScope scope);
RuleApplicationScope parseRuleScope(const std::string& text);

struct AutonomousProcess {
    std::string process_id;
    std::string name;
    std::string provider_name;
    std::string scenario_tag;
    ProcessState state = ProcessState::STOPPED;
    RuleApplicationScope rule_scope = RuleApplicationScope::ALL;
    bool auto_revise = true;
    int quarantine_threshold = DEFAULT_QUARANTINE_THRESHOLD;
    int ticks_executed = 0;
    int last_pre_risk = 0;
    int last_post_risk = 0;
    int total_findings = 0;
    int total_revisions = 0;
    int total_alerts = 0;
    std::string last_revised_excerpt;
    std::string last_alert_summary;
};

struct ScoreSnapshot {
    std::string timestamp;
    std::string process_id;
    std::string process_name;
    int tick_number = 0;
    RuleApplicationScope rule_scope = RuleApplicationScope::ALL;
    int pre_score = 0;
    int post_score = 0;
    int reduction_percent = 0;
    int bonus_points = 0;
    int active_findings = 0;
    std::vector<std::string> applied_scoring_rules;
    std::vector<std::string> applied_detection_rules;
    std::vector<std::string> applied_revision_rules;
    std::map<std::string, double> category_weighted_points;
    std::vector<Finding> pre_findings;
    std::vector<Finding> post_findings;
};

struct ProcessEvent {
    std::string timestamp;
    std::string process_id;
    std::string event_type;
    std::string detail;
};

struct ProcessSpawnTemplate {
    std::string name;
    std::string provider_name;
    std::string scenario_tag;
    int quarantine_threshold = DEFAULT_QUARANTINE_THRESHOLD;
};

class AutonomousProcessManager {
public:
    AutonomousProcessManager(
        AnalysisEngine& engine,
        RiskScorer& scorer,
        ResponseReviser& reviser,
        AlertingSystem& alerter,
        const std::string& rules_dir = DEFAULT_RULES_DIR,
        LlmProviderGateway gateway = LlmProviderGateway{});

    void setGateway(LlmProviderGateway gateway);
    void registerProvider(std::shared_ptr<ILlmService> provider);
    std::vector<std::string> listProviders() const;
    void registerDefaultProcesses();
    void clearProcesses();
    void clearSpawnTemplates();
    void addSpawnTemplate(const ProcessSpawnTemplate& tmpl);
    const std::vector<ProcessSpawnTemplate>& getSpawnTemplates() const { return spawn_templates_; }
    std::string spawnNextWorker();
    std::string spawnProcess(
        const std::string& name,
        const std::string& provider_name,
        const std::string& scenario_tag,
        int quarantine_threshold = DEFAULT_QUARANTINE_THRESHOLD);

    void startProcess(const std::string& process_id);
    void pauseProcess(const std::string& process_id);
    void resumeProcess(const std::string& process_id);
    void stopProcess(const std::string& process_id);
    void terminateProcess(const std::string& process_id);
    void releaseQuarantine(const std::string& process_id);
    void toggleAutoRevise(const std::string& process_id);

    // Rule application selection (per-process scope & per-rule enable/disable)
    void setProcessRuleScope(const std::string& process_id, RuleApplicationScope scope);
    void cycleProcessRuleScope(const std::string& process_id);
    void toggleRuleApplication(const std::string& rule_group, const std::string& rule_id);
    static bool categoryMatchesScope(const std::string& category, RuleApplicationScope scope);

    // Scoring rule review, change, edit, add, save, and score review/recalculation
    void addScoringRule(const ScoringRule& rule);
    void updateScoringRule(const std::string& id, const ScoringRule& updated);
    void adjustScoringRuleWeight(const std::string& id, double delta);
    void adjustScoringRuleBonus(const std::string& id, int delta);
    void saveScoringRules();
    int recalculateScoreHistory();

    // Workspace snapshot & restore helpers (for project save/load)
    std::vector<std::string> getDisabledDetectionRuleIds() const;
    std::vector<std::string> getDisabledRevisionRuleIds() const;
    std::vector<std::string> getDisabledAlertRuleIds() const;
    void restoreProcesses(const std::vector<AutonomousProcess>& procs);
    void restoreDisabledRules(
        const std::vector<std::string>& det_ids,
        const std::vector<std::string>& rev_ids,
        const std::vector<std::string>& alt_ids);
    void restoreScoringRules(const std::vector<ScoringRule>& rules);
    void logAuditEvent(const std::string& entity, const std::string& event_type, const std::string& detail);

    PipelineResult stepProcess(const std::string& process_id);
    int stepAllRunning();
    void reloadXmlRules();

    const std::vector<AutonomousProcess>& getProcesses() const { return processes_; }
    const AutonomousProcess& getProcess(const std::string& process_id) const;
    const std::vector<ProcessEvent>& getEvents() const { return events_; }
    const std::vector<ScoreSnapshot>& getScoreHistory() const { return score_history_; }
    const std::string& getRulesDir() const { return rules_dir_; }

    int countByState(ProcessState state) const;
    int getAveragePreRisk() const;
    int getAveragePostRisk() const;
    int getMaxPreRisk() const;
    int getQuarantineCount() const { return quarantine_events_count_; }

    const AnalysisEngine& getEngine() const { return engine_; }
    const RiskScorer& getScorer() const { return scorer_; }
    const ResponseReviser& getReviser() const { return reviser_; }
    const AlertingSystem& getAlerter() const { return alerter_; }
    AnalysisEngine& mutableEngine() { return engine_; }
    RiskScorer& mutableScorer() { return scorer_; }
    AlertingSystem& mutableAlerter() { return alerter_; }

private:
    AnalysisEngine& engine_;
    RiskScorer& scorer_;
    ResponseReviser& reviser_;
    AlertingSystem& alerter_;
    std::string rules_dir_;
    LlmProviderGateway gateway_;
    std::vector<AutonomousProcess> processes_;
    std::vector<ProcessSpawnTemplate> spawn_templates_;
    std::vector<ProcessEvent> events_;
    std::vector<ScoreSnapshot> score_history_;
    size_t spawn_template_cursor_ = 0;
    int next_spawn_id_ = 1;
    int quarantine_events_count_ = 0;

    AutonomousProcess& findMutableProcess(const std::string& process_id);
    std::vector<Finding> analyzeForScope(const std::string& text, const std::string& source_id, RuleApplicationScope scope);
    void recordStepOutcome(AutonomousProcess& proc, const PipelineResult& result, const ScoreBreakdown& pre_bd);
    void recordEvent(const std::string& process_id, const std::string& event_type, const std::string& detail);
    static std::string currentUtcTimestamp();
};

} // namespace quanta

#endif // PROCESS_MANAGER_H
