// Runs every scenario in the given .fact files. Each scenario runs in its own isolated
// subprocess and temporary working directory with a per-scenario timeout, so a crash, hang,
// premature exit, or stray file is reported as a result about that scenario without
// terminating the rest of the suite.
//
// Exit status:
//   0 = all scenarios passed
//   1 = one or more scenarios failed
//   2 = the run itself could not be trusted (missing/malformed .fact file, unknown card, bad args)

#include "cpp/util/sdd_card.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;
using namespace Sorrel::Sdd;
using Util::FactReader;
using Util::Scenario;
using Util::ScenarioFile;

namespace Sorrel::Sdd {

static std::map<std::string, Card>& cardRegistry() {
    static std::map<std::string, Card> registry;
    return registry;
}

CardRegistration::CardRegistration(const std::string& name, Card card) {
    cardRegistry()[name] = std::move(card);
}

static std::string oneLine(std::string text) {
    for (char& c : text) {
        if (c == '\n' || c == '\r') {
            c = ' ';
        }
    }
    return text;
}

void Context::send(const std::string& line) {
    if (sink_) {
        sink_(line);
    }
}

std::string Context::given(const std::string& key) {
    auto it = scenario_.given.find(key);
    if (it == scenario_.given.end()) {
        send("FAIL card asked for a fact the file does not give: " + key);
        return "";
    }
    read_.insert(key);
    return it->second;
}

int Context::givenInt(const std::string& key) {
    std::string raw = given(key);
    if (raw.empty()) {
        return 0;
    }
    return std::stoi(raw);
}

double Context::givenDouble(const std::string& key) {
    std::string raw = given(key);
    if (raw.empty()) {
        return 0.0;
    }
    return std::stod(raw);
}

std::vector<std::string> Context::givenList(const std::string& key, char delim) {
    return splitList(given(key), delim);
}

std::vector<std::string> Context::givenIndexed(const std::string& prefix) {
    std::vector<std::string> values;
    for (int idx = 1; ; ++idx) {
        std::string key = prefix + std::to_string(idx);
        if (scenario_.given.find(key) == scenario_.given.end()) {
            break;
        }
        values.push_back(given(key));
    }
    if (values.empty()) {
        send("FAIL card asked for indexed facts not given: " + prefix + "1..");
    }
    return values;
}

void Context::actual(const std::string& key, const std::string& value) {
    auto it = scenario_.expected.find(key);
    if (it == scenario_.expected.end()) {
        send("FAIL card reported something the file does not expect: " + key + " = " + oneLine(value));
        return;
    }
    if (!reported_.insert(key).second) {
        send("FAIL card reported twice: " + key);
        return;
    }
    if (it->second == value) {
        send("OK " + key + " = " + oneLine(value));
    } else {
        send("FAIL " + key + ": expected [" + it->second + "], got [" + oneLine(value) + "]");
    }
}

std::string Context::newOutput() {
    std::cout.flush();
    std::cerr.flush();
    std::ifstream in(stdout_path_, std::ios::binary);
    if (!in.is_open()) {
        return "";
    }
    in.seekg(static_cast<std::streamoff>(output_offset_));
    std::ostringstream content;
    content << in.rdbuf();
    const std::string text = content.str();
    output_offset_ += text.size();
    return text;
}

std::string Context::repoPath(const std::string& relative) const {
    return (fs::path(repo_root_) / relative).generic_string();
}

void Context::finish() {
    for (const auto& entry : scenario_.given) {
        if (read_.count(entry.first) == 0) {
            send("FAIL fact never used: " + entry.first);
        }
    }
    for (const auto& entry : scenario_.expected) {
        if (reported_.count(entry.first) == 0) {
            send("FAIL expectation never evaluated: " + entry.first);
        }
    }
    send("DONE");
}

std::vector<std::string> splitList(const std::string& text, char delim) {
    std::vector<std::string> out;
    if (text.empty()) {
        return out;
    }
    std::stringstream stream(text);
    std::string item;
    while (std::getline(stream, item, delim)) {
        out.push_back(FactReader::trim(item));
    }
    return out;
}

std::string joinList(const std::vector<std::string>& items, const std::string& sep) {
    std::string out;
    for (size_t i = 0; i < items.size(); ++i) {
        if (i > 0) {
            out += sep;
        }
        out += items[i];
    }
    return out;
}

} // namespace Sorrel::Sdd

