#include "cpp/util/repo_resilience_helper.h"
#include "cpp/util/sdd_card.h"

SDD_CARD(repo_resilience_and_determinism_audit) {
    const std::string rules_dir = ctx.repoPath(ctx.given("RulesDir"));
    const double latency_budget_ms = ctx.givenDouble("ScanLatencyBudgetMs");
    const int bench_iters = ctx.givenInt("BenchmarkIterations");
    const int large_bytes = ctx.givenInt("LargePayloadBytes");
    const std::string sample = ctx.given("DeterminismSample");
    const std::string missing_dir = ctx.given("MissingDirProbe");
    const std::string dup_rule_id = ctx.given("DuplicateRuleId");
    const std::string stopped_proc_id = ctx.given("StoppedProcId");

    Sorrel::Sdd::Util::ResilienceDeterminismResult res =
        Sorrel::Sdd::Util::evaluateResilienceAndDeterminism(
            rules_dir, latency_budget_ms, bench_iters, large_bytes,
            sample, missing_dir, dup_rule_id, stopped_proc_id);

    ctx.actual("ErrorResilienceScore", res.error_resilience_score);
    ctx.actual("DeterminismPerfScore", res.determinism_perf_score);
    ctx.actual("ResilienceDeductionsCount", res.deductions.size());
}
