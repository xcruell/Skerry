# Builds Skerry from scratch and puts everything it needs into one folder, a zip file and a single program.
# Usage: powershell -ExecutionPolicy Bypass -File package.ps1
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\scripts\VisualStudio.ps1"
. "$PSScriptRoot\scripts\SingleProgram.ps1"

# A flavor of its own, so that no files of earlier builds end up in the package.
$flavor = 'Package'
$output = "$PSScriptRoot\build\$flavor"
foreach ($old in $output, "$PSScriptRoot\build\obj\$flavor") {
    if (Test-Path $old) { Remove-Item -Recurse -Force $old }
}
foreach ($name in 'Skerry.App', 'Skerry.Launcher') {
    Invoke-MSBuild -Project "$PSScriptRoot\src\$name\$name.vcxproj" -Configuration 'Release' -Properties "-p:SkerryFlavor=$flavor"
}

# The program folder contains only a small Skerry.exe and the folder app with everything else.
$root = "$output\Skerry"
$folder = "$root\app"
New-Item -ItemType Directory $root | Out-Null
Copy-Item "$output\Skerry.Launcher\Skerry.exe" $root
Copy-Item -Recurse "$output\Skerry.App" $folder
# Only needed for linking and debugging.
Remove-Item "$folder\*" -Include '*.pdb', '*.lib', '*.exp', '*.ilk'
# Belongs to a restart function of the Windows App SDK that Skerry does not use.
Remove-Item "$folder\RestartAgent.exe"
# WinUI brings its own texts in more than 80 languages, each in a folder that Windows expects right here. Only
# those that Skerry speaks are needed, see Language.cpp. The names are also the tags there.
$languages = 'de-DE', 'en-us', 'es-ES', 'fr-FR', 'it-IT', 'ja-JP', 'ko-KR', 'pt-BR', 'ru-RU', 'zh-CN'
foreach ($language in $languages) {
    if (-not (Test-Path "$folder\$language\*.dll.mui")) { throw "WinUI has no texts for $language." }
}
Get-ChildItem $folder -Directory |
    Where-Object { $_.Name -notin $languages -and (Test-Path "$($_.FullName)\*.dll.mui") } |
    Remove-Item -Recurse

# Other computers may lack the C++ runtime.
$runtime = @(Get-ChildItem "$(Get-VisualStudioPath)\VC\Redist\MSVC\*\x64\Microsoft.VC145.CRT" -Directory | Sort-Object FullName)
if ($runtime.Count -eq 0) { throw 'The C++ runtime (Microsoft.VC145.CRT) was not found in Visual Studio.' }
Copy-Item "$($runtime[-1].FullName)\*.dll" $folder

# The icon licenses are already there. These belong to the libraries.
$licenses = @{
    'microsoft.windows.cppwinrt\*\LICENSE'                    = 'LICENSE-cppwinrt.txt'
    'microsoft.windows.implementationlibrary\*\LICENSE'       = 'LICENSE-wil.txt'
    'microsoft.windowsappsdk.winui\*\license.txt'             = 'LICENSE-windows-app-sdk.txt'
    'microsoft.windowsappsdk.winui\*\NOTICE.txt'              = 'NOTICE-winui.txt'
    'microsoft.windowsappsdk.base\*\NOTICE.txt'               = 'NOTICE-windows-app-sdk.txt'
    'microsoft.web.webview2\*\LICENSE.txt'                    = 'LICENSE-webview2.txt'
    'microsoft.web.webview2\*\NOTICE.txt'                     = 'NOTICE-webview2.txt'
}
foreach ($license in $licenses.GetEnumerator()) {
    $source = @(Get-Item "$PSScriptRoot\packages\$($license.Key)" | Sort-Object FullName)
    if ($source.Count -eq 0) { throw "License not found: $($license.Key)" }
    Copy-Item $source[-1].FullName "$folder\licenses\$($license.Value)"
}

# The names of everything in the program folder that belongs to Skerry. An update replaces these files and leaves all others alone.
$list = "$folder\package-contents.txt"
$names = @(Get-ChildItem $root -Force | ForEach-Object Name)
# UTF-8 without BOM, unlike Set-Content.
[System.IO.File]::WriteAllLines($list, $names)

$version = (Get-Item "$folder\Skerry.exe").VersionInfo.ProductVersion
$zip = "$output\Skerry-$version-x64.zip"
# Not Compress-Archive: it writes backslashes into the paths, which violates the zip format.
& "$env:SystemRoot\System32\tar.exe" -a -cf $zip -C $output 'Skerry'
if ($LASTEXITCODE -ne 0) { throw "Creating the zip file failed (exit code $LASTEXITCODE)." }
$single = "$output\Skerry-$version-x64.exe"
New-SingleProgram -Folder $root -Version $version -Program $single
Write-Host "Program folder: $root" -ForegroundColor Green
Write-Host "Zip file:       $zip" -ForegroundColor Green
Write-Host "Single program: $single" -ForegroundColor Green