namespace {

struct Outcome {
    bool passed = false;
    int ok_count = 0;
    int fail_count = 0;
    std::vector<std::string> problems;
};

fs::path createTempScenarioDir() {
    static std::atomic<int> counter{0};
    auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
#ifdef _WIN32
    unsigned long pid = static_cast<unsigned long>(GetCurrentProcessId());
#else
    unsigned long pid = static_cast<unsigned long>(getpid());
#endif
    fs::path dir = fs::temp_directory_path() /
        ("quanta_sdd_" + std::to_string(pid) + "_" + std::to_string(stamp) + "_" + std::to_string(++counter));
    fs::create_directories(dir);
    return dir;
}

void parseReportLines(const std::string& report, Outcome& outcome, bool& done) {
    std::stringstream lines(report);
    std::string line;
    done = false;
    while (std::getline(lines, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line == "DONE") {
            done = true;
        } else if (line.rfind("OK ", 0) == 0) {
            outcome.ok_count++;
        } else if (line.rfind("FAIL ", 0) == 0) {
            outcome.fail_count++;
            outcome.problems.push_back(line.substr(5));
        }
    }
}

#ifdef _WIN32

std::string quoteWinArg(const std::string& arg) {
    std::string out = "\"";
    for (char c : arg) {
        if (c == '"') {
            out += "\\\"";
        } else {
            out.push_back(c);
        }
    }
    out.push_back('"');
    return out;
}

int executeChildScenarioWin(const std::string& fact_file,
                            size_t scenario_index,
                            const std::string& report_path,
                            const std::string& stdout_path,
                            const std::string& repo_root) {
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);

    const ScenarioFile parsed = FactReader::readScenarios(fact_file);
    if (!parsed.errors.empty() || scenario_index >= parsed.scenarios.size()) {
        return 90;
    }
    const Scenario& scenario = parsed.scenarios[scenario_index];
    auto it = Sorrel::Sdd::cardRegistry().find(scenario.card);
    if (it == Sorrel::Sdd::cardRegistry().end()) {
        return 90;
    }

    if (!std::freopen(stdout_path.c_str(), "a", stdout)) {
        return 91;
    }
    if (!std::freopen(stdout_path.c_str(), "a", stderr)) {
        return 92;
    }

    auto writeLine = [&](const std::string& line) {
        std::ofstream rf(report_path, std::ios::binary | std::ios::app);
        rf << line << "\n";
        rf.flush();
    };

    Context context(scenario, writeLine, stdout_path, repo_root);
    try {
        it->second(context);
    } catch (const std::exception& error) {
        writeLine(std::string("FAIL threw an exception: ") + error.what());
        std::fflush(stdout);
        std::fflush(stderr);
        _exit(93);
    }
    context.finish();
    std::cout.flush();
    std::cerr.flush();
    std::exit(0);
}

