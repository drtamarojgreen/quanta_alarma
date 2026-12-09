#include "cpp/util/repo_quality_auditor.h"
#include "cpp/util/sdd_card.h"

SDD_CARD(repo_docs_and_test_rigor_audit) {
    Sorrel::Sdd::Util::RepoDocsAndHygieneReport doc_rep =
        Sorrel::Sdd::Util::RepoQualityAuditor::auditDocsAndHygiene(ctx.repoRoot());
    Sorrel::Sdd::Util::RepoTestRigorReport test_rep =
        Sorrel::Sdd::Util::RepoQualityAuditor::auditTestRigor(ctx.repoRoot());

    ctx.actual("DocHygieneScore", doc_rep.doc_hygiene_score);
    ctx.actual("TestRigorScore", test_rep.test_rigor_score);
    ctx.actual("HeaderTestCoveragePercent", test_rep.header_test_coverage_percent);
    ctx.actual("BinaryArtifactsFound", doc_rep.binary_artifacts_found);
    ctx.actual("LazyBinarySddCards", test_rep.lazy_binary_sdd_cards);
}
