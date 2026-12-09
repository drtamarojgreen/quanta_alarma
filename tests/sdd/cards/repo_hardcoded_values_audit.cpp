#include "cpp/util/repo_quality_auditor.h"
#include "cpp/util/sdd_card.h"

SDD_CARD(repo_hardcoded_values_audit) {
    Sorrel::Sdd::Util::RepoHardcodedValuesReport hc_rep =
        Sorrel::Sdd::Util::RepoQualityAuditor::auditHardcodedValues(ctx.repoRoot());

    ctx.actual("MockLeakageViolations", hc_rep.mock_leakage_violations);
    ctx.actual("HardcodedRuleIdViolations", hc_rep.hardcoded_rule_id_violations);
    ctx.actual("HardcodedSecretPathViolations", hc_rep.hardcoded_secret_path_violations);
    ctx.actual("HardcodedPolicyViolations", hc_rep.hardcoded_policy_violations);
    ctx.actual("DefineMacroViolations", hc_rep.define_macro_violations);
    ctx.actual("HardcodedHeuristicViolations", hc_rep.hardcoded_heuristic_violations);
    ctx.actual("DuplicatedConstantViolations", hc_rep.duplicated_constant_violations);
    ctx.actual("MagicNumberViolations", hc_rep.magic_number_violations);
    ctx.actual("AuditorSelfTestPercent", hc_rep.auditor_self_test_percent);
    ctx.actual("HardcodedValuesScore", hc_rep.hardcoded_values_score);
}
