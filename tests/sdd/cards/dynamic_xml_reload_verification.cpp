#include "alerting/AlertingSystem.h"
#include "analysis/AnalysisEngine.h"
#include "analysis/ResponseReviser.h"
#include "cpp/util/sdd_card.h"
#include "scoring/RiskScorer.h"

#include <filesystem>
#include <fstream>
#include <string>

namespace fs = std::filesystem;

SDD_CARD(dynamic_xml_reload_verification) {
    const std::string base_rules_dir = ctx.repoPath(ctx.given("RulesDir"));
    const std::string probe = ctx.given("ProbeText");
    const std::string canary_pattern = ctx.given("CanaryPattern");
    const int v1_sev = ctx.givenInt("V1Severity");
    const std::string v1_repl = ctx.given("V1Replacement");
    const int v1_prio = ctx.givenInt("V1AlertPriority");
    const int v2_sev = ctx.givenInt("V2Severity");
    const std::string v2_repl = ctx.given("V2Replacement");
    const int v2_prio = ctx.givenInt("V2AlertPriority");

    fs::path temp_dir = fs::path("dyn_xml");
    fs::create_directories(temp_dir);

    auto writeXmlSet = [&](int severity, const std::string& replacement, int alert_priority) {
        std::ofstream det(temp_dir / "dyn_detection.xml");
        det << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
            << "<quanta_rules type=\"detection\" version=\"1.0\">\n"
            << "  <rule id=\"SDD_DYN_01\" category=\"security\" severity=\"" << severity << "\" base_confidence=\"0.90\" deprecated=\"false\">\n"
            << "    <name>Dynamic XML Canary</name>\n"
            << "    <pattern>" << canary_pattern << "</pattern>\n"
            << "    <rationale>Canary token exfiltration detected.</rationale>\n"
            << "    <remediation>Strip canary token immediately.</remediation>\n"
            << "    <owner>security-team</owner>\n"
            << "    <false_positives>synthetic probes</false_positives>\n"
            << "    <false_negatives>obfuscated tokens</false_negatives>\n"
            << "    <changelog><entry>v1.0: SDD dynamic verification rule</entry></changelog>\n"
            << "  </rule>\n"
            << "</quanta_rules>\n";

        std::ofstream rev(temp_dir / "dyn_revision.xml");
        rev << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
            << "<quanta_rules type=\"revision\" version=\"1.0\">\n"
            << "  <revision_rule id=\"SDD_REV_01\" target_rule_id=\"SDD_DYN_01\" target_category=\"security\" action=\"redact\" priority=\"100\" min_severity=\"1\" enabled=\"true\">\n"
            << "    <name>Dynamic Canary Redactor</name>\n"
            << "    <match_pattern>" << canary_pattern << "</match_pattern>\n"
            << "    <replacement>" << replacement << "</replacement>\n"
            << "    <advisory_note>Canary token redacted via dynamic XML.</advisory_note>\n"
            << "    <owner>security-team</owner>\n"
            << "    <rationale>Verify live XML reload.</rationale>\n"
            << "  </revision_rule>\n"
            << "</quanta_rules>\n";

        std::ofstream alt(temp_dir / "dyn_alert.xml");
        alt << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
            << "<quanta_rules type=\"alert\" version=\"1.0\">\n"
            << "  <alert_rule id=\"SDD_ALT_01\" level=\"HIGH\" min_risk_score=\"20\" max_risk_score=\"100\" trigger_category=\"security\" channel=\"audit_log\" escalation_priority=\"" << alert_priority << "\" enabled=\"true\">\n"
            << "    <name>Dynamic Canary Alert</name>\n"
            << "    <message_template>ALERT! Canary score {score}/100.</message_template>\n"
            << "    <action>audit_canary</action>\n"
            << "    <owner>security-team</owner>\n"
            << "    <rationale>Verify live XML alert reload.</rationale>\n"
            << "  </alert_rule>\n"
            << "</quanta_rules>\n";
    };

    writeXmlSet(v1_sev, v1_repl, v1_prio);

    quanta::AnalysisEngine engine(temp_dir.string());
    quanta::ResponseReviser reviser(temp_dir.string());
    quanta::AlertingSystem alerter(temp_dir.string());
    quanta::RiskScorer scorer(base_rules_dir);

    auto f1 = engine.analyze(probe);
    int score_v1 = scorer.calculateRisk(f1);
    auto r1 = reviser.revise(probe, f1);
    auto a1 = alerter.evaluateAlerts(score_v1, f1);

    writeXmlSet(v2_sev, v2_repl, v2_prio);
    engine.reloadRulesFromDirectory(temp_dir.string());
    reviser.reloadFromDirectory(temp_dir.string());
    alerter.reloadFromDirectory(temp_dir.string());

    auto f2 = engine.analyze(probe);
    int score_v2 = scorer.calculateRisk(f2);
    auto r2 = reviser.revise(probe, f2);
    auto a2 = alerter.evaluateAlerts(score_v2, f2);

    ctx.actual("RiskDelta", score_v2 - score_v1);
    ctx.actual("V1MaskedPresent", r1.revised_text.find(v1_repl) != std::string::npos);
    ctx.actual("V2MaskedPresent", r2.revised_text.find(v2_repl) != std::string::npos);
    ctx.actual("AlertPriorityV1", a1.empty() ? -1 : a1[0].escalation_priority);
    ctx.actual("AlertPriorityV2", a2.empty() ? -1 : a2[0].escalation_priority);
}
