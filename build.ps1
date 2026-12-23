# Restores the NuGet packages and builds Skerry.sln for x64.
# Usage: powershell -ExecutionPolicy Bypass -File build.ps1 [-Configuration Release]
param(
    [ValidateSet('Debug', 'Release')]
    [string]$Configuration = 'Debug'
)

$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\scripts\VisualStudio.ps1"

Invoke-MSBuild -Project "$PSScriptRoot\Skerry.sln" -Configuration $Configuration
Write-Host "Build succeeded ($Configuration)." -ForegroundColor Green
