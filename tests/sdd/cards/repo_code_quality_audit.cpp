#include "cpp/util/repo_quality_auditor.h"
#include "cpp/util/sdd_card.h"

SDD_CARD(repo_code_quality_audit) {
    Sorrel::Sdd::Util::RepoCodeQualityReport rep =
        Sorrel::Sdd::Util::RepoQualityAuditor::auditProductionCode(ctx.repoRoot());

    ctx.actual("ProdFilesAudited", rep.source_files_audited + rep.header_files_audited);
    ctx.actual("StructuralSafetyScore", rep.structural_safety_score);
    ctx.actual("MaintainabilityScore", rep.maintainability_score);
    ctx.actual("OversizedFilesCount", rep.oversized_files_count);
    ctx.actual("LongFunctionsCount", rep.long_functions_count);
}
