#include "analysis/AnalysisEngine.h"
#include "cpp/util/sdd_card.h"
#include "scoring/RiskScorer.h"

#include <string>

SDD_CARD(risk_scorer_verification) {
    const std::string rules_dir = ctx.repoPath(ctx.given("RulesDir"));
    const std::string input_text = ctx.given("InputText");

    quanta::AnalysisEngine engine(rules_dir);
    quanta::RiskScorer scorer(rules_dir);

    auto findings = engine.analyze(input_text);
    int risk = scorer.calculateRisk(findings);

    ctx.actual("FinalRiskScore", risk);
    ctx.actual("WithinBounds", risk >= 0 && risk <= quanta::PERCENT_MAX);
}
