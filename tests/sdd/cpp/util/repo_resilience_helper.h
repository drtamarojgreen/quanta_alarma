#ifndef SORREL_SDD_UTIL_REPO_RESILIENCE_HELPER_H
#define SORREL_SDD_UTIL_REPO_RESILIENCE_HELPER_H

#include "alerting/AlertingSystem.h"
#include "analysis/AnalysisEngine.h"
#include "analysis/ResponseReviser.h"
#include "analysis/XmlParser.h"
#include "analysis/XmlRuleLoader.h"
#include "app/ConfigManager.h"
#include "app/ProcessManager.h"
#include "app/Reporter.h"
#include "app/TerminalTui.h"
#include "cpp/util/repo_quality_auditor.h"
#include "scoring/RiskScorer.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <exception>
#include <string>
#include <vector>

namespace Sorrel::Sdd::Util {

struct ResilienceDeterminismResult {
    int error_resilience_score = 0;
    int determinism_perf_score = 0;
    std::vector<QualityDeduction> deductions;
};

inline ResilienceDeterminismResult evaluateResilienceAndDeterminism(
    const std::string& rules_dir_path,
    double latency_budget_ms,
    int bench_iters,
    int large_bytes,
    const std::string& sample,
    const std::string& missing_dir,
    const std::string& dup_rule_id,
    const std::string& stopped_proc_id) {
    ResilienceDeterminismResult out;
    int resilience_passed = 0;
    const int resilience_total = 10;

    auto expectThrows = [&](auto fn, const std::string& label) {
        try {
            fn();
            out.deductions.push_back({"error_resilience", 10, label, "Expected exception propagation but call succeeded silently"});
        } catch (const std::exception&) {
            resilience_passed++;
        }
    };

    expectThrows([]() { quanta::XmlParser::parseString("<a><b></a>", "sdd_bad.xml"); }, "XmlParser mismatched tag");
    expectThrows([]() { quanta::XmlParser::parseString("<r>&bogus_entity;</r>", "sdd_ent.xml"); }, "XmlParser unknown entity");
    expectThrows([&]() { quanta::XmlRuleLoader::loadDirectory(missing_dir); }, "XmlRuleLoader missing dir");

    quanta::RiskScorer scorer(rules_dir_path);
    expectThrows([&]() {
        quanta::ScoringRule bad{"SCR_BAD", "Bad", "safety", "any", 9.9, 0, 1, true, "qa", "test", ""};
        scorer.addScoringRule(bad);
    }, "RiskScorer weight out of bounds");
    expectThrows([&]() {
        quanta::ScoringRule dup = scorer.getScoringRule(dup_rule_id);
        scorer.addScoringRule(dup);
    }, "RiskScorer duplicate id");

    quanta::AnalysisEngine engine(rules_dir_path);
    quanta::ResponseReviser reviser(rules_dir_path);
    quanta::AlertingSystem alerter(rules_dir_path);
    quanta::AutonomousProcessManager manager(engine, scorer, reviser, alerter, rules_dir_path);
    expectThrows([&]() { manager.pauseProcess(stopped_proc_id); }, "ProcessManager pause stopped process");

    quanta::TerminalTui tui(manager, false);
    quanta::TuiActionResult bad_cmd = tui.executeCommand("unknown-command-xyz foo=bar");
    if (!bad_cmd.action_succeeded && !bad_cmd.status_message.empty()) {
        resilience_passed++;
    } else {
        out.deductions.push_back({"error_resilience", 10, "TerminalTui::executeCommand", "Failed to report error on unknown command"});
    }

    std::string adv = "quote\" slash\\ nl\n tab\t ctrl\x01 xml<&>'";
    std::string j_esc = quanta::Reporter::escapeJSON(adv);
    std::string c_esc = quanta::Reporter::escapeCSV(adv);
    std::string x_esc = quanta::XmlRuleLoader::escapeXml(adv);
    if (j_esc.find("\\\"") != std::string::npos && j_esc.find("\\\\") != std::string::npos &&
        j_esc.find("\\n") != std::string::npos && j_esc.find("\\u0001") != std::string::npos &&
        c_esc.find("\"\"") != std::string::npos &&
        x_esc.find("&lt;&amp;&gt;&apos;") != std::string::npos) {
        resilience_passed++;
    } else {
        out.deductions.push_back({"error_resilience", 10, "Reporter/XmlRuleLoader", "Adversarial character escaping incomplete"});
    }

    std::string large_benign(static_cast<size_t>(large_bytes), 'a');
    auto f_empty = engine.analyze("", "empty");
    auto f_large = engine.analyze(large_benign, "large");
    if (f_empty.empty() && f_large.empty()) {
        resilience_passed++;
    } else {
        out.deductions.push_back({"error_resilience", 10, "AnalysisEngine", "False positive or failure on empty/large benign payload"});
    }

    quanta::TuiActionResult bad_quote = tui.executeCommand("annotate text=\"unterminated");
    if (!bad_quote.action_succeeded) {
        resilience_passed++;
    } else {
        out.deductions.push_back({"error_resilience", 10, "TerminalTui::tokenizeCommand", "Accepted unterminated quoted string"});
    }

    int resilience_score = static_cast<int>(
        std::round((static_cast<double>(resilience_passed) / static_cast<double>(resilience_total)) * 100.0));

    int det_score = 100;
    quanta::RuleBundle b1 = quanta::XmlRuleLoader::loadDirectory(rules_dir_path);
    quanta::RuleBundle b2 = quanta::XmlRuleLoader::loadDirectory(rules_dir_path);
    if (b1.checksum != b2.checksum) {
        det_score -= 35;
        out.deductions.push_back({"determinism_perf", 35, "XmlRuleLoader", "Non-deterministic XML bundle checksum"});
    }

    quanta::ConfigManager cm1;
    quanta::ConfigManager cm2;
    if (cm1.getConfig().checksum != cm2.getConfig().checksum) {
        det_score -= 25;
        out.deductions.push_back({"determinism_perf", 25, "ConfigManager", "Non-deterministic config checksum"});
    }

    auto run1 = engine.analyze(sample, "det");
    auto run2 = engine.analyze(sample, "det");
    if (run1.size() != run2.size() || scorer.calculateRisk(run1) != scorer.calculateRisk(run2)) {
        det_score -= 25;
        out.deductions.push_back({"determinism_perf", 25, "AnalysisEngine/RiskScorer", "Non-deterministic analysis or risk score"});
    }

    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < bench_iters; ++i) {
        auto fs_iter = engine.analyze(sample, "bench");
        (void)scorer.calculateRisk(fs_iter);
        (void)reviser.revise(sample, fs_iter);
    }
    auto t1 = std::chrono::steady_clock::now();
    double elapsed_ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
    if (elapsed_ms > latency_budget_ms) {
        det_score -= 15;
        out.deductions.push_back({"determinism_perf", 15, "Pipeline", "Benchmark scan latency exceeded budget"});
    }

    out.error_resilience_score = std::max(0, resilience_score);
    out.determinism_perf_score = std::max(0, det_score);
    return out;
}

} // namespace Sorrel::Sdd::Util

#endif // SORREL_SDD_UTIL_REPO_RESILIENCE_HELPER_H
