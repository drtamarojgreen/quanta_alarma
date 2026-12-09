#ifndef SORREL_SDD_UTIL_SDD_CARD_H
#define SORREL_SDD_UTIL_SDD_CARD_H

// Specification-by-Data (SDD) card interface.
// Each card evaluates a scenario from a .fact file: it reads what is given (Is), runs the
// system under test, and reports what actually happened (Expect). Only the .fact file holds
// expected values. A card cannot pass by doing nothing: any Is fact never read, any Expect
// never reported, any duplicate report, or any unexpected report fails the scenario.

#include "cpp/util/fact_utils.h"

#include <functional>
#include <set>
#include <string>
#include <vector>

namespace Sorrel::Sdd {

class Context {
public:
    Context(const Util::Scenario& scenario,
            std::function<void(const std::string&)> sink,
            std::string stdout_path,
            std::string repo_root)
        : scenario_(scenario),
          sink_(std::move(sink)),
          stdout_path_(std::move(stdout_path)),
          repo_root_(std::move(repo_root)) {}

    // Read an Is fact from the .fact file. Missing facts fail the scenario.
    std::string given(const std::string& key);
    int givenInt(const std::string& key);
    double givenDouble(const std::string& key);
    std::vector<std::string> givenList(const std::string& key, char delim = '|');
    std::vector<std::string> givenIndexed(const std::string& prefix);

    // Report what actually happened, to compare with the .fact file's Expect for this key.
    void actual(const std::string& key, const std::string& value);
    void actual(const std::string& key, bool value) { actual(key, std::string(value ? "yes" : "no")); }
    void actual(const std::string& key, const char* value) { actual(key, std::string(value)); }
    void actual(const std::string& key, long long value) { actual(key, std::to_string(value)); }
    void actual(const std::string& key, int value) { actual(key, std::to_string(value)); }
    void actual(const std::string& key, size_t value) { actual(key, std::to_string(value)); }

    // Everything written to stdout/stderr since the last call.
    std::string newOutput();

    // Repository root path (resolved before entering isolated temporary cwd).
    const std::string& repoRoot() const { return repo_root_; }
    std::string repoPath(const std::string& relative) const;

    // Verifies every Is fact was read and every Expect was reported, then emits DONE.
    void finish();

private:
    void send(const std::string& line);

    const Util::Scenario& scenario_;
    std::function<void(const std::string&)> sink_;
    std::string stdout_path_;
    std::string repo_root_;
    size_t output_offset_ = 0;
    std::set<std::string> read_;
    std::set<std::string> reported_;
};

using Card = std::function<void(Context&)>;

struct CardRegistration {
    CardRegistration(const std::string& name, Card card);
};

std::vector<std::string> splitList(const std::string& text, char delim = ',');
std::string joinList(const std::vector<std::string>& items, const std::string& sep = ",");

} // namespace Sorrel::Sdd

// @Card: defines and self-registers an SDD verification card.
#define SDD_CARD(name)                                                                  \
    static void card_##name(Sorrel::Sdd::Context& ctx);                                 \
    static Sorrel::Sdd::CardRegistration registration_##name(#name, card_##name);       \
    static void card_##name(Sorrel::Sdd::Context& ctx)

#endif // SORREL_SDD_UTIL_SDD_CARD_H
