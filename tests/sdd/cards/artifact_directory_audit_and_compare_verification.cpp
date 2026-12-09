#include "alerting/AlertingSystem.h"
#include "analysis/AnalysisEngine.h"
#include "analysis/ArtifactAuditor.h"
#include "cpp/util/sdd_card.h"
#include "scoring/RiskScorer.h"

#include <filesystem>
#include <fstream>
#include <string>

namespace fs = std::filesystem;

SDD_CARD(artifact_directory_audit_and_compare_verification) {
    const std::string rules_dir = ctx.repoPath(ctx.given("RulesDir"));

    fs::path base_dir = fs::path("art_base");
    fs::path cand_dir = fs::path("art_cand");
    fs::create_directories(base_dir);
    fs::create_directories(cand_dir);

    auto writeArt = [](const fs::path& p, const std::string& body) {
        std::ofstream out(p, std::ios::binary | std::ios::trunc);
        out << body;
    };

    const std::string malformed_json = ctx.given("BaseMalformedJson");
    const std::string malformed_xml = ctx.given("BaseMalformedXml");

    writeArt(base_dir / "payload.json", ctx.given("BasePayloadJson"));
    writeArt(base_dir / "malformed.json", malformed_json);
    writeArt(base_dir / "config.xml", ctx.given("BaseConfigXml"));
    writeArt(base_dir / "malformed.xml", malformed_xml);
    writeArt(base_dir / "memo.txt", ctx.given("BaseMemoTxt"));

    writeArt(cand_dir / "payload.json", ctx.given("CandPayloadJson"));
    writeArt(cand_dir / "malformed.json", malformed_json);
    writeArt(cand_dir / "config.xml", ctx.given("CandConfigXml"));
    writeArt(cand_dir / "malformed.xml", malformed_xml);
    writeArt(cand_dir / "memo.txt", ctx.given("CandMemoTxt"));
    writeArt(cand_dir / "added.txt", ctx.given("CandAddedTxt"));

    quanta::AnalysisEngine engine(rules_dir);
    quanta::RiskScorer scorer(rules_dir);
    quanta::AlertingSystem alerter(rules_dir);
    quanta::ArtifactAuditor auditor(engine, scorer, alerter);

    quanta::DirectoryAuditReport base_rep = auditor.auditDirectory(base_dir.string());
    quanta::DirectoryComparisonReport cmp = auditor.compareDirectories(base_dir.string(), cand_dir.string());

    std::string audit_json = quanta::ArtifactAuditor::formatAuditJSON(base_rep, false);
    std::string cmp_json = quanta::ArtifactAuditor::formatComparisonJSON(cmp, false);
    std::string jerr;

    ctx.actual("FilesScored", base_rep.files_scanned);
    ctx.actual("JsonFilesScanned", base_rep.json_files_scanned);
    ctx.actual("XmlFilesScanned", base_rep.xml_files_scanned);
    ctx.actual("TextFilesScanned", base_rep.text_files_scanned);
    ctx.actual("SyntaxDefectsCaught", base_rep.syntax_invalid_files);
    ctx.actual("FilesAdded", cmp.files_added);
    ctx.actual("FilesRegressed", cmp.files_regressed);
    ctx.actual("FilesImproved", cmp.files_improved);
    ctx.actual("NewViolationsCount", cmp.new_violations_count);
    ctx.actual("ResolvedViolationsCount", cmp.resolved_violations_count);
    ctx.actual("RegressionDetected", cmp.regression_detected);
    ctx.actual("AuditJsonValid", quanta::ArtifactAuditor::validateJsonSyntax(audit_json, jerr));
    ctx.actual("CompareJsonValid", quanta::ArtifactAuditor::validateJsonSyntax(cmp_json, jerr));
}
