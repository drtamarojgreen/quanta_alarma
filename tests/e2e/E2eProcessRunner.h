#ifndef QUANTA_E2E_PROCESS_RUNNER_H
#define QUANTA_E2E_PROCESS_RUNNER_H

#include "app/Reporter.h"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace quanta::e2e {

namespace fs = std::filesystem;

struct ProcessResult {
    int exit_code = -1;
    bool timed_out = false;
    double elapsed_ms = 0.0;
    std::string stdout_text;
    std::string stderr_text;
    std::string command_display;
};

struct ProcessOptions {
    std::string working_dir;
    std::string stdin_text;
    std::map<std::string, std::string> env_overrides;
    int timeout_sec = 20;
};

inline std::string resolveBinaryPath(const std::string& bin_dir, const std::string& base_name) {
#ifdef _WIN32
    fs::path p = fs::path(bin_dir) / (base_name + ".exe");
    if (fs::exists(p)) {
        return fs::absolute(p).string();
    }
#endif
    fs::path plain = fs::path(bin_dir) / base_name;
    if (fs::exists(plain)) {
        return fs::absolute(plain).string();
    }
    throw std::runtime_error("E2E binary not found: " + plain.string());
}

inline std::string readFileString(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    if (!in.is_open()) {
        return "";
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

inline void writeFileString(const fs::path& p, const std::string& content) {
    if (p.has_parent_path()) {
        fs::create_directories(p.parent_path());
    }
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        throw std::runtime_error("Failed to write file: " + p.string());
    }
    out << content;
}

#ifdef _WIN32

inline std::string quoteWinCliArg(const std::string& arg) {
    if (arg.empty()) {
        return "\"\"";
    }
    bool needs_quotes = false;
    for (char c : arg) {
        if (c == ' ' || c == '\t' || c == '"' || c == '\n') {
            needs_quotes = true;
            break;
        }
    }
    if (!needs_quotes) {
        return arg;
    }
    std::string out = "\"";
    size_t backslashes = 0;
    for (char c : arg) {
        if (c == '\\') {
            backslashes++;
        } else if (c == '"') {
            out.append(backslashes * 2 + 1, '\\');
            out.push_back('"');
            backslashes = 0;
        } else {
            out.append(backslashes, '\\');
            backslashes = 0;
            out.push_back(c);
        }
    }
    out.append(backslashes * 2, '\\');
    out.push_back('"');
    return out;
}

inline std::vector<char> buildWinEnvBlock(const std::map<std::string, std::string>& overrides) {
    if (overrides.empty()) {
        return {};
    }
    std::map<std::string, std::string> env_map;
    LPCH raw = GetEnvironmentStringsA();
    if (raw) {
        const char* cur = raw;
        while (*cur != '\0') {
            std::string entry(cur);
            cur += entry.size() + 1;
            size_t eq = entry.find('=');
            if (eq != std::string::npos && eq > 0) {
                env_map[entry.substr(0, eq)] = entry.substr(eq + 1);
            }
        }
        FreeEnvironmentStringsA(raw);
    }
    for (const auto& kv : overrides) {
        env_map[kv.first] = kv.second;
    }
    std::vector<char> block;
    for (const auto& kv : env_map) {
        std::string line = kv.first + "=" + kv.second;
        block.insert(block.end(), line.begin(), line.end());
        block.push_back('\0');
    }
    block.push_back('\0');
    return block;
}

inline ProcessResult runSubprocess(const std::string& executable,
                                   const std::vector<std::string>& args,
                                   const ProcessOptions& opts = {}) {
    static std::atomic<int> run_counter{0};
    ProcessResult result;
    auto t0 = std::chrono::steady_clock::now();

    std::string cmd = quoteWinCliArg(executable);
    for (const auto& a : args) {
        cmd += " " + quoteWinCliArg(a);
    }
    result.command_display = cmd;

    fs::path io_dir = fs::temp_directory_path() /
        ("quanta_e2e_io_" + std::to_string(GetCurrentProcessId()) + "_" + std::to_string(++run_counter));
    fs::create_directories(io_dir);
    fs::path stdin_path = io_dir / "stdin.txt";
    fs::path stdout_path = io_dir / "stdout.txt";
    fs::path stderr_path = io_dir / "stderr.txt";
    writeFileString(stdin_path, opts.stdin_text);

    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;

    HANDLE h_in = CreateFileA(stdin_path.string().c_str(), GENERIC_READ, FILE_SHARE_READ, &sa, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    HANDLE h_out = CreateFileA(stdout_path.string().c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    HANDLE h_err = CreateFileA(stderr_path.string().c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);

    if (h_in == INVALID_HANDLE_VALUE || h_out == INVALID_HANDLE_VALUE || h_err == INVALID_HANDLE_VALUE) {
        if (h_in != INVALID_HANDLE_VALUE) CloseHandle(h_in);
        if (h_out != INVALID_HANDLE_VALUE) CloseHandle(h_out);
        if (h_err != INVALID_HANDLE_VALUE) CloseHandle(h_err);
        fs::remove_all(io_dir);
        throw std::runtime_error("Failed to open subprocess IO handles");
    }

    STARTUPINFOA si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = h_in;
    si.hStdOutput = h_out;
    si.hStdError = h_err;

    PROCESS_INFORMATION pi{};
    std::vector<char> cmd_buf(cmd.begin(), cmd.end());
    cmd_buf.push_back('\0');
    std::vector<char> env_block = buildWinEnvBlock(opts.env_overrides);
    const char* cwd_ptr = opts.working_dir.empty() ? nullptr : opts.working_dir.c_str();

    BOOL ok = CreateProcessA(
        nullptr,
        cmd_buf.data(),
        nullptr,
        nullptr,
        TRUE,
        0,
        env_block.empty() ? nullptr : env_block.data(),
        cwd_ptr,
        &si,
        &pi);

    CloseHandle(h_in);
    CloseHandle(h_out);
    CloseHandle(h_err);

    if (!ok) {
        fs::remove_all(io_dir);
        throw std::runtime_error("CreateProcessA failed for: " + cmd);
    }

    DWORD wait_res = WaitForSingleObject(pi.hProcess, static_cast<DWORD>(opts.timeout_sec) * 1000UL);
    if (wait_res == WAIT_TIMEOUT) {
        result.timed_out = true;
        TerminateProcess(pi.hProcess, 124);
        WaitForSingleObject(pi.hProcess, 5000);
        result.exit_code = 124;
    } else {
        DWORD code = 0;
        GetExitCodeProcess(pi.hProcess, &code);
        result.exit_code = static_cast<int>(code);
    }

    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);

    auto t1 = std::chrono::steady_clock::now();
    result.elapsed_ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
    result.stdout_text = readFileString(stdout_path);
    result.stderr_text = readFileString(stderr_path);

    std::error_code ignored;
    fs::remove_all(io_dir, ignored);
    return result;
}

#else

inline ProcessResult runSubprocess(const std::string& executable,
                                   const std::vector<std::string>& args,
                                   const ProcessOptions& opts = {}) {
    static std::atomic<int> run_counter{0};
    ProcessResult result;
    auto t0 = std::chrono::steady_clock::now();

    std::string display = executable;
    for (const auto& a : args) {
        display += " " + a;
    }
    result.command_display = display;

    fs::path io_dir = fs::temp_directory_path() /
        ("quanta_e2e_io_" + std::to_string(getpid()) + "_" + std::to_string(++run_counter));
    fs::create_directories(io_dir);
    fs::path stdin_path = io_dir / "stdin.txt";
    fs::path stdout_path = io_dir / "stdout.txt";
    fs::path stderr_path = io_dir / "stderr.txt";
    writeFileString(stdin_path, opts.stdin_text);

    pid_t pid = fork();
    if (pid < 0) {
        fs::remove_all(io_dir);
        throw std::runtime_error("fork() failed for: " + display);
    }
    if (pid == 0) {
        if (!opts.working_dir.empty() && chdir(opts.working_dir.c_str()) != 0) {
            _exit(126);
        }
        for (const auto& kv : opts.env_overrides) {
            setenv(kv.first.c_str(), kv.second.c_str(), 1);
        }
        int fd_in = open(stdin_path.c_str(), O_RDONLY);
        int fd_out = open(stdout_path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
        int fd_err = open(stderr_path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
        if (fd_in < 0 || fd_out < 0 || fd_err < 0) {
            _exit(126);
        }
        dup2(fd_in, STDIN_FILENO);
        dup2(fd_out, STDOUT_FILENO);
        dup2(fd_err, STDERR_FILENO);
        close(fd_in);
        close(fd_out);
        close(fd_err);

        alarm(static_cast<unsigned>(opts.timeout_sec));

        std::vector<std::string> storage;
        storage.push_back(executable);
        for (const auto& a : args) {
            storage.push_back(a);
        }
        std::vector<char*> argv_ptrs;
        for (auto& s : storage) {
            argv_ptrs.push_back(s.data());
        }
        argv_ptrs.push_back(nullptr);
        execv(executable.c_str(), argv_ptrs.data());
        _exit(127);
    }

    int status = 0;
    waitpid(pid, &status, 0);
    if (WIFSIGNALED(status)) {
        if (WTERMSIG(status) == SIGALRM) {
            result.timed_out = true;
            result.exit_code = 124;
        } else {
            result.exit_code = 128 + WTERMSIG(status);
        }
    } else if (WIFEXITED(status)) {
        result.exit_code = WEXITSTATUS(status);
    }

    auto t1 = std::chrono::steady_clock::now();
    result.elapsed_ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
    result.stdout_text = readFileString(stdout_path);
    result.stderr_text = readFileString(stderr_path);

    std::error_code ignored;
    fs::remove_all(io_dir, ignored);
    return result;
}

#endif

struct MockCiStageResult {
    std::string stage_name;
    std::string status; // "PASS", "BLOCKED", "ERROR"
    int exit_code = 0;
    double elapsed_ms = 0.0;
    std::string artifact_path;
    std::string stdout_text;
    std::string stderr_text;
};

struct MockCiRunSummary {
    std::string build_id;
    std::string branch;
    std::string verdict; // "PASS", "BLOCKED_BY_GATE", "ERROR"
    int stages_passed = 0;
    int stages_blocked = 0;
    int stages_errored = 0;
    std::vector<MockCiStageResult> stages;
};

class MockCiPipeline {
public:
    MockCiPipeline(std::string build_id, std::string branch, fs::path artifacts_dir, std::string repo_root)
        : build_id_(std::move(build_id)),
          branch_(std::move(branch)),
          artifacts_dir_(std::move(artifacts_dir)),
          repo_root_(std::move(repo_root)) {
        fs::create_directories(artifacts_dir_);
    }

    MockCiStageResult runStage(const std::string& stage_name,
                               const std::string& executable,
                               const std::vector<std::string>& args,
                               const std::string& save_stdout_artifact = "",
                               const std::string& stdin_text = "") {
        ProcessOptions opts;
        opts.working_dir = repo_root_;
        opts.stdin_text = stdin_text;
        opts.env_overrides["CI"] = "true";
        opts.env_overrides["MOCK_CI_RUNNER"] = "quanta-mock-ci";
        opts.env_overrides["MOCK_CI_BUILD_ID"] = build_id_;
        opts.env_overrides["MOCK_CI_BRANCH"] = branch_;
        opts.env_overrides["MOCK_CI_STAGE"] = stage_name;

        ProcessResult proc = runSubprocess(executable, args, opts);

        MockCiStageResult sr;
        sr.stage_name = stage_name;
        sr.exit_code = proc.exit_code;
        sr.elapsed_ms = proc.elapsed_ms;
        sr.stdout_text = proc.stdout_text;
        sr.stderr_text = proc.stderr_text;

        if (proc.exit_code == 0) {
            sr.status = "PASS";
        } else if (proc.exit_code == 1) {
            sr.status = "BLOCKED";
        } else {
            sr.status = "ERROR";
        }

        if (!save_stdout_artifact.empty()) {
            fs::path out_path = artifacts_dir_ / save_stdout_artifact;
            writeFileString(out_path, proc.stdout_text);
            sr.artifact_path = out_path.generic_string();
        }

        stages_.push_back(sr);
        return sr;
    }

    MockCiRunSummary finalizeAndWriteSummary(const std::string& summary_filename = "ci_summary.json") const {
        MockCiRunSummary sum;
        sum.build_id = build_id_;
        sum.branch = branch_;
        sum.stages = stages_;

        for (const auto& s : stages_) {
            if (s.status == "PASS") sum.stages_passed++;
            else if (s.status == "BLOCKED") sum.stages_blocked++;
            else sum.stages_errored++;
        }

        if (sum.stages_errored > 0) {
            sum.verdict = "ERROR";
        } else if (sum.stages_blocked > 0) {
            sum.verdict = "BLOCKED_BY_GATE";
        } else {
            sum.verdict = "PASS";
        }

        std::ostringstream json;
        json << "{\n"
             << "  \"build_id\": \"" << Reporter::escapeJSON(sum.build_id) << "\",\n"
             << "  \"branch\": \"" << Reporter::escapeJSON(sum.branch) << "\",\n"
             << "  \"verdict\": \"" << Reporter::escapeJSON(sum.verdict) << "\",\n"
             << "  \"stages_passed\": " << sum.stages_passed << ",\n"
             << "  \"stages_blocked\": " << sum.stages_blocked << ",\n"
             << "  \"stages_errored\": " << sum.stages_errored << ",\n"
             << "  \"stages\": [\n";
        for (size_t i = 0; i < sum.stages.size(); ++i) {
            const auto& st = sum.stages[i];
            json << "    {\"name\": \"" << Reporter::escapeJSON(st.stage_name)
                 << "\", \"status\": \"" << Reporter::escapeJSON(st.status)
                 << "\", \"exit_code\": " << st.exit_code
                 << ", \"artifact\": \"" << Reporter::escapeJSON(st.artifact_path) << "\"}"
                 << (i + 1 < sum.stages.size() ? "," : "") << "\n";
        }
        json << "  ]\n}\n";

        writeFileString(artifacts_dir_ / summary_filename, json.str());
        return sum;
    }

private:
    std::string build_id_;
    std::string branch_;
    fs::path artifacts_dir_;
    std::string repo_root_;
    std::vector<MockCiStageResult> stages_;
};

} // namespace quanta::e2e

#endif // QUANTA_E2E_PROCESS_RUNNER_H
