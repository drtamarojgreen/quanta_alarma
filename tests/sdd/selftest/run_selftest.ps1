param(
    [Parameter(Mandatory = $true)]
    [string]$RunnerPath
)

$ErrorActionPreference = "Continue"
$runner = (Resolve-Path $RunnerPath).Path
$work = Join-Path ([System.IO.Path]::GetTempPath()) ("quanta_sdd_selftest_" + [System.Guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Path $work | Out-Null
$origDir = Get-Location
Set-Location $work
$failures = 0

function Write-Scenario([string]$file, [string]$card, [string[]]$lines) {
    $all = @("Scenario: under test", "Spec: self-test", "Card: $card") + $lines
    [System.IO.File]::WriteAllText((Join-Path $work $file), ($all -join "`n") + "`n")
}

function Invoke-Check([string]$what, [int]$expectedExit, [string]$expectedText, [string[]]$cliArgs) {
    $out = (& $runner @cliArgs 2>&1 | Out-String)
    $code = $LASTEXITCODE
    if ($code -ne $expectedExit -or -not $out.Contains($expectedText)) {
        Write-Host "not ok - ${what}: exit $code, expected $expectedExit and [$expectedText], got:"
        Write-Host $out
        $script:failures++
    } else {
        Write-Host "ok - $what"
    }
}

try {
    Write-Scenario "right.fact" "selftest_reports" @("Is Input = x", "Expect Value = x")
    Invoke-Check "a true expectation passes" 0 "1 passed, 0 failed" @("right.fact")

    Write-Scenario "wrong.fact" "selftest_reports" @("Is Input = x", "Expect Value = y")
    Invoke-Check "a false expectation fails" 1 "expected [y], got [x]" @("wrong.fact")

    Write-Scenario "abort.fact" "selftest_crash" @("Expect Value = reached")
    Invoke-Check "an abort fails even after passing checks" 1 "CRASHED" @("abort.fact")

    Write-Scenario "segv.fact" "selftest_segfault" @("Expect Value = reached")
    Invoke-Check "a segfault fails cleanly" 1 "CRASHED" @("segv.fact", "right.fact")
    Invoke-Check "the run continues past a crash" 1 "1 passed, 1 failed" @("segv.fact", "right.fact")

    Write-Scenario "hang.fact" "selftest_hang" @("Timeout: 1", "Expect Value = reached")
    Invoke-Check "a hang fails on timeout" 1 "HUNG" @("hang.fact")

    Write-Scenario "throw.fact" "selftest_throw" @("Expect Value = reached")
    Invoke-Check "an uncaught exception fails" 1 "threw an exception: deliberate" @("throw.fact")

    Write-Scenario "exit.fact" "selftest_exit" @("Expect Value = reached")
    Invoke-Check "exiting early fails even with status 0" 1 "stopped early" @("exit.fact")

    Write-Scenario "unused.fact" "selftest_reports" @("Is Input = x", "Is Ignored = z", "Expect Value = x")
    Invoke-Check "a fact the card never reads fails" 1 "fact never used: Ignored" @("unused.fact")

    Write-Scenario "unevaluated.fact" "selftest_reports" @("Is Input = x", "Expect Value = x", "Expect Other = y")
    Invoke-Check "an expectation never evaluated fails" 1 "expectation never evaluated: Other" @("unevaluated.fact")

    Write-Scenario "nothing.fact" "selftest_nothing" @("Expect Value = x")
    Invoke-Check "a no-op card fails" 1 "expectation never evaluated: Value" @("nothing.fact")

    Write-Scenario "missing_fact.fact" "selftest_reports" @("Expect Value =")
    Invoke-Check "asking for an absent fact fails" 1 "does not give: Input" @("missing_fact.fact")

    Write-Scenario "double_rep.fact" "selftest_double_report" @("Is Input = x", "Expect Value = x")
    Invoke-Check "reporting an expectation twice fails" 1 "card reported twice: Value" @("double_rep.fact")

    Write-Scenario "unexpected_rep.fact" "selftest_unexpected_report" @("Is Input = x", "Expect Value = x")
    Invoke-Check "reporting an unexpected key fails" 1 "does not expect: BonusUnlisted" @("unexpected_rep.fact")

    Write-Scenario "output.fact" "selftest_output" @("Is StdoutMsg = hello-out", "Is StderrMsg = hello-err", "Expect CapturedStdout = yes", "Expect CapturedStderr = yes")
    Invoke-Check "stdout and stderr capture works via ctx.newOutput()" 0 "1 passed, 0 failed" @("output.fact")

    Write-Scenario "stray1.fact" "selftest_stray_file" @("Is Marker = a", "Expect Value = yes", "Expect Isolated = a")
    Write-Scenario "stray2.fact" "selftest_stray_file" @("Is Marker = b", "Expect Value = yes", "Expect Isolated = b")
    Invoke-Check "scenarios run in isolated directories" 0 "2 passed, 0 failed" @("stray1.fact", "stray2.fact")
    if (-not (Test-Path (Join-Path $work "left_behind.txt"))) {
        Write-Host "ok - nothing is left behind where the suite was run"
    } else {
        Write-Host "not ok - stray files leaked into caller directory"
        $failures++
    }

    Invoke-Check "a missing fact file exits 2" 2 "could not open" @("no_such.fact")
    [System.IO.File]::WriteAllText((Join-Path $work "empty.fact"), "")
    Invoke-Check "an empty fact file exits 2" 2 "no scenarios" @("empty.fact")
    [System.IO.File]::WriteAllText((Join-Path $work "typo.fact"), "Scenario: x`nSpec: s`nCard: selftest_reports`nIs Input = x`nExpct Value = x`n")
    Invoke-Check "a misspelled directive exits 2" 2 "not understood" @("typo.fact")
    [System.IO.File]::WriteAllText((Join-Path $work "card.fact"), "Scenario: x`nSpec: s`nCard: no_such_card`nExpect Value = x`n")
    Invoke-Check "an unknown card exits 2" 2 "no card named" @("card.fact")
    [System.IO.File]::WriteAllText((Join-Path $work "none.fact"), "Scenario: x`nSpec: s`nCard: selftest_reports`nIs Input = x`n")
    Invoke-Check "a scenario with no Expect exits 2" 2 "expects nothing" @("none.fact")
    [System.IO.File]::WriteAllText((Join-Path $work "nospec.fact"), "Scenario: x`nCard: selftest_reports`nIs Input = x`nExpect Value = x`n")
    Invoke-Check "a scenario with no Spec exits 2" 2 "cites no spec" @("nospec.fact")
    [System.IO.File]::WriteAllText((Join-Path $work "repeat.fact"), "Scenario: x`nSpec: s`nCard: selftest_reports`nIs Input = x`nExpect Value = x`nExpect Value = y`n")
    Invoke-Check "a repeated key exits 2" 2 "repeated key" @("repeat.fact")
    Invoke-Check "no CLI arguments exits 2" 2 "Usage" @()
} finally {
    Set-Location $origDir
    Remove-Item -Recurse -Force $work -ErrorAction SilentlyContinue
}

if ($failures -ne 0) {
    Write-Error "The SDD harness is not trustworthy: $failures self-test check(s) failed."
    exit 1
}
Write-Host "The SDD harness can fail: all 25 self-test checks behaved truthfully."
exit 0
