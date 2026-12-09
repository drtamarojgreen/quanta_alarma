#include "cpp/util/repo_quality_auditor.h"
#include "cpp/util/repo_resilience_helper.h"
#include "cpp/util/sdd_card.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

SDD_CARD(repo_honest_overall_scorecard) {
    const std::string rules_dir = ctx.repoPath(ctx.given("RulesDir"));
    const double latency_budget_ms = ctx.givenDouble("ScanLatencyBudgetMs");
    const int bench_iters = ctx.givenInt("BenchmarkIterations");
    const int large_bytes = ctx.givenInt("LargePayloadBytes");
    const std::string sample = ctx.given("DeterminismSample");
    const std::string missing_dir = ctx.given("MissingDirProbe");
    const std::string dup_rule_id = ctx.given("DuplicateRuleId");
    const std::string stopped_proc_id = ctx.given("StoppedProcId");

    const double w_struct = ctx.givenDouble("WeightStructuralSafety");
    const double w_hc = ctx.givenDouble("WeightHardcodedValues");
    const double w_maint = ctx.givenDouble("WeightMaintainability");
    const double w_res = ctx.givenDouble("WeightErrorResilience");
    const double w_test = ctx.givenDouble("WeightTestRigor");
    const double w_doc = ctx.givenDouble("WeightDocHygiene");
    const double w_det = ctx.givenDouble("WeightDeterminismPerf");

    using namespace Sorrel::Sdd::Util;

    RepoCodeQualityReport code_rep = RepoQualityAuditor::auditProductionCode(ctx.repoRoot());
    RepoDocsAndHygieneReport doc_rep = RepoQualityAuditor::auditDocsAndHygiene(ctx.repoRoot());
    RepoTestRigorReport test_rep = RepoQualityAuditor::auditTestRigor(ctx.repoRoot());
    RepoHardcodedValuesReport hc_rep = RepoQualityAuditor::auditHardcodedValues(ctx.repoRoot());
    ResilienceDeterminismResult res_rep = evaluateResilienceAndDeterminism(
        rules_dir, latency_budget_ms, bench_iters, large_bytes,
        sample, missing_dir, dup_rule_id, stopped_proc_id);

    size_t total_deductions = code_rep.deductions.size() +
                              doc_rep.deductions.size() +
                              test_rep.deductions.size() +
                              hc_rep.deductions.size() +
                              res_rep.deductions.size();

    double weighted =
        w_struct * code_rep.structural_safety_score +
        w_hc * hc_rep.hardcoded_values_score +
        w_maint * code_rep.maintainability_score +
        w_res * res_rep.error_resilience_score +
        w_test * test_rep.test_rigor_score +
        w_doc * doc_rep.doc_hygiene_score +
        w_det * res_rep.determinism_perf_score;

    int overall_score = std::max(0, std::min(100, static_cast<int>(std::round(weighted))));

    ctx.actual("TotalQualityDeductionsCount", total_deductions);
    ctx.actual("OverallQualityScore", overall_score);
    ctx.actual("OverallQualityGrade", RepoQualityAuditor::scoreToGrade(overall_score));
}