Outcome runScenario(const std::string& self_exe,
                    const std::string& fact_file_abs,
                    size_t scenario_index,
                    const Scenario& scenario,
                    const Card&,
                    const std::string& repo_root) {
    Outcome outcome;
    fs::path directory;
    try {
        directory = createTempScenarioDir();
    } catch (const std::exception&) {
        outcome.problems.push_back("could not create a temporary directory");
        return outcome;
    }

    const fs::path report_path = directory / ".sdd_report";
    const fs::path stdout_path = directory / ".sdd_stdout";

    std::string cmd = quoteWinArg(self_exe) +
        " --exec-scenario " + quoteWinArg(fact_file_abs) +
        " " + std::to_string(scenario_index) +
        " " + quoteWinArg(report_path.string()) +
        " " + quoteWinArg(stdout_path.string()) +
        " " + quoteWinArg(repo_root);

    std::vector<char> cmd_buf(cmd.begin(), cmd.end());
    cmd_buf.push_back('\0');

    STARTUPINFOA si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};

    std::cout.flush();
    BOOL ok = CreateProcessA(
        nullptr,
        cmd_buf.data(),
        nullptr,
        nullptr,
        FALSE,
        0,
        nullptr,
        directory.string().c_str(),
        &si,
        &pi);

    if (!ok) {
        outcome.problems.push_back("could not launch isolated scenario subprocess");
        std::error_code ignored;
        fs::remove_all(directory, ignored);
        return outcome;
    }

    DWORD wait_ms = static_cast<DWORD>(scenario.timeout_sec) * 1000UL;
    DWORD wait_res = WaitForSingleObject(pi.hProcess, wait_ms);
    bool hung = false;
    DWORD exit_code = 0;

    if (wait_res == WAIT_TIMEOUT) {
        hung = true;
        TerminateProcess(pi.hProcess, 124);
        WaitForSingleObject(pi.hProcess, 5000);
    } else {
        GetExitCodeProcess(pi.hProcess, &exit_code);
    }

    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);

    std::string report;
    if (fs::exists(report_path)) {
        std::ifstream rf(report_path, std::ios::binary);
        std::ostringstream ss;
        ss << rf.rdbuf();
        report = ss.str();
        rf.close();
    }

    bool done = false;
    parseReportLines(report, outcome, done);

    if (hung) {
        outcome.problems.push_back("HUNG: no result within " + std::to_string(scenario.timeout_sec) + " seconds");
    } else if (exit_code == 0xC0000005UL || exit_code == 0xC000001DUL || exit_code == 0xC0000094UL ||
               exit_code == 0xC0000409UL || exit_code == 3UL || exit_code >= 0x80000000UL) {
        outcome.problems.push_back("CRASHED: subprocess terminated abnormally (code " + std::to_string(exit_code) + ")");
    } else if (!done && exit_code != 93) {
        outcome.problems.push_back("stopped early, with exit status " + std::to_string(exit_code));
    } else if (done && exit_code != 0) {
        outcome.problems.push_back("failed while exiting, with status " + std::to_string(exit_code));
    }

    outcome.passed = outcome.problems.empty();
    std::error_code ignored;
    fs::remove_all(directory, ignored);
    return outcome;
}

#else

[[noreturn]] void runInChild(const Scenario& scenario,
                             const Card& card,
                             int report_fd,
                             const fs::path& directory,
                             const std::string& repo_root) {
    if (chdir(directory.c_str()) != 0) {
        _exit(90);
    }
    const std::string output_path = (directory / ".sdd_stdout").string();
    if (!std::freopen(output_path.c_str(), "a", stdout)) {
        _exit(91);
    }
    if (!std::freopen(output_path.c_str(), "a", stderr)) {
        _exit(92);
    }
    alarm(static_cast<unsigned>(scenario.timeout_sec));

    auto writeLine = [&](const std::string& line) {
        std::string out = line + "\n";
        ssize_t ignored = ::write(report_fd, out.data(), out.size());
        (void)ignored;
    };

    Context context(scenario, writeLine, output_path, repo_root);
    try {
        card(context);
    } catch (const std::exception& error) {
        writeLine(std::string("FAIL threw an exception: ") + error.what());
        _exit(93);
    }
    context.finish();
    std::cout.flush();
    std::cerr.flush();
    std::exit(0);
}

Outcome runScenario(const std::string&,
                    const std::string&,
                    size_t,
                    const Scenario& scenario,
                    const Card& card,
                    const std::string& repo_root) {
    Outcome outcome;
    fs::path directory;
    try {
        directory = createTempScenarioDir();
    } catch (const std::exception&) {
        outcome.problems.push_back("could not create a temporary directory");
        return outcome;
    }

    int fds[2];
    if (pipe(fds) != 0) {
        outcome.problems.push_back("could not create a pipe");
        std::error_code ignored;
        fs::remove_all(directory, ignored);
        return outcome;
    }

    std::cout.flush();
    const pid_t pid = fork();
    if (pid < 0) {
        close(fds[0]);
        close(fds[1]);
        outcome.problems.push_back("could not fork");
        std::error_code ignored;
        fs::remove_all(directory, ignored);
        return outcome;
    }
    if (pid == 0) {
        close(fds[0]);
        runInChild(scenario, card, fds[1], directory, repo_root);
    }

    close(fds[1]);
    std::string report;
    char buffer[4096];
    ssize_t count = 0;
    while ((count = read(fds[0], buffer, sizeof(buffer))) > 0) {
        report.append(buffer, static_cast<size_t>(count));
    }
    close(fds[0]);

    int status = 0;
    waitpid(pid, &status, 0);

    bool done = false;
    parseReportLines(report, outcome, done);

    if (WIFSIGNALED(status)) {
        const int sig = WTERMSIG(status);
        outcome.problems.push_back(sig == SIGALRM
            ? "HUNG: no result within " + std::to_string(scenario.timeout_sec) + " seconds"
            : std::string("CRASHED: ") + strsignal(sig));
    } else if (!done && WEXITSTATUS(status) != 93) {
        outcome.problems.push_back("stopped early, with exit status " + std::to_string(WEXITSTATUS(status)));
    } else if (done && WEXITSTATUS(status) != 0) {
        outcome.problems.push_back("failed while exiting, with status " + std::to_string(WEXITSTATUS(status)));
    }

    outcome.passed = outcome.problems.empty();
    std::error_code ignored;
    fs::remove_all(directory, ignored);
    return outcome;
}

