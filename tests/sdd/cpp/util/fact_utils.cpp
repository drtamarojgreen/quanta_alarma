#include "cpp/util/fact_utils.h"

#include <cstdlib>
#include <fstream>
#include <string>

namespace Sorrel::Sdd::Util {

namespace {

std::string unquoted(const std::string& text) {
    if (text.size() >= 2 && text.front() == '"' && text.back() == '"') {
        return text.substr(1, text.size() - 2);
    }
    return text;
}

bool startsWith(const std::string& text, const std::string& prefix) {
    return text.rfind(prefix, 0) == 0;
}

} // namespace

std::string FactReader::trim(const std::string& text) {
    const size_t start = text.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) {
        return "";
    }
    return text.substr(start, text.find_last_not_of(" \t\r\n") - start + 1);
}

ScenarioFile FactReader::readScenarios(const std::string& filepath) {
    ScenarioFile file;
    file.filepath = filepath;

    std::ifstream in(filepath);
    if (!in.is_open()) {
        file.errors.push_back("could not open " + filepath);
        return file;
    }

    std::string raw;
    int number = 0;
    auto problem = [&](const std::string& what) {
        file.errors.push_back(filepath + ":" + std::to_string(number) + ": " + what);
    };

    Scenario* current = nullptr;
    while (std::getline(in, raw)) {
        ++number;
        const std::string line = trim(raw);
        if (line.empty() || line[0] == '#') {
            continue;
        }
        if (startsWith(line, "Situation: ")) {
            file.situation = trim(line.substr(11));
        } else if (startsWith(line, "Scenario: ")) {
            file.scenarios.emplace_back();
            current = &file.scenarios.back();
            current->name = trim(line.substr(10));
            current->line = number;
            if (current->name.empty()) {
                problem("empty scenario name");
            }
        } else if (!current) {
            problem("outside any scenario: " + line);
        } else if (startsWith(line, "Spec: ")) {
            current->spec = trim(line.substr(6));
        } else if (startsWith(line, "Card: ")) {
            current->card = trim(line.substr(6));
        } else if (startsWith(line, "Timeout: ")) {
            char* endptr = nullptr;
            const std::string tval = trim(line.substr(9));
            long parsed = std::strtol(tval.c_str(), &endptr, 10);
            if (tval.empty() || !endptr || *endptr != '\0' || parsed <= 0) {
                problem("bad timeout: " + line);
            } else {
                current->timeout_sec = static_cast<int>(parsed);
            }
        } else if (startsWith(line, "Is ") || startsWith(line, "Expect ")) {
            const bool is_given = startsWith(line, "Is ");
            const size_t key_at = is_given ? 3 : 7;
            const size_t equals = line.find(" = ");
            const bool empty_value = (equals == std::string::npos &&
                                      line.size() > 2 &&
                                      line.compare(line.size() - 2, 2, " =") == 0);
            if (equals == std::string::npos && !empty_value) {
                problem("expected 'Key = value': " + line);
                continue;
            }
            const std::string key = trim(line.substr(key_at, (empty_value ? line.size() - 2 : equals) - key_at));
            const std::string value = empty_value ? "" : unquoted(trim(line.substr(equals + 3)));
            if (key.empty()) {
                problem("empty key: " + line);
                continue;
            }
            auto& target = is_given ? current->given : current->expected;
            if (target.count(key) > 0) {
                problem("repeated key: " + key);
            }
            target[key] = value;
        } else {
            problem("not understood: " + line);
        }
    }

    for (const auto& scenario : file.scenarios) {
        const std::string where = filepath + ":" + std::to_string(scenario.line) + ": '" + scenario.name + "' ";
        if (scenario.card.empty()) {
            file.errors.push_back(where + "names no card");
        }
        if (scenario.expected.empty()) {
            file.errors.push_back(where + "expects nothing");
        }
        if (scenario.spec.empty()) {
            file.errors.push_back(where + "cites no spec");
        }
    }

    if (file.scenarios.empty() && file.errors.empty()) {
        file.errors.push_back(filepath + ": no scenarios");
    }

    return file;
}

} // namespace Sorrel::Sdd::Util
