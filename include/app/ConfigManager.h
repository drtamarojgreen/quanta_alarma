#ifndef CONFIG_MANAGER_H
#define CONFIG_MANAGER_H

#include "alerting/AlertingSystem.h"
#include "analysis/AnalysisEngine.h"
#include "analysis/ResponseReviser.h"
#include "analysis/XmlRuleLoader.h"
#include "scoring/RiskScorer.h"
#include <string>
#include <vector>
#include <map>

namespace quanta {

constexpr const char* QUANTA_VERSION = "2.0.0";
constexpr int DEFAULT_FAILURE_THRESHOLD = 80;

struct Config {
    std::vector<Rule> custom_rules;
    std::map<std::string, double> category_weights;
    int failure_threshold = DEFAULT_FAILURE_THRESHOLD;
    bool quiet_mode = false;
    bool verbose_mode = false;
    bool dry_run = false; // Item 50
    bool revise_responses = false;
    std::string profile = "default";
    std::string rules_dir = DEFAULT_RULES_DIR;

    // Audit and tracing (Items 76, 77)
    std::string checksum;
    std::map<std::string, std::string> source_trace;
};

class ConfigManager {
public:
    ConfigManager();
    bool loadFromFile(const std::string& filepath);
    const Config& getConfig() const { return config; }
    Config& mutableConfig() { return config; }

    void applyTo(AnalysisEngine& engine, RiskScorer& scorer);
    std::vector<PolicyProfile> loadAvailableProfiles() const;
    void printSummary() const; // Item 66
    void validateSystem(const AnalysisEngine& engine) const; // Item 58/98
    void validateSystem(const AnalysisEngine& engine, const ResponseReviser& reviser, const AlertingSystem& alerter) const;
    void validateSystem(const AnalysisEngine& engine, const ResponseReviser& reviser, const AlertingSystem& alerter, const RiskScorer& scorer) const;

private:
    Config config;
    std::string calculateChecksum() const; // Item 76
};

} // namespace quanta

#endif // CONFIG_MANAGER_H
