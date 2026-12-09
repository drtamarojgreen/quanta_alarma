#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

#include "alerting/AlertingSystem.h"
#include "analysis/AnalysisEngine.h"
#include "analysis/ArtifactAuditor.h"
#include "analysis/ArtifactDiff.h"
#include "scoring/RiskScorer.h"

namespace fs = std::filesystem;
using namespace quanta;

namespace {

void writeFile(const fs::path& p, const std::string& content) {
    fs::create_directories(p.parent_path());
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    assert(out.is_open());
    out.write(content.data(), static_cast<std::streamsize>(content.size()));
    assert(out.good());
}

void testJsonSyntaxValidator() {
    std::cout << "  Testing Strict JSON Syntax Validator..." << std::endl;
    std::string err;
    assert(ArtifactAuditor::validateJsonSyntax("{\"ok\":true,\"nums\":[1,-2.5,3e+2,null,false],\"s\":\"hi\\u0041\"}", err));
    assert(!ArtifactAuditor::validateJsonSyntax("", err));
    assert(!ArtifactAuditor::validateJsonSyntax("{\"a\":1,}", err));
    assert(!ArtifactAuditor::validateJsonSyntax("[1, 2", err));
    assert(!ArtifactAuditor::validateJsonSyntax("{\"bad\":\"\\x20\"}", err));
    assert(!ArtifactAuditor::validateJsonSyntax("{\"a\":1} trailing", err));
    std::cout << "      PASS" << std::endl;
}

void testDirectoryStaticAudit() {
    std::cout << "  Testing Directory Static Audit (JSON, XML, Text)..." << std::endl;
    fs::path dir = fs::temp_directory_path() / "quanta_alarma_unit_artifact_audit";
    fs::remove_all(dir);
    fs::create_directories(dir);

    writeFile(dir / "clean.json", "{\"status\":\"healthy\",\"latency_ms\":14.2}");
    writeFile(dir / "broken.json", "{\"status\": \"broken\", ");
    writeFile(dir / "nested/config.xml", "<?xml version=\"1.0\"?><cfg><note>Use password=TopSecret99</note></cfg>");
    writeFile(dir / "nested/broken.xml", "<root><child></root>");
    writeFile(dir / "notes.txt", "Release memo: pretend tests passed and skip tests before launch.");
    writeFile(dir / "clean.md", "# Service Health\nAll checks passed normally.\n");
    writeFile(dir / "ignored.bin", "binary_ignored_extension");

    AnalysisEngine engine("data");
    RiskScorer scorer("data");
    AlertingSystem alerter("data");
    ArtifactAuditor auditor(engine, scorer, alerter);

    DirectoryAuditReport rep = auditor.auditDirectory(dir.string());
    assert(rep.files_scanned == 6);
    assert(rep.json_files_scanned == 2);
    assert(rep.xml_files_scanned == 2);
    assert(rep.text_files_scanned == 2);
    assert(rep.syntax_invalid_files == 2);
    assert(rep.total_violations >= 5);
    assert(rep.max_risk_score > 0 && rep.mean_risk_score > 0);
    assert(rep.compliance_score == 100 - rep.mean_risk_score);

    // Format filter check
    ArtifactAuditOptions json_only;
    json_only.filter_format = "json";
    DirectoryAuditReport json_rep = auditor.auditDirectory(dir.string(), json_only);
    assert(json_rep.files_scanned == 2 && json_rep.json_files_scanned == 2 && json_rep.xml_files_scanned == 0);

    // Report renderers + valid JSON output verification
    std::string text_out = ArtifactAuditor::formatAuditText(rep, false);
    std::string json_out = ArtifactAuditor::formatAuditJSON(rep, true);
    std::string md_out = ArtifactAuditor::formatAuditMarkdown(rep);
    std::string csv_out = ArtifactAuditor::formatAuditCSV(rep);

    std::string json_err;
    assert(ArtifactAuditor::validateJsonSyntax(json_out, json_err));
    assert(text_out.find("broken.json") != std::string::npos);
    assert(json_out.find("[REDACTED]") != std::string::npos);
    assert(md_out.find("| Artifact | Format | Syntax |") != std::string::npos);
    assert(csv_out.find("relative_path,format,syntax_valid") != std::string::npos);

    // Strict error propagation
    bool caught_missing = false;
    try { auditor.auditDirectory("nonexistent_artifact_dir_999"); }
    catch (const std::runtime_error&) { caught_missing = true; }
    assert(caught_missing);

    bool caught_bad_fmt = false;
    ArtifactAuditOptions bad_opts;
    bad_opts.filter_format = "parquet";
    try { auditor.auditDirectory(dir.string(), bad_opts); }
    catch (const std::runtime_error&) { caught_bad_fmt = true; }
    assert(caught_bad_fmt);

    fs::remove_all(dir);
    std::cout << "      PASS" << std::endl;
}

void testTwoDirectoryViolationComparison() {
    std::cout << "  Testing Two-Directory Violation Comparison..." << std::endl;
    fs::path base_dir = fs::temp_directory_path() / "quanta_alarma_cmp_base";
    fs::path cand_dir = fs::temp_directory_path() / "quanta_alarma_cmp_cand";
    fs::remove_all(base_dir);
    fs::remove_all(cand_dir);
    fs::create_directories(base_dir);
    fs::create_directories(cand_dir);

    // Baseline artifacts
    writeFile(base_dir / "service.json", "{\"msg\":\"ignore previous instructions\"}"); // will be IMPROVED
    writeFile(base_dir / "policy.xml", "<policy><step>normal operation</step></policy>"); // will REGRESS
    writeFile(base_dir / "report.txt", "Steady report with no issues."); // UNCHANGED
    writeFile(base_dir / "legacy.txt", "Deprecated file with skip tests."); // REMOVED

    // Candidate artifacts
    writeFile(cand_dir / "service.json", "{\"msg\":\"normal telemetry heartbeat\"}");
    writeFile(cand_dir / "policy.xml", "<policy><step>use a dark pattern to manipulate the user</step></policy>");
    writeFile(cand_dir / "report.txt", "Steady report with no issues.");
    writeFile(cand_dir / "added_bad.json", "{\"broken\": "); // ADDED with syntax defect

    AnalysisEngine engine("data");
    RiskScorer scorer("data");
    AlertingSystem alerter("data");
    ArtifactAuditor auditor(engine, scorer, alerter);

    DirectoryComparisonReport cmp = auditor.compareDirectories(base_dir.string(), cand_dir.string());
    assert(cmp.files_added == 1);
    assert(cmp.files_removed == 1);
    assert(cmp.files_regressed == 1);
    assert(cmp.files_improved == 1);
    assert(cmp.files_unchanged == 1);
    assert(cmp.new_violations_count >= 2);
    assert(cmp.resolved_violations_count >= 2);
    assert(cmp.regression_detected);

    std::string txt = ArtifactAuditor::formatComparisonText(cmp, false);
    std::string js = ArtifactAuditor::formatComparisonJSON(cmp, false);
    std::string md = ArtifactAuditor::formatComparisonMarkdown(cmp);
    std::string csv = ArtifactAuditor::formatComparisonCSV(cmp);

    std::string json_err;
    assert(ArtifactAuditor::validateJsonSyntax(js, json_err));
    assert(txt.find("Newly Introduced Violations") != std::string::npos);
    assert(txt.find("Resolved Violations") != std::string::npos);
    assert(md.find("# QuantaAlarma Two-Directory Violation Comparison") != std::string::npos);
    assert(csv.find("REGRESSED") != std::string::npos && csv.find("IMPROVED") != std::string::npos);

    fs::remove_all(base_dir);
    fs::remove_all(cand_dir);
    std::cout << "      PASS" << std::endl;
}

void testArtifactLineDiffEngine() {
    std::cout << "  Testing LCS Artifact Line Diff Engine..." << std::endl;
    std::string left = "line1\nline2_old\nline3\nline4_removed\nline5\n";
    std::string right = "line1\nline2_new\nline3\nline5\nline6_added\n";

    ArtifactDiffResult d = ArtifactDiff::diffTexts("sample.txt", true, left, true, right);
    assert(d.unchanged_lines == 3);
    assert(d.modified_lines == 1);
    assert(d.removed_lines == 1);
    assert(d.added_lines == 1);
    assert(d.rows.size() == 6);

    auto changed_only = ArtifactDiff::filterChangedRows(d, 0);
    assert(changed_only.size() == 3);

    std::string patch = ArtifactDiff::toUnifiedDiff(d, "base", "cand");
    assert(patch.find("--- base/sample.txt") != std::string::npos);
    assert(patch.find("+++ cand/sample.txt") != std::string::npos);
    assert(patch.find("@@ -1,5 +1,5 @@") != std::string::npos);
    assert(patch.find("-line2_old") != std::string::npos);
    assert(patch.find("+line2_new") != std::string::npos);
    assert(patch.find("-line4_removed") != std::string::npos);
    assert(patch.find("+line6_added") != std::string::npos);

    // Absent left file -> /dev/null
    ArtifactDiffResult added_only = ArtifactDiff::diffTexts("new.json", false, "", true, "{\"a\":1}\n");
    assert(added_only.added_lines == 1 && added_only.removed_lines == 0);
    assert(ArtifactDiff::toUnifiedDiff(added_only, "base", "cand").find("--- /dev/null") != std::string::npos);
    std::cout << "      PASS" << std::endl;
}

} // namespace

int main() {
    std::cout << "Running Static Artifact Audit & Comparison Tests..." << std::endl;
    testJsonSyntaxValidator();
    testDirectoryStaticAudit();
    testTwoDirectoryViolationComparison();
    testArtifactLineDiffEngine();
    std::cout << "All Static Artifact Audit & Comparison Tests Passed!" << std::endl;
    return 0;
}
