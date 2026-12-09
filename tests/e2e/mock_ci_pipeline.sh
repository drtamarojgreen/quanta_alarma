#!/usr/bin/env bash
# Portable Mock CI Integration Pipeline for QuantaAlarma
# Demonstrates end-to-end PR gating using quanta_alarma, quanta_alarma_audit,
# quanta_alarma_tui (with XML macro replay), and the C++ E2E suite.
set -euo pipefail

cd "$(dirname "$0")/../.."
BIN_DIR="${1:-.}"

export CI=true
export MOCK_CI_RUNNER=quanta-mock-ci

echo "=== [Mock CI] Stage 1: Validate XML Rules & System Structure ==="
"${BIN_DIR}/quanta_alarma" --validate-system

echo "=== [Mock CI] Stage 2: Execute End-to-End CLI, Macro & Mock CI Gate Suite ==="
"${BIN_DIR}/e2e_test" --bin-dir "${BIN_DIR}" --repo-root "$(pwd)"

echo "=== [Mock CI] Pipeline Completed Successfully ==="
