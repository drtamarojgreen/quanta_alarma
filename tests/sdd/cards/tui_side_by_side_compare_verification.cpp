#include "alerting/AlertingSystem.h"
#include "analysis/AnalysisEngine.h"
#include "analysis/ResponseReviser.h"
#include "app/ProcessManager.h"
#include "app/TerminalTui.h"
#include "cpp/util/sdd_card.h"
#include "scoring/RiskScorer.h"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

namespace fs = std::filesystem;

SDD_CARD(tui_side_by_side_compare_verification) {
    const std::string rules_dir = ctx.repoPath(ctx.given("RulesDir"));

    fs::path base_dir = fs::path("base");
    fs::path cand_dir = fs::path("cand");
    fs::path md_export = fs::path("tui_diff.md");
    fs::path patch_export = fs::path("config.diff");
    fs::create_directories(base_dir);
    fs::create_directories(cand_dir);

    auto writeArt = [](const fs::path& p, const std::string& body) {
        std::ofstream out(p, std::ios::binary | std::ios::trunc);
        out << body;
    };

    const std::string base_step = ctx.given("BaseStepValue");
    const std::string cand_step = ctx.given("CandStepValue");
    const std::string extra_tag = ctx.given("CandExtraTag");
    const std::string memo_txt = ctx.given("BaseMemoTxt") + "\n";

    writeArt(base_dir / "service.json", ctx.given("BaseServiceJson") + "\n");
    writeArt(base_dir / "config.xml",
             "<cfg>\n  <l1>a</l1>\n  <l2>b</l2>\n  <l3>c</l3>\n  <l4>d</l4>\n  <l5>e</l5>\n  <l6>f</l6>\n  <l7>g</l7>\n  <step>" +
             base_step + "</step>\n</cfg>\n");
    writeArt(base_dir / "memo.txt", memo_txt);

    writeArt(cand_dir / "service.json", ctx.given("CandServiceJson") + "\n");
    writeArt(cand_dir / "config.xml",
             "<cfg>\n  <l1>a</l1>\n  <l2>b</l2>\n  <l3>c</l3>\n  <l4>d</l4>\n  <l5>e</l5>\n  <l6>f</l6>\n  <l7>g</l7>\n  <step>" +
             cand_step + "</step>\n  <added>" + extra_tag + "</added>\n</cfg>\n");
    writeArt(cand_dir / "memo.txt", memo_txt);
    writeArt(cand_dir / "added.txt", ctx.given("CandAddedTxt") + "\n");

    quanta::AnalysisEngine engine(rules_dir);
    quanta::RiskScorer scorer(rules_dir);
    quanta::ResponseReviser reviser(rules_dir);
    quanta::AlertingSystem alerter(rules_dir);
    quanta::AutonomousProcessManager manager(engine, scorer, reviser, alerter, rules_dir);
    quanta::TerminalTui tui(manager, false);

    std::ostringstream frame_out;
    tui.runScripted(
        ":compare-dirs base=\"" + base_dir.generic_string() + "\" cand=\"" + cand_dir.generic_string() + "\";j"
        ":compare-export path=\"" + md_export.generic_string() + "\" format=md;",
        frame_out, false);

    int aligned = static_cast<int>(tui.getDirectoryComparison().file_deltas.size());
    int orig_new = tui.getDirectoryComparison().new_violations_count;
    int orig_res = tui.getDirectoryComparison().resolved_violations_count;

    int diff_lines_classified = tui.getSelectedArtifactDiff().modified_lines +
                                tui.getSelectedArtifactDiff().added_lines +
                                tui.getSelectedArtifactDiff().removed_lines;

    tui.handleKey(quanta::TuiKey::CYCLE_DIFF_MODE);
    std::string side_frame = tui.renderFrame(false);
    bool side_rendered = (tui.getCompareDetailMode() == quanta::CompareDetailMode::SIDE_BY_SIDE_DIFF &&
                          side_frame.find("SIDE_BY_SIDE_DIFF") != std::string::npos);

    tui.handleKey(quanta::TuiKey::DIFF_SCROLL_DOWN);
    int scroll_down = tui.getDiffScrollOffset();
    tui.handleKey(quanta::TuiKey::DIFF_SCROLL_UP);
    int scroll_up = tui.getDiffScrollOffset();
    tui.handleKey(quanta::TuiKey::TOGGLE_DIFF_CHANGES_ONLY);
    bool changes_only_rendered = (tui.isDiffChangesOnly() &&
                                  tui.renderFrame(false).find("CHANGES_ONLY") != std::string::npos);

    tui.handleKey(quanta::TuiKey::CYCLE_DIFF_MODE);
    std::string uni_frame = tui.renderFrame(false);
    bool uni_rendered = (tui.getCompareDetailMode() == quanta::CompareDetailMode::UNIFIED_DIFF &&
                         uni_frame.find("--- baseline/config.xml") != std::string::npos);

    tui.executeCommand("compare-diff-export path=\"" + patch_export.generic_string() + "\"");
    bool patch_exported = fs::exists(patch_export);

    tui.handleKey(quanta::TuiKey::CYCLE_DIFF_MODE);

    tui.handleKey(quanta::TuiKey::CYCLE_COMPARE_FORMAT);
    size_t fmt_json = tui.getDirectoryComparison().file_deltas.size();
    tui.handleKey(quanta::TuiKey::CYCLE_COMPARE_FORMAT);
    size_t fmt_xml = tui.getDirectoryComparison().file_deltas.size();
    tui.handleKey(quanta::TuiKey::CYCLE_COMPARE_FORMAT);
    size_t fmt_text = tui.getDirectoryComparison().file_deltas.size();
    tui.handleKey(quanta::TuiKey::CYCLE_COMPARE_FORMAT);
    size_t fmt_all = tui.getDirectoryComparison().file_deltas.size();

    tui.handleKey(quanta::TuiKey::SWAP_COMPARE_DIRS);
    bool swap_new_ok = (tui.getDirectoryComparison().new_violations_count == orig_res);
    bool swap_res_ok = (tui.getDirectoryComparison().resolved_violations_count == orig_new);
    tui.handleKey(quanta::TuiKey::SWAP_COMPARE_DIRS);
    tui.handleKey(quanta::TuiKey::REFRESH_COMPARE);

    std::string rendered = frame_out.str();
    bool panes_rendered = (rendered.find("BASELINE (Left):") != std::string::npos &&
                           rendered.find("CANDIDATE (Right):") != std::string::npos &&
                           rendered.find("Selected Artifact Side-by-Side Inspector") != std::string::npos);

    ctx.actual("ArtifactsAligned", aligned);
    ctx.actual("DiffLinesClassified", diff_lines_classified);
    ctx.actual("SideBySideModeRendered", side_rendered);
    ctx.actual("UnifiedDiffHeaderRendered", uni_rendered);
    ctx.actual("ScrollDownOffset", scroll_down);
    ctx.actual("ScrollUpOffset", scroll_up);
    ctx.actual("ChangesOnlyRendered", changes_only_rendered);
    ctx.actual("PatchExported", patch_exported);
    ctx.actual("FormatJsonCount", fmt_json);
    ctx.actual("FormatXmlCount", fmt_xml);
    ctx.actual("FormatTextCount", fmt_text);
    ctx.actual("FormatAllCount", fmt_all);
    ctx.actual("SwapNewMatchesOrigResolved", swap_new_ok);
    ctx.actual("SwapResolvedMatchesOrigNew", swap_res_ok);
    ctx.actual("SideBySidePanesRendered", panes_rendered);
    ctx.actual("MarkdownExported", fs::exists(md_export));
    ctx.actual("ActiveViewName", tui.getActiveView() == quanta::TuiView::DIR_COMPARE ? "DIR_COMPARE" : "OTHER");
}
