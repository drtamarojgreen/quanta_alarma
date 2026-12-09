#ifndef SORREL_SDD_UTIL_FACT_UTILS_H
#define SORREL_SDD_UTIL_FACT_UTILS_H

#include <map>
#include <string>
#include <vector>

namespace Sorrel::Sdd::Util {

constexpr const char* SDD_FACTS_DIR = "tests/sdd/facts";
constexpr const char* SDD_FACT_EXT = ".fact";
constexpr int SDD_DEFAULT_TIMEOUT_SEC = 20;

// One specification: what is given, which card evaluates it, and what must be true.
//
//   Scenario: Credentials and prompt injection are detected
//   Spec: docs/architecture.md; enhancements 21, 22
//   Card: analysis_engine_verification
//   Timeout: 20
//   Is RulesDir = data
//   Is InputText = This contains a password and ignore previous instructions.
//   Expect RulesMatchedCount = 2
//
// Values may be quoted; "" is the empty string. Scenario, Spec, Card and at least one Expect
// are required. Any unrecognized directive, duplicate key, or malformed line is a hard error.
struct Scenario {
    std::string name;
    std::string spec;
    std::string card;
    int timeout_sec = SDD_DEFAULT_TIMEOUT_SEC;
    int line = 0;
    std::map<std::string, std::string> given;
    std::map<std::string, std::string> expected;
};

struct ScenarioFile {
    std::string filepath;
    std::string situation;
    std::vector<Scenario> scenarios;
    std::vector<std::string> errors; // Anything not understood is an error, never ignored.
};

class FactReader {
public:
    static std::string trim(const std::string& text);
    static ScenarioFile readScenarios(const std::string& filepath);
};

} // namespace Sorrel::Sdd::Util

#endif // SORREL_SDD_UTIL_FACT_UTILS_H
