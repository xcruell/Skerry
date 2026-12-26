# Lets this version of Skerry use the newest Slipway on GitHub. Commit the change of external/Slipway afterwards.
# Usage: powershell -ExecutionPolicy Bypass -File scripts\UpdateSlipway.ps1
$ErrorActionPreference = 'Stop'
$repository = Split-Path $PSScriptRoot
$working = Join-Path (Split-Path $repository) 'Slipway'
if (Test-Path "$working\.git") {
    # CLAUDE.md is only for working on Slipway, and may stay on this computer.
    if (& git -C $working status --porcelain -- . ':!CLAUDE.md') { throw "Slipway has changes that are not committed yet." }
    & git -C $working fetch --quiet
    if ($LASTEXITCODE -ne 0) { throw "Asking GitHub for Slipway failed (exit code $LASTEXITCODE)." }
    if (& git -C $working log '@{upstream}..HEAD' --oneline) { throw "Slipway has commits that are not pushed yet." }
}
& git -C $repository submodule update --init --remote external/Slipway
if ($LASTEXITCODE -ne 0) { throw "Updating Slipway failed (exit code $LASTEXITCODE)." }
& git -C $repository add external/Slipway
if ($LASTEXITCODE -ne 0) { throw "Staging Slipway failed (exit code $LASTEXITCODE)." }
Write-Host "Skerry now uses Slipway $(& git -C "$repository\external\Slipway" log -1 --format='%h %s')." -ForegroundColor Green