#endif

std::string resolveSelfExecutable(const char* argv0) {
#ifdef _WIN32
    char buf[MAX_PATH];
    DWORD len = GetModuleFileNameA(nullptr, buf, MAX_PATH);
    if (len > 0 && len < MAX_PATH) {
        return std::string(buf, len);
    }
#endif
    return fs::absolute(argv0).string();
}

} // namespace

int main(int argc, char* argv[]) {
#ifdef _WIN32
    if (argc == 7 && std::string(argv[1]) == "--exec-scenario") {
        return executeChildScenarioWin(
            argv[2],
            static_cast<size_t>(std::stoul(argv[3])),
            argv[4],
            argv[5],
            argv[6]);
    }
#endif

    if (argc == 2 && std::string(argv[1]) == "--list-cards") {
        for (const auto& kv : Sorrel::Sdd::cardRegistry()) {
            std::cout << kv.first << std::endl;
        }
        return 0;
    }

    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <fact file>..." << std::endl;
        return 2;
    }

    const std::string self_exe = resolveSelfExecutable(argv[0]);
    const std::string repo_root = fs::current_path().string();

    bool trustworthy = true;
    int scenarios_passed = 0;
    int scenarios_failed = 0;
    int total_ok_checks = 0;
    int total_fail_checks = 0;

    for (int i = 1; i < argc; ++i) {
        const std::string fact_arg = argv[i];
        const ScenarioFile file = FactReader::readScenarios(fact_arg);
        for (const auto& error : file.errors) {
            std::cerr << "Error: " << error << std::endl;
            trustworthy = false;
        }

        std::cout << "\n" << fact_arg;
        if (!file.situation.empty()) {
            std::cout << " (" << file.situation << ")";
        }
        std::cout << std::endl;

        const std::string fact_abs = fs::exists(fact_arg) ? fs::absolute(fact_arg).string() : fact_arg;

        for (size_t idx = 0; idx < file.scenarios.size(); ++idx) {
            const Scenario& scenario = file.scenarios[idx];
            auto card = Sorrel::Sdd::cardRegistry().find(scenario.card);
            if (card == Sorrel::Sdd::cardRegistry().end()) {
                std::cerr << "Error: no card named " << scenario.card << " for '" << scenario.name << "'" << std::endl;
                trustworthy = false;
                continue;
            }
            const Outcome outcome = runScenario(self_exe, fact_abs, idx, scenario, card->second, repo_root);
            std::cout << (outcome.passed ? "  PASS  " : "  FAIL  ") << scenario.name
                      << "  [" << scenario.spec << "]" << std::endl;
            for (const auto& problem : outcome.problems) {
                std::cout << "        " << problem << std::endl;
            }
            total_ok_checks += outcome.ok_count;
            total_fail_checks += outcome.fail_count;
            if (outcome.passed) {
                ++scenarios_passed;
            } else {
                ++scenarios_failed;
            }
        }
    }

    std::cout << "\nSDD: " << scenarios_passed << " passed, " << scenarios_failed
              << " failed, of " << (scenarios_passed + scenarios_failed) << " scenarios ("
              << total_ok_checks << " expectations verified)." << std::endl;

    if (!trustworthy) {
        std::cerr << "The facts could not all be read, so this result cannot be trusted." << std::endl;
        return 2;
    }
    return scenarios_failed > 0 ? 1 : 0;
}
