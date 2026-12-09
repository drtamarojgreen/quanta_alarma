// Adversarial self-test cards proving the SDD harness fails reliably on broken specs,
// crashes, hangs, exceptions, early exits, unused facts, duplicate/unexpected reports,
// and directory contamination.

#include "cpp/util/sdd_card.h"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>

#ifdef _WIN32
#include <process.h>
#else
#include <unistd.h>
#endif

namespace fs = std::filesystem;

SDD_CARD(selftest_reports) {
    ctx.actual("Value", ctx.given("Input"));
}

SDD_CARD(selftest_crash) {
    ctx.actual("Value", "reached");
    std::abort();
}

SDD_CARD(selftest_segfault) {
    ctx.actual("Value", "reached");
    volatile int* ptr = nullptr;
    *ptr = 42;
}

SDD_CARD(selftest_hang) {
    ctx.actual("Value", "reached");
    for (;;) {
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
}

SDD_CARD(selftest_throw) {
    ctx.actual("Value", "reached");
    throw std::runtime_error("deliberate");
}

SDD_CARD(selftest_exit) {
    ctx.actual("Value", "reached");
    _exit(0);
}

SDD_CARD(selftest_nothing) {
    (void)ctx;
}

SDD_CARD(selftest_double_report) {
    std::string val = ctx.given("Input");
    ctx.actual("Value", val);
    ctx.actual("Value", val);
}

SDD_CARD(selftest_unexpected_report) {
    ctx.actual("Value", ctx.given("Input"));
    ctx.actual("BonusUnlisted", "sneaky");
}

SDD_CARD(selftest_stray_file) {
    const bool already_exists = fs::exists("left_behind.txt");
    {
        std::ofstream out("left_behind.txt");
        out << ctx.given("Marker");
    }
    std::ifstream in("left_behind.txt");
    std::ostringstream ss;
    ss << in.rdbuf();
    in.close();
    ctx.actual("Value", !already_exists);
    ctx.actual("Isolated", ss.str());
}

SDD_CARD(selftest_output) {
    std::cout << ctx.given("StdoutMsg") << std::endl;
    std::cerr << ctx.given("StderrMsg") << std::endl;
    const std::string captured = ctx.newOutput();
    ctx.actual("CapturedStdout", captured.find("hello-out") != std::string::npos);
    ctx.actual("CapturedStderr", captured.find("hello-err") != std::string::npos);
}
