# Builds Skerry from scratch and puts everything it needs into one folder and a zip file.
# Usage: powershell -ExecutionPolicy Bypass -File package.ps1
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\scripts\VisualStudio.ps1"

# A flavor of its own, so that no files of earlier builds end up in the package.
$flavor = 'Package'
$output = "$PSScriptRoot\build\$flavor"
foreach ($old in $output, "$PSScriptRoot\build\obj\$flavor") {
    if (Test-Path $old) { Remove-Item -Recurse -Force $old }
}
Invoke-MSBuild -Project "$PSScriptRoot\src\Skerry.App\Skerry.App.vcxproj" -Configuration 'Release' -Properties "-p:SkerryFlavor=$flavor"

$folder = "$output\Skerry"
Copy-Item -Recurse "$output\Skerry.App" $folder
# Only needed for linking and debugging.
Remove-Item "$folder\*" -Include '*.pdb', '*.lib', '*.exp', '*.ilk'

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

# The names of everything that belongs to Skerry. An update replaces these files and leaves all others alone.
$list = "$folder\package-contents.txt"
$names = @(Get-ChildItem $folder -Force | ForEach-Object Name) + 'package-contents.txt'
# UTF-8 without BOM, unlike Set-Content.
[System.IO.File]::WriteAllLines($list, $names)

$version = (Get-Item "$folder\Skerry.exe").VersionInfo.ProductVersion
$zip = "$output\Skerry-$version-x64.zip"
# Not Compress-Archive: it writes backslashes into the paths, which violates the zip format.
& "$env:SystemRoot\System32\tar.exe" -a -cf $zip -C $output 'Skerry'
if ($LASTEXITCODE -ne 0) { throw "Creating the zip file failed (exit code $LASTEXITCODE)." }
Write-Host "Program folder: $folder" -ForegroundColor Green
Write-Host "Zip file:       $zip" -ForegroundColor Green
