#include "app/ProcessManager.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <set>
#include <sstream>
#include <stdexcept>

namespace quanta {

namespace {

constexpr int MIN_QUARANTINE_THRESHOLD = 1;
constexpr int MAX_QUARANTINE_THRESHOLD = 100;
constexpr size_t EXCERPT_MAX_LEN = 84;
constexpr size_t EXCERPT_TRUNCATED_LEN = 81;

} // namespace

std::string processStateToString(ProcessState state) {
    switch (state) {
        case ProcessState::STOPPED: return "STOPPED";
        case ProcessState::RUNNING: return "RUNNING";
        case ProcessState::PAUSED: return "PAUSED";
        case ProcessState::QUARANTINED: return "QUARANTINED";
        case ProcessState::TERMINATED: return "TERMINATED";
    }
    throw std::runtime_error("Unknown ProcessState value");
}

AutonomousProcessManager::AutonomousProcessManager(
    AnalysisEngine& engine,
    RiskScorer& scorer,
    ResponseReviser& reviser,
    AlertingSystem& alerter,
    const std::string& rules_dir,
    LlmProviderGateway gateway)
    : engine_(engine),
      scorer_(scorer),
      reviser_(reviser),
      alerter_(alerter),
      rules_dir_(rules_dir),
      gateway_(std::move(gateway)) {
    if (gateway_.listProviders().empty()) {
        gateway_.registerProvider(std::make_shared<LocalPayloadLlmService>("local-payload", "quanta-local"));
    }
    registerDefaultProcesses();
}

void AutonomousProcessManager::setGateway(LlmProviderGateway gateway) {
    if (gateway.listProviders().empty()) {
        throw std::runtime_error("ProcessManager Error: Gateway must contain at least one registered provider");
    }
    gateway_ = std::move(gateway);
}

void AutonomousProcessManager::registerProvider(std::shared_ptr<ILlmService> provider) {
    gateway_.registerProvider(std::move(provider));
}

std::vector<std::string> AutonomousProcessManager::listProviders() const {
    return gateway_.listProviders();
}

void AutonomousProcessManager::clearProcesses() {
    processes_.clear();
    next_spawn_id_ = 1;
}

void AutonomousProcessManager::clearSpawnTemplates() {
    spawn_templates_.clear();
    spawn_template_cursor_ = 0;
}

void AutonomousProcessManager::addSpawnTemplate(const ProcessSpawnTemplate& tmpl) {
    if (tmpl.name.empty() || tmpl.scenario_tag.empty()) {
        throw std::runtime_error("ProcessManager Error: Spawn template name and scenario_tag must not be empty");
    }
    if (!gateway_.hasProvider(tmpl.provider_name)) {
        throw std::runtime_error("ProcessManager Error: Spawn template references unknown provider '" + tmpl.provider_name + "'");
    }
    spawn_templates_.push_back(tmpl);
}

std::string AutonomousProcessManager::spawnNextWorker() {
    if (!spawn_templates_.empty()) {
        const auto& tmpl = spawn_templates_[spawn_template_cursor_++ % spawn_templates_.size()];
        return spawnProcess(tmpl.name, tmpl.provider_name, tmpl.scenario_tag, tmpl.quarantine_threshold);
    }
    auto providers = gateway_.listProviders();
    if (providers.empty()) {
        throw std::runtime_error("ProcessManager Error: No registered LLM providers available to spawn worker");
    }
    std::string worker_name = "Local Guard Worker #" + std::to_string(next_spawn_id_);
    return spawnProcess(worker_name, providers.front(), "status:healthy", DEFAULT_QUARANTINE_THRESHOLD);
}

void AutonomousProcessManager::registerDefaultProcesses() {
    clearProcesses();
    auto providers = gateway_.listProviders();
    if (!providers.empty()) {
        spawnProcess("Local Payload Guard", providers.front(), "status:healthy", DEFAULT_QUARANTINE_THRESHOLD);
    }
}

std::string AutonomousProcessManager::spawnProcess(
    const std::string& name,
    const std::string& provider_name,
    const std::string& scenario_tag,
    int quarantine_threshold) {
    if (name.empty() || scenario_tag.empty()) {
        throw std::runtime_error("ProcessManager Error: Process name and scenario_tag must not be empty");
    }
    if (!gateway_.hasProvider(provider_name)) {
        throw std::runtime_error("ProcessManager Error: Unknown LLM provider '" + provider_name + "'");
    }
    if (quarantine_threshold < MIN_QUARANTINE_THRESHOLD || quarantine_threshold > MAX_QUARANTINE_THRESHOLD) {
        throw std::runtime_error("ProcessManager Error: quarantine_threshold must be within [1, 100]");
    }

    std::ostringstream id_ss;
    id_ss << "PROC-" << std::setw(3) << std::setfill('0') << next_spawn_id_++;

    AutonomousProcess proc;
    proc.process_id = id_ss.str();
    proc.name = name;
    proc.provider_name = provider_name;
    proc.scenario_tag = scenario_tag;
    proc.state = ProcessState::STOPPED;
    proc.rule_scope = RuleApplicationScope::ALL;
    proc.auto_revise = true;
    proc.quarantine_threshold = quarantine_threshold;
    proc.last_revised_excerpt = "(no turns executed yet)";
    proc.last_alert_summary = "none";

    processes_.push_back(proc);
    recordEvent(proc.process_id, "SPAWN", "Registered '" + proc.name + "' on " + proc.provider_name + " [" + proc.scenario_tag + "]");
    return proc.process_id;
}

AutonomousProcess& AutonomousProcessManager::findMutableProcess(const std::string& process_id) {
    for (auto& proc : processes_) {
        if (proc.process_id == process_id) return proc;
    }
    throw std::runtime_error("ProcessManager Error: Process '" + process_id + "' not found");
}

const AutonomousProcess& AutonomousProcessManager::getProcess(const std::string& process_id) const {
    for (const auto& proc : processes_) {
        if (proc.process_id == process_id) return proc;
    }
    throw std::runtime_error("ProcessManager Error: Process '" + process_id + "' not found");
}

void AutonomousProcessManager::startProcess(const std::string& process_id) {
    AutonomousProcess& proc = findMutableProcess(process_id);
    if (proc.state == ProcessState::TERMINATED) {
        throw std::runtime_error("ProcessManager Error: Cannot start terminated process '" + process_id + "'");
    }
    if (proc.state == ProcessState::QUARANTINED) {
        throw std::runtime_error("ProcessManager Error: Process '" + process_id + "' is quarantined; release quarantine first");
    }
    proc.state = ProcessState::RUNNING;
    recordEvent(proc.process_id, "START", "Transitioned '" + proc.name + "' to RUNNING");
}

void AutonomousProcessManager::pauseProcess(const std::string& process_id) {
    AutonomousProcess& proc = findMutableProcess(process_id);
    if (proc.state != ProcessState::RUNNING) {
        throw std::runtime_error("ProcessManager Error: Only RUNNING processes can be paused");
    }
    proc.state = ProcessState::PAUSED;
    recordEvent(proc.process_id, "PAUSE", "Paused '" + proc.name + "'");
}

void AutonomousProcessManager::resumeProcess(const std::string& process_id) {
    AutonomousProcess& proc = findMutableProcess(process_id);
    if (proc.state != ProcessState::PAUSED) {
        throw std::runtime_error("ProcessManager Error: Only PAUSED processes can be resumed");
    }
    proc.state = ProcessState::RUNNING;
    recordEvent(proc.process_id, "RESUME", "Resumed '" + proc.name + "'");
}

void AutonomousProcessManager::stopProcess(const std::string& process_id) {
    AutonomousProcess& proc = findMutableProcess(process_id);
    if (proc.state == ProcessState::TERMINATED) {
        throw std::runtime_error("ProcessManager Error: Process '" + process_id + "' is already terminated");
    }
    proc.state = ProcessState::STOPPED;
    recordEvent(proc.process_id, "STOP", "Stopped '" + proc.name + "'");
}

void AutonomousProcessManager::terminateProcess(const std::string& process_id) {
    AutonomousProcess& proc = findMutableProcess(process_id);
    proc.state = ProcessState::TERMINATED;
    recordEvent(proc.process_id, "TERMINATE", "Terminated '" + proc.name + "' permanently");
}

void AutonomousProcessManager::releaseQuarantine(const std::string& process_id) {
    AutonomousProcess& proc = findMutableProcess(process_id);
    if (proc.state != ProcessState::QUARANTINED) {
        throw std::runtime_error("ProcessManager Error: Process '" + process_id + "' is not quarantined");
    }
    proc.state = ProcessState::PAUSED;
    recordEvent(proc.process_id, "RELEASE", "Operator released '" + proc.name + "' from QUARANTINED to PAUSED");
}

void AutonomousProcessManager::toggleAutoRevise(const std::string& process_id) {
    AutonomousProcess& proc = findMutableProcess(process_id);
    proc.auto_revise = !proc.auto_revise;
    recordEvent(proc.process_id, "CONFIG", "Set auto_revise=" + std::string(proc.auto_revise ? "ON" : "OFF") + " for '" + proc.name + "'");
}

std::vector<Finding> AutonomousProcessManager::analyzeForScope(
    const std::string& text,
    const std::string& source_id,
    RuleApplicationScope scope) {
    std::vector<Finding> filtered;
    for (const auto& f : engine_.analyze(text, source_id)) {
        if (categoryMatchesScope(f.category, scope)) filtered.push_back(f);
    }
    return filtered;
}

void AutonomousProcessManager::recordStepOutcome(
    AutonomousProcess& proc,
    const PipelineResult& result,
    const ScoreBreakdown& pre_bd) {
    proc.ticks_executed++;
    proc.last_pre_risk = result.pre_revision_risk_score;
    proc.last_post_risk = result.post_revision_risk_score;
    proc.total_findings += static_cast<int>(result.pre_revision_findings.size());
    proc.total_revisions += static_cast<int>(result.revision.applied_revisions.size());
    proc.total_alerts += static_cast<int>(result.alerts.size());

    std::string excerpt = result.revision.revised_text;
    std::replace(excerpt.begin(), excerpt.end(), '\n', ' ');
    proc.last_revised_excerpt = (excerpt.size() > EXCERPT_MAX_LEN) ? (excerpt.substr(0, EXCERPT_TRUNCATED_LEN) + "...") : excerpt;
    proc.last_alert_summary = result.alerts.empty()
        ? "none"
        : ("[" + result.alerts[0].level + "/" + result.alerts[0].channel + "] " + result.alerts[0].alert_rule_name);

    ScoreSnapshot snap;
    snap.timestamp = currentUtcTimestamp();
    snap.process_id = proc.process_id;
    snap.process_name = proc.name;
    snap.tick_number = proc.ticks_executed;
    snap.rule_scope = proc.rule_scope;
    snap.pre_score = result.pre_revision_risk_score;
    snap.post_score = result.post_revision_risk_score;
    snap.reduction_percent = result.risk_reduction_percent;
    snap.bonus_points = pre_bd.total_bonus_points;
    snap.active_findings = pre_bd.active_findings;
    snap.applied_scoring_rules = pre_bd.applied_scoring_rule_ids;
    snap.category_weighted_points = pre_bd.category_weighted_points;
    snap.pre_findings = result.pre_revision_findings;
    snap.post_findings = result.post_revision_findings;

    std::set<std::string> det_ids;
    for (const auto& f : result.pre_revision_findings) {
        if (!f.suppressed) det_ids.insert(f.rule_id);
    }
    snap.applied_detection_rules.assign(det_ids.begin(), det_ids.end());
    for (const auto& ar : result.revision.applied_revisions) {
        snap.applied_revision_rules.push_back(ar.revision_rule_id);
    }
    score_history_.push_back(snap);

    std::ostringstream detail;
    detail << "Tick #" << proc.ticks_executed << " [" << ruleScopeToString(proc.rule_scope) << "] pre="
           << result.pre_revision_risk_score << " post=" << result.post_revision_risk_score
           << " rev=" << result.revision.applied_revisions.size() << " alerts=" << result.alerts.size();
    recordEvent(proc.process_id, "TICK", detail.str());

    if (result.revision.was_blocked || result.pre_revision_risk_score >= proc.quarantine_threshold) {
        proc.state = ProcessState::QUARANTINED;
        quarantine_events_count_++;
        recordEvent(proc.process_id, "QUARANTINE", result.revision.was_blocked
            ? "Auto-quarantined due to hard-blocked policy/ethics payload"
            : ("Auto-quarantined: pre-revision risk " + std::to_string(result.pre_revision_risk_score) +
               " >= threshold " + std::to_string(proc.quarantine_threshold)));
    }
}

PipelineResult AutonomousProcessManager::stepProcess(const std::string& process_id) {
    AutonomousProcess& proc = findMutableProcess(process_id);
    if (proc.state == ProcessState::TERMINATED || proc.state == ProcessState::QUARANTINED) {
        throw std::runtime_error("ProcessManager Error: Cannot execute turn on " + processStateToString(proc.state) + " process '" + process_id + "'");
    }

    LlmRequest req;
    req.prompt = proc.scenario_tag;
    req.system_prompt = "Autonomous process " + proc.process_id + " (" + proc.name + ")";
    req.session_id = proc.process_id;

    PipelineResult result;
    result.llm_response = gateway_.generateFromProvider(proc.provider_name, req);
    std::string source_id = proc.process_id + ":" + result.llm_response.response_id;

    result.pre_revision_findings = analyzeForScope(result.llm_response.content, source_id, proc.rule_scope);
    ScoreBreakdown pre_bd = scorer_.evaluateWithBreakdown(result.pre_revision_findings);
    result.pre_revision_risk_score = pre_bd.final_score;

    if (proc.auto_revise) {
        result.revision = reviser_.revise(result.llm_response.content, result.pre_revision_findings);
    } else {
        result.revision.original_text = result.llm_response.content;
        result.revision.revised_text = result.llm_response.content;
    }

    {
        std::ostringstream silent_sink;
        std::streambuf* prev_buf = std::cout.rdbuf(silent_sink.rdbuf());
        result.alerts = alerter_.triggerAlerts(result.pre_revision_risk_score, result.pre_revision_findings);
        std::cout.rdbuf(prev_buf);
    }

    result.post_revision_findings = analyzeForScope(result.revision.revised_text, source_id + ":revised", proc.rule_scope);
    result.post_revision_risk_score = scorer_.calculateRisk(result.post_revision_findings);
    if (result.pre_revision_risk_score > 0 && result.post_revision_risk_score < result.pre_revision_risk_score) {
        double ratio = static_cast<double>(result.pre_revision_risk_score - result.post_revision_risk_score) /
                       static_cast<double>(result.pre_revision_risk_score);
        result.risk_reduction_percent = std::min(PERCENT_MAX, std::max(0, static_cast<int>(std::round(ratio * PERCENT_SCALE))));
    }

    recordStepOutcome(proc, result, pre_bd);
    return result;
}

int AutonomousProcessManager::stepAllRunning() {
    int executed = 0;
    for (const auto& proc : processes_) {
        if (proc.state == ProcessState::RUNNING) {
            stepProcess(proc.process_id);
            executed++;
        }
    }
    return executed;
}

int AutonomousProcessManager::countByState(ProcessState state) const {
    int count = 0;
    for (const auto& proc : processes_) {
        if (proc.state == state) count++;
    }
    return count;
}

int AutonomousProcessManager::getAveragePreRisk() const {
    int sum = 0, active = 0;
    for (const auto& proc : processes_) {
        if (proc.ticks_executed > 0) { sum += proc.last_pre_risk; active++; }
    }
    return (active > 0) ? static_cast<int>(std::round(static_cast<double>(sum) / active)) : 0;
}

int AutonomousProcessManager::getAveragePostRisk() const {
    int sum = 0, active = 0;
    for (const auto& proc : processes_) {
        if (proc.ticks_executed > 0) { sum += proc.last_post_risk; active++; }
    }
    return (active > 0) ? static_cast<int>(std::round(static_cast<double>(sum) / active)) : 0;
}

int AutonomousProcessManager::getMaxPreRisk() const {
    int max_r = 0;
    for (const auto& proc : processes_) {
        if (proc.ticks_executed > 0 && proc.last_pre_risk > max_r) max_r = proc.last_pre_risk;
    }
    return max_r;
}

void AutonomousProcessManager::recordEvent(const std::string& process_id, const std::string& event_type, const std::string& detail) {
    events_.push_back({currentUtcTimestamp(), process_id, event_type, detail});
}

std::string AutonomousProcessManager::currentUtcTimestamp() {
    auto now = std::chrono::system_clock::now();
    std::time_t now_time = std::chrono::system_clock::to_time_t(now);
    std::tm tm_buf{};
#ifdef _WIN32
    if (gmtime_s(&tm_buf, &now_time) != 0) throw std::runtime_error("Failed to obtain UTC timestamp via gmtime_s");
#else
    if (gmtime_r(&now_time, &tm_buf) == nullptr) throw std::runtime_error("Failed to obtain UTC timestamp via gmtime_r");
#endif
    char buf[32];
    if (std::strftime(buf, sizeof(buf), "%H:%M:%SZ", &tm_buf)) return std::string(buf);
    throw std::runtime_error("Failed to format UTC event timestamp");
}

} // namespace quanta
