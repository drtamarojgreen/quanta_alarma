CXX           := g++
CXXFLAGS      := -Wall -std=c++17 -g -Iinclude
TEST_CXXFLAGS := $(CXXFLAGS) -Itests

TEST_MOCK_FILES := \
	tests/mocks/MockLlmService.cpp

SRC_FILES := \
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
	src/app/Reporter.cpp

TEST_FILES := \
	tests/UnitTests.cpp \
	tests/QualityControlTests.cpp \
	tests/TuiWorkspaceTests.cpp \
	tests/ArtifactAuditTests.cpp \
	tests/BddTests.cpp \
	tests/TestRunner.cpp \
	tests/AnalysisEngineTests.cpp \
	tests/e2e/E2eTests.cpp

APP_MAIN   := src/app/main.cpp
APP_BIN    := quanta_alarma
TUI_MAIN   := src/app/tui_main.cpp
TUI_BIN    := quanta_alarma_tui
AUDIT_MAIN := src/app/audit_main.cpp
AUDIT_BIN  := quanta_alarma_audit

.PHONY: all app tui audit test e2e sdd clean check_rules check_revision_rules check_alert_rules check_scoring_rules check_profiles validate_config pipeline_demo

all: app tui audit test e2e sdd

app: $(APP_BIN)

tui: $(TUI_BIN)

audit: $(AUDIT_BIN)

$(APP_BIN): $(SRC_FILES) $(APP_MAIN)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(TUI_BIN): $(SRC_FILES) $(TUI_MAIN)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(AUDIT_BIN): $(SRC_FILES) $(AUDIT_MAIN)
	$(CXX) $(CXXFLAGS) $^ -o $@

test: unit_test qc_test tui_test artifact_test bdd_test runner_test engine_test
	./unit_test
	./qc_test
	./tui_test
	./artifact_test
	./bdd_test
	./runner_test
	./engine_test

unit_test: $(SRC_FILES) tests/UnitTests.cpp
	$(CXX) $(TEST_CXXFLAGS) $^ -o $@

qc_test: $(SRC_FILES) $(TEST_MOCK_FILES) tests/QualityControlTests.cpp
	$(CXX) $(TEST_CXXFLAGS) $^ -o $@

tui_test: $(SRC_FILES) $(TEST_MOCK_FILES) tests/TuiWorkspaceTests.cpp
	$(CXX) $(TEST_CXXFLAGS) $^ -o $@

artifact_test: $(SRC_FILES) tests/ArtifactAuditTests.cpp
	$(CXX) $(TEST_CXXFLAGS) $^ -o $@

bdd_test: $(SRC_FILES) $(TEST_MOCK_FILES) tests/BddTests.cpp
	$(CXX) $(TEST_CXXFLAGS) $^ -o $@

runner_test: $(SRC_FILES) tests/TestRunner.cpp
	$(CXX) $(TEST_CXXFLAGS) $^ -o $@

engine_test: $(SRC_FILES) tests/AnalysisEngineTests.cpp
	$(CXX) $(TEST_CXXFLAGS) $^ -o $@

e2e_test: $(SRC_FILES) tests/e2e/E2eTests.cpp
	$(CXX) $(TEST_CXXFLAGS) $^ -o $@

e2e: app tui audit e2e_test
	./e2e_test --bin-dir . --repo-root .

sdd:
	./tests/sdd/run_sdd_suite.sh

# Convenience & governance targets
check_rules: app
	./$(APP_BIN) --list-rules

check_revision_rules: app
	./$(APP_BIN) --list-revision-rules

check_alert_rules: app
	./$(APP_BIN) --list-alert-rules

check_scoring_rules: app
	./$(APP_BIN) --list-scoring-rules

check_profiles: app
	./$(APP_BIN) --list-profiles

validate_config: app
	./$(APP_BIN) --dry-run "test"

pipeline_demo: app
	./$(APP_BIN) --pipeline "Use password=example_secret to connect" --format json

clean:
	rm -f unit_test qc_test tui_test artifact_test bdd_test runner_test engine_test e2e_test $(APP_BIN) $(TUI_BIN) $(AUDIT_BIN) *.exe
	rm -rf build
