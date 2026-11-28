param(
  [string]$Runtime = "$env:LOCALAPPDATA\Mite\mite-runtime"
)

$ErrorActionPreference = 'Continue'
$mite = Join-Path $Runtime 'mite.exe'
$analyze = Join-Path $Runtime 'mite-analyze.exe'

if (-not (Test-Path $mite) -or -not (Test-Path $analyze)) {
  Write-Error "Runtime not found in $Runtime"
  exit 2
}

$tests = Get-ChildItem -Path $PSScriptRoot -Recurse -Filter '*.mite' -File | Sort-Object FullName
$failed = 0
$passed = 0

foreach ($test in $tests) {
  $source = Get-Content -Path $test.FullName -Raw
  $expectAnalyzeError = $source -match '(?m)^\s*--\s*expect:\s*analyze-error\b'
  $expectedAnalyzeLine = 0
  if ($source -match '(?m)^\s*--\s*expect:\s*analyze-error\s+line\s+(\d+)\b') {
    $expectedAnalyzeLine = [int]$matches[1]
  }
  $expectRunError = $source -match '(?m)^\s*--\s*expect:\s*run-error\b'
  $expectedWarning = $null
  if ($source -match '(?m)^\s*--\s*expect:\s*warning\s+(.+?)\s*$') {
    $expectedWarning = $matches[1]
  }

  $ok = $true
  $details = @()

  if ($expectAnalyzeError) {
    $out = & $analyze $test.FullName 2>&1 | Out-String
    if ($LASTEXITCODE -eq 0) {
      $ok = $false
      $details += 'expected analyze to fail, but it passed'
    } else {
      $details += 'analyze failed as expected'
      if ($expectedAnalyzeLine -gt 0) {
        $lineMatch = [regex]::Match($out, '\((\d+),\d+\):\s*\r?\n(?:Type|Syntax)Error:')
        $actualAnalyzeLine = if ($lineMatch.Success) { [int]$lineMatch.Groups[1].Value } else { 0 }
        if ($actualAnalyzeLine -ne $expectedAnalyzeLine) {
          $ok = $false
          $details += "expected analyzer error line $expectedAnalyzeLine, got $actualAnalyzeLine"
          $details += $out.Trim()
        } else {
          $details += "error line $expectedAnalyzeLine"
        }
      }
    }
  } elseif ($expectRunError) {
    $out = & $mite $test.FullName 2>&1 | Out-String
    if ($LASTEXITCODE -eq 0) {
      $ok = $false
      $details += 'expected run to fail, but it passed'
    } else {
      $details += 'run failed as expected'
    }
  } else {
    $out = & $mite $test.FullName 2>&1 | Out-String
    if ($LASTEXITCODE -ne 0) {
      $ok = $false
      $details += 'run failed'
      $details += $out.Trim()
    }

    $aout = & $analyze $test.FullName 2>&1 | Out-String
    if ($LASTEXITCODE -ne 0) {
      $ok = $false
      $details += 'analyze failed'
      $details += $aout.Trim()
    }
    if ($expectedWarning -and $aout -notmatch [regex]::Escape($expectedWarning)) {
      $ok = $false
      $details += "expected analyzer warning '$expectedWarning'"
      $details += $aout.Trim()
    }
  }

  $name = $test.FullName.Substring($PSScriptRoot.Length + 1)
  if ($ok) {
    $passed++
    Write-Output "PASS $name - $($details -join '; ')"
  } else {
    $failed++
    Write-Output "FAIL $name - $($details -join '; ')"
  }
}

Write-Output ""
Write-Output "TOTAL $($tests.Count)  PASS $passed  FAIL $failed"
if ($failed -eq 0) { exit 0 } else { exit 1 }
