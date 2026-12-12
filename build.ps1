[CmdletBinding()]
param(
    [string]$Zig = 'zig',
    [string]$Python = 'python',
    [switch]$RunTests,
    [string]$GameExecutable
)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$build = Join-Path $root 'build'
New-Item -ItemType Directory -Force -Path $build | Out-Null
& $Zig cc -shared -target x86_64-windows-gnu -O2 -Wall -Wextra -Werror -Wno-unused-function (Join-Path $root 'target_deck_native.c') -o (Join-Path $build 'Rake5000TargetDeck.dll') -luser32
if ($LASTEXITCODE -ne 0) { throw 'Target Deck compilation failed.' }

$campaignAsset = 'campaigns/tod_small_blocks_combined.xml'
$campaignOutput = Join-Path (Join-Path $build 'package') $campaignAsset
New-Item -ItemType Directory -Force -Path (Split-Path -Parent $campaignOutput) | Out-Null
Copy-Item -LiteralPath (Join-Path (Join-Path $root 'package') $campaignAsset) -Destination $campaignOutput -Force

if ($RunTests) {
    & $Python (Join-Path $root 'generate_pool.py') --check
    if ($LASTEXITCODE -ne 0) { throw 'Map pool verification failed.' }
    & $Zig cc -shared -target x86_64-windows-gnu -O2 -Wall -Wextra -Wno-unused-function -DTD_NATIVE_ADAPTER (Join-Path $root 'test_intel.c') -o (Join-Path $build 'test_intel.dll')
    if ($LASTEXITCODE -ne 0) { throw 'Policy harness compilation failed.' }
    & $Python (Join-Path $root 'test_intel.py')
    if ($LASTEXITCODE -ne 0) { throw 'Policy tests failed.' }
    $testArgs = @()
    if ($GameExecutable) { $testArgs += $GameExecutable }
    & $Python (Join-Path $root 'test_minimum.py') @testArgs
    if ($LASTEXITCODE -ne 0) { throw 'Daily count tests failed.' }
}
