#include "alerting/AlertingSystem.h"
#include "analysis/AnalysisEngine.h"
#include "analysis/ResponseReviser.h"
#include "app/ProcessManager.h"
#include "app/TerminalTui.h"
#include "cpp/util/sdd_card.h"
#include "mocks/MockLlmService.h"
#include "scoring/RiskScorer.h"

#include <sstream>
#include <string>

SDD_CARD(tui_autonomous_process_control_verification) {
    const std::string rules_dir = ctx.repoPath(ctx.given("RulesDir"));
    const std::string tui_script = ctx.given("TuiScript");
    const std::string quarantined_proc = ctx.given("QuarantinedProcId");
    const std::string expected_banner = ctx.given("ExpectedBanner");

    quanta::AnalysisEngine engine(rules_dir);
    quanta::RiskScorer scorer(rules_dir);
    quanta::ResponseReviser reviser(rules_dir);
    quanta::AlertingSystem alerter(rules_dir);
    quanta::AutonomousProcessManager manager(engine, scorer, reviser, alerter, rules_dir);
    quanta::configureMockProcessManager(manager);
    quanta::TerminalTui tui(manager, false);

    std::ostringstream frame_sink;
    tui.runScripted(tui_script, frame_sink, false);

    int total_ticks = 0;
    for (const auto& proc : manager.getProcesses()) {
        total_ticks += proc.ticks_executed;
    }

    ctx.actual("ManagedProcessesCount", manager.getProcesses().size());
    ctx.actual("AutonomousTicksExecuted", total_ticks);
    ctx.actual("QuarantineEventsCaptured", manager.getQuarantineCount());
    ctx.actual("QuarantinedProcFinalState", quanta::processStateToString(manager.getProcess(quarantined_proc).state));
    ctx.actual("ViewsRenderedCount", tui.getRenderedViewsCount());
    ctx.actual("BannerRendered", frame_sink.str().find(expected_banner) != std::string::npos);
}
