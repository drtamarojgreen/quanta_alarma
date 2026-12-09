#!/bin/bash
set -e
# Navigate to the root of the repository
cd "$(dirname "$0")/../.."

mkdir -p build
g++ -Wall -std=c++17 -Iinclude -Isrc -Itests -Itests/sdd -Itests/sdd/cpp/util \
    tests/sdd/cpp/util/fact_utils.cpp \
    tests/sdd/cpp/sdd_runner.cpp \
    tests/sdd/cards/*.cpp \
    tests/sdd/selftest/SelftestCards.cpp \
    tests/mocks/MockLlmService.cpp \
    src/analysis/XmlParser.cpp \
    src/analysis/XmlRuleLoader.cpp \
    src/analysis/XmlRuleBundle.cpp \
    src/analysis/AnalysisEngine.cpp \
    src/analysis/ResponseReviser.cpp \
    src/analysis/ArtifactAuditor.cpp \
    src/analysis/ArtifactAuditorCompare.cpp \
    src/analysis/ArtifactAuditorReport.cpp \
    src/analysis/ArtifactDiff.cpp \
    src/scoring/RiskScorer.cpp \
    src/alerting/AlertingSystem.cpp \
    src/app/LlmService.cpp \
    src/app/ProcessManager.cpp \
    src/app/ProcessManagerRules.cpp \
    src/app/TuiWorkspace.cpp \
    src/app/TerminalTui.cpp \
    src/app/TerminalTuiActions.cpp \
    src/app/TerminalTuiCommands.cpp \
    src/app/TerminalTuiCompare.cpp \
    src/app/TerminalTuiDiff.cpp \
    src/app/TerminalTuiRenderer.cpp \
    src/app/ConfigManager.cpp \
    src/app/Reporter.cpp \
    -o build/sorrel_test

# 1. Prove the SDD harness fails truthfully on broken specs, crashes, hangs, and isolation breaches
bash tests/sdd/selftest/run_selftest.sh ./build/sorrel_test

# 2. Run all specification-by-data .fact files in isolated scenario subprocesses
./build/sorrel_test tests/sdd/facts/*.fact
echo "SDD SUITE PASSED"
