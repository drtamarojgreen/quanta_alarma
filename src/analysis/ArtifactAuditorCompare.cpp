#include "analysis/ArtifactAuditor.h"
#include <map>
#include <set>
#include <string>
#include <vector>

namespace quanta {

namespace {

std::string violationKey(const ViolationRecord& v) {
    return v.relative_path + "\x1f" + v.rule_id + "\x1f" + v.fingerprint;
}

void buildFileComparisonDeltas(DirectoryComparisonReport& cmp) {
    std::map<std::string, const ArtifactAuditResult*> base_map;
    std::map<std::string, const ArtifactAuditResult*> cand_map;
    std::set<std::string> all_paths;
    for (const auto& a : cmp.baseline_report.artifacts) {
        base_map[a.relative_path] = &a;
        all_paths.insert(a.relative_path);
    }
    for (const auto& a : cmp.candidate_report.artifacts) {
        cand_map[a.relative_path] = &a;
        all_paths.insert(a.relative_path);
    }

    std::map<std::string, int> new_per_file;
    std::map<std::string, int> resolved_per_file;
    for (const auto& v : cmp.introduced_violations) new_per_file[v.relative_path]++;
    for (const auto& v : cmp.resolved_violations) resolved_per_file[v.relative_path]++;

    for (const auto& rel : all_paths) {
        const ArtifactAuditResult* b = base_map.count(rel) ? base_map[rel] : nullptr;
        const ArtifactAuditResult* c = cand_map.count(rel) ? cand_map[rel] : nullptr;
        FileComparisonDelta fd;
        fd.relative_path = rel;
        fd.format = ArtifactAuditor::formatToString(c != nullptr ? c->format : b->format);
        fd.baseline_score = (b != nullptr) ? b->risk_score : 0;
        fd.candidate_score = (c != nullptr) ? c->risk_score : 0;
        fd.score_delta = fd.candidate_score - fd.baseline_score;
        fd.baseline_violations = (b != nullptr) ? b->active_violations : 0;
        fd.candidate_violations = (c != nullptr) ? c->active_violations : 0;
        fd.new_violations = new_per_file[rel];
        fd.resolved_violations = resolved_per_file[rel];

        if (b == nullptr) { fd.status = "ADDED"; cmp.files_added++; }
        else if (c == nullptr) { fd.status = "REMOVED"; cmp.files_removed++; }
        else if (fd.new_violations > 0 || fd.score_delta > 0) { fd.status = "REGRESSED"; cmp.files_regressed++; }
        else if (fd.resolved_violations > 0 || fd.score_delta < 0) { fd.status = "IMPROVED"; cmp.files_improved++; }
        else { fd.status = "UNCHANGED"; cmp.files_unchanged++; }
        cmp.file_deltas.push_back(std::move(fd));
    }
}

void buildCategoryAndFormatDeltas(DirectoryComparisonReport& cmp) {
    std::set<std::string> all_cats;
    for (const auto& kv : cmp.baseline_report.violations_by_category) all_cats.insert(kv.first);
    for (const auto& kv : cmp.candidate_report.violations_by_category) all_cats.insert(kv.first);
    for (const auto& cat : all_cats) {
        int bv = cmp.baseline_report.violations_by_category.count(cat) ? cmp.baseline_report.violations_by_category.at(cat) : 0;
        int cv = cmp.candidate_report.violations_by_category.count(cat) ? cmp.candidate_report.violations_by_category.at(cat) : 0;
        cmp.category_deltas[cat] = cv - bv;
    }

    for (const char* fmt_c : {"json", "xml", "text"}) {
        std::string fmt(fmt_c);
        int bv = cmp.baseline_report.violations_by_format.count(fmt) ? cmp.baseline_report.violations_by_format.at(fmt) : 0;
        int cv = cmp.candidate_report.violations_by_format.count(fmt) ? cmp.candidate_report.violations_by_format.at(fmt) : 0;
        cmp.format_deltas[fmt] = cv - bv;
    }
}

} // namespace

std::vector<ViolationRecord> ArtifactAuditor::collectActiveViolations(const DirectoryAuditReport& report) {
    std::vector<ViolationRecord> records;
    for (const auto& art : report.artifacts) {
        std::string fmt = formatToString(art.format);
        for (const auto& f : art.findings) {
            if (f.suppressed) continue;
            records.push_back({art.relative_path, fmt, f.rule_id, f.rule_name, f.category, f.severity, f.fingerprint, f.matched_text});
        }
    }
    return records;
}

DirectoryComparisonReport ArtifactAuditor::compareDirectories(
    const std::string& baseline_dir,
    const std::string& candidate_dir,
    const ArtifactAuditOptions& options) const {
    DirectoryComparisonReport cmp;
    cmp.baseline_dir = baseline_dir;
    cmp.candidate_dir = candidate_dir;
    cmp.baseline_report = auditDirectory(baseline_dir, options);
    cmp.candidate_report = auditDirectory(candidate_dir, options);

    auto base_v = collectActiveViolations(cmp.baseline_report);
    auto cand_v = collectActiveViolations(cmp.candidate_report);

    std::map<std::string, int> base_counts;
    std::map<std::string, int> cand_counts;
    for (const auto& v : base_v) base_counts[violationKey(v)]++;
    for (const auto& v : cand_v) cand_counts[violationKey(v)]++;

    std::map<std::string, int> remaining_base = base_counts;
    for (const auto& v : cand_v) {
        std::string k = violationKey(v);
        if (remaining_base[k] > 0) {
            remaining_base[k]--;
            cmp.persisting_violations_count++;
        } else {
            cmp.introduced_violations.push_back(v);
        }
    }

    std::map<std::string, int> remaining_cand = cand_counts;
    for (const auto& v : base_v) {
        std::string k = violationKey(v);
        if (remaining_cand[k] > 0) {
            remaining_cand[k]--;
        } else {
            cmp.resolved_violations.push_back(v);
        }
    }

    buildFileComparisonDeltas(cmp);
    buildCategoryAndFormatDeltas(cmp);

    cmp.baseline_total_violations = cmp.baseline_report.total_violations;
    cmp.candidate_total_violations = cmp.candidate_report.total_violations;
    cmp.net_violation_delta = cmp.candidate_total_violations - cmp.baseline_total_violations;
    cmp.new_violations_count = static_cast<int>(cmp.introduced_violations.size());
    cmp.resolved_violations_count = static_cast<int>(cmp.resolved_violations.size());
    cmp.mean_risk_delta = cmp.candidate_report.mean_risk_score - cmp.baseline_report.mean_risk_score;
    cmp.max_risk_delta = cmp.candidate_report.max_risk_score - cmp.baseline_report.max_risk_score;
    cmp.regression_detected = (cmp.new_violations_count > 0 || cmp.mean_risk_delta > 0);
    return cmp;
}

} // namespace quanta
