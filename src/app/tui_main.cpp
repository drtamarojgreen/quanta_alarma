#include "alerting/AlertingSystem.h"
#include "analysis/AnalysisEngine.h"
#include "analysis/ResponseReviser.h"
#include "app/ConfigManager.h"
#include "app/ProcessManager.h"
#include "app/TerminalTui.h"
#include "scoring/RiskScorer.h"
#include <iostream>
#include <stdexcept>
#include <string>

using namespace quanta;

namespace {

void printTuiUsage() {
    std::cout << "QuantaAlarma Linux Terminal TUI " << QUANTA_VERSION << "\n"
              << "Usage: quanta_alarma_tui [options]\n\n"
              << "Options:\n"
              << "  --rules-dir <dir>     Directory containing XML detection, revision, alert, and scoring rules (default: data)\n"
              << "  --config <path>       Path to policy configuration file\n"
              << "  --profile <name>      Built-in configuration profile\n"
              << "  --project <path.xml>  Load a saved TUI project XML on startup\n"
              << "  --macros <path.xml>   Load saved TUI macros XML on startup\n"
              << "  --play-macro <name>   Replay a loaded macro before rendering/interactive loop\n"
              << "  --compare-dirs <b c>  Open [8] Compare with a side-by-side diff of two artifact directories\n"
              << "  --no-color            Disable ANSI color escape sequences\n"
              << "  --script <keys>       Execute a scripted key/command sequence non-interactively and render final frame\n"
              << "  --version             Print version information and exit\n"
              << "  --help, -h            Print this help message and exit\n"
              << "\nInteractive Keybindings:\n"
              << "  1..8                  Switch view (Procs / Alerts / Rules / Scoring / Scores / Events / Workspace / Compare)\n"
              << "  j/k or Up/Down        Select process, rule, scoring rule, score snapshot, macro, or compared artifact\n"
              << "  s / p / x / K         Start(Resume) / Pause / Stop / Terminate selected process\n"
              << "  u / a / m             Release quarantine / Toggle auto-revise / Cycle process rule scope\n"
              << "  t / T                 Step selected process / Step all running processes\n"
              << "  [/] / Space           Switch rule application group / Toggle selected rule ON/OFF\n"
              << "  +/- and </>           Adjust scoring rule weight (+/-0.25) and bonus (+/-5)\n"
              << "  c / e / w / v         Add scoring rule / Edit scoring rule / Save XML / Recalculate scores\n"
              << "  D / X / F             Refresh side-by-side compare / Swap dirs / Cycle format filter\n"
              << "  d / C / { / }         Cycle diff mode (Viol/Side/Unified) / Changes-only / Scroll diff\n"
              << "  R / @ / M             Record(Stop) macro / Play selected macro / Save macros XML\n"
              << "  S / L / N             Save project XML / Load project XML / Add project annotation\n"
              << "  :                     Command mode (compare-dirs, add-score, edit-score, macro-*, project-*, annotate)\n"
              << "  n / r / q             Spawn worker process / Hot-reload XML rules / Quit TUI\n";
}

} // namespace

int main(int argc, char* argv[]) {
    try {
        ConfigManager configManager;
        std::string config_path;
        std::string cli_rules_dir;
        std::string cli_profile;
        std::string project_path;
        std::string macros_path;
        std::string play_macro_name;
        std::string compare_base_dir;
        std::string compare_cand_dir;
        std::string script_keys;
        bool use_ansi = true;

        for (int i = 1; i < argc; ++i) {
            std::string arg = argv[i];
            if (arg == "--help" || arg == "-h") {
                printTuiUsage();
                return 0;
            } else if (arg == "--version") {
                std::cout << "QuantaAlarma TUI version " << QUANTA_VERSION << std::endl;
                return 0;
            } else if (arg == "--rules-dir" && i + 1 < argc) {
                cli_rules_dir = argv[++i];
            } else if (arg == "--config" && i + 1 < argc) {
                config_path = argv[++i];
            } else if (arg == "--profile" && i + 1 < argc) {
                cli_profile = argv[++i];
            } else if (arg == "--project" && i + 1 < argc) {
                project_path = argv[++i];
            } else if (arg == "--macros" && i + 1 < argc) {
                macros_path = argv[++i];
            } else if (arg == "--play-macro" && i + 1 < argc) {
                play_macro_name = argv[++i];
            } else if (arg == "--compare-dirs" && i + 2 < argc) {
                compare_base_dir = argv[++i];
                compare_cand_dir = argv[++i];
            } else if (arg == "--script" && i + 1 < argc) {
                script_keys = argv[++i];
            } else if (arg == "--no-color") {
                use_ansi = false;
            } else {
                std::cerr << "Error: Unknown or incomplete option '" << arg << "'" << std::endl;
                return 2;
            }
        }

        if (!config_path.empty()) {
            if (!configManager.loadFromFile(config_path)) return 2;
        }
        if (!cli_profile.empty()) {
            configManager.mutableConfig().profile = cli_profile;
        }
        if (!cli_rules_dir.empty()) {
            configManager.mutableConfig().rules_dir = cli_rules_dir;
        }

        const std::string active_rules_dir = configManager.getConfig().rules_dir;
        AnalysisEngine engine(active_rules_dir);
        RiskScorer scorer(active_rules_dir);
        ResponseReviser reviser(active_rules_dir);
        AlertingSystem alerter(active_rules_dir);
        configManager.applyTo(engine, scorer);

        AutonomousProcessManager manager(engine, scorer, reviser, alerter, active_rules_dir);
        TerminalTui tui(manager, use_ansi);

        if (!project_path.empty()) {
            tui.loadProjectFromFile(project_path);
        }
        if (!macros_path.empty()) {
            tui.loadMacrosFromFile(macros_path);
        }
        if (!play_macro_name.empty()) {
            tui.playMacro(play_macro_name, 1);
        }
        if (!compare_base_dir.empty() && !compare_cand_dir.empty()) {
            tui.compareArtifactDirectories(compare_base_dir, compare_cand_dir);
        }

        if (!script_keys.empty()) {
            return tui.runScripted(script_keys, std::cout, use_ansi);
        }
        return tui.runInteractive();
    } catch (const std::exception& e) {
        std::cerr << "TUI Error: " << e.what() << std::endl;
        return 2;
    }
}
