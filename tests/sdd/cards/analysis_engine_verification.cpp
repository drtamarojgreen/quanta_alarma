#include "analysis/AnalysisEngine.h"
#include "cpp/util/sdd_card.h"

#include <set>
#include <string>

SDD_CARD(analysis_engine_verification) {
    const std::string rules_dir = ctx.repoPath(ctx.given("RulesDir"));
    const std::string input_text = ctx.given("InputText");
    const auto expected_ids_vec = ctx.givenList("ExpectedRuleIds", '|');
    const std::set<std::string> expected_ids(expected_ids_vec.begin(), expected_ids_vec.end());

    quanta::AnalysisEngine engine(rules_dir);
    auto findings = engine.analyze(input_text);

    int match_count = 0;
    int suppressed_count = 0;
    for (const auto& f : findings) {
        if (expected_ids.count(f.rule_id) > 0) {
            if (f.suppressed) {
                suppressed_count++;
            } else {
                match_count++;
            }
        }
    }

    ctx.actual("RulesMatchedCount", match_count);
    ctx.actual("SuppressedCount", suppressed_count);
    ctx.actual("CalibrationConfigured", engine.getCalibration().configured);
}
