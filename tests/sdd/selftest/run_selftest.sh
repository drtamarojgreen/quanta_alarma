#!/usr/bin/env bash
# Proves the SDD harness can fail: every broken .fact file, crash, hang, early exit,
# unused fact, unevaluated/duplicate/unexpected expectation, and parse error must be
# caught and reported truthfully. Usage: run_selftest.sh <sorrel_test binary>
set -uo pipefail

if [ $# -lt 1 ]; then
    echo "Usage: $0 <sorrel_test binary>" >&2
    exit 2
fi

runner="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
work="$(mktemp -d)"
trap 'rm -rf "${work:?}"' EXIT
cd "$work"
failures=0

scenario() { # scenario <file.fact> <card> <extra lines>
    printf 'Scenario: under test\nSpec: self-test\nCard: %s\n%b\n' "$2" "$3" > "$1"
}

check() { # check <description> <expected exit> <expected text> <fact file>...
    local what="$1" expected="$2" text="$3"
    shift 3
    local output status
    output="$("$runner" "$@" 2>&1)"
    status=$?
    if [ "$status" != "$expected" ] || ! grep -qF -- "$text" <<<"$output"; then
        echo "not ok - $what: exit $status, expected $expected and [$text], got:"
        sed 's/^/    /' <<<"$output"
        failures=$((failures + 1))
    else
        echo "ok - $what"
    fi
}

scenario right.fact selftest_reports 'Is Input = x\nExpect Value = x'
check "a true expectation passes" 0 "1 passed, 0 failed" right.fact

scenario wrong.fact selftest_reports 'Is Input = x\nExpect Value = y'
check "a false expectation fails" 1 "expected [y], got [x]" wrong.fact

scenario abort.fact selftest_crash 'Expect Value = reached'
check "an abort fails even after passing checks" 1 "CRASHED" abort.fact

scenario segv.fact selftest_segfault 'Expect Value = reached'
check "a segfault fails cleanly" 1 "CRASHED" segv.fact right.fact
check "the run continues past a crash" 1 "1 passed, 1 failed" segv.fact right.fact

scenario hang.fact selftest_hang 'Timeout: 1\nExpect Value = reached'
check "a hang fails on timeout" 1 "HUNG" hang.fact

scenario throw.fact selftest_throw 'Expect Value = reached'
check "an uncaught exception fails" 1 "threw an exception: deliberate" throw.fact

scenario exit.fact selftest_exit 'Expect Value = reached'
check "exiting early fails even with status 0" 1 "stopped early" exit.fact

scenario unused.fact selftest_reports 'Is Input = x\nIs Ignored = z\nExpect Value = x'
check "a fact the card never reads fails" 1 "fact never used: Ignored" unused.fact

scenario unevaluated.fact selftest_reports 'Is Input = x\nExpect Value = x\nExpect Other = y'
check "an expectation never evaluated fails" 1 "expectation never evaluated: Other" unevaluated.fact

scenario nothing.fact selftest_nothing 'Expect Value = x'
check "a no-op card fails" 1 "expectation never evaluated: Value" nothing.fact

scenario missing_fact.fact selftest_reports 'Expect Value ='
check "asking for an absent fact fails" 1 "does not give: Input" missing_fact.fact

scenario double_rep.fact selftest_double_report 'Is Input = x\nExpect Value = x'
check "reporting an expectation twice fails" 1 "card reported twice: Value" double_rep.fact

scenario unexpected_rep.fact selftest_unexpected_report 'Is Input = x\nExpect Value = x'
check "reporting an unexpected key fails" 1 "does not expect: BonusUnlisted" unexpected_rep.fact

scenario output.fact selftest_output 'Is StdoutMsg = hello-out\nIs StderrMsg = hello-err\nExpect CapturedStdout = yes\nExpect CapturedStderr = yes'
check "stdout and stderr capture works via ctx.newOutput()" 0 "1 passed, 0 failed" output.fact

scenario stray1.fact selftest_stray_file 'Is Marker = a\nExpect Value = yes\nExpect Isolated = a'
scenario stray2.fact selftest_stray_file 'Is Marker = b\nExpect Value = yes\nExpect Isolated = b'
check "scenarios run in isolated directories" 0 "2 passed, 0 failed" stray1.fact stray2.fact
if [ ! -e left_behind.txt ]; then
    echo "ok - nothing is left behind where the suite was run"
else
    echo "not ok - stray files leaked into caller directory"
    failures=$((failures + 1))
fi

check "a missing fact file exits 2" 2 "could not open" no_such.fact
: > empty.fact
check "an empty fact file exits 2" 2 "no scenarios" empty.fact
printf 'Scenario: x\nSpec: s\nCard: selftest_reports\nIs Input = x\nExpct Value = x\n' > typo.fact
check "a misspelled directive exits 2" 2 "not understood" typo.fact
printf 'Scenario: x\nSpec: s\nCard: no_such_card\nExpect Value = x\n' > card.fact
check "an unknown card exits 2" 2 "no card named" card.fact
printf 'Scenario: x\nSpec: s\nCard: selftest_reports\nIs Input = x\n' > none.fact
check "a scenario with no Expect exits 2" 2 "expects nothing" none.fact
printf 'Scenario: x\nCard: selftest_reports\nIs Input = x\nExpect Value = x\n' > nospec.fact
check "a scenario with no Spec exits 2" 2 "cites no spec" nospec.fact
printf 'Scenario: x\nSpec: s\nCard: selftest_reports\nIs Input = x\nExpect Value = x\nExpect Value = y\n' > repeat.fact
check "a repeated key exits 2" 2 "repeated key" repeat.fact
check "no CLI arguments exits 2" 2 "Usage"

if [ "$failures" != 0 ]; then
    echo "The SDD harness is not trustworthy: $failures self-test check(s) failed." >&2
    exit 1
fi
echo "The SDD harness can fail: all 25 self-test checks behaved truthfully."
