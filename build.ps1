# Сборка: powershell -ExecutionPolicy Bypass -File build.ps1  ->  dist\WinterlandSetup.exe
# Нужны Visual Studio Build Tools (C++). C# собирается компилятором из .NET Framework, который есть в Windows.
param([switch]$Render)      # -Render: проверочная сборка окон (снимок в файл), в dist не попадает
$ErrorActionPreference = 'Stop'; $r = $PSScriptRoot; $b = "$r\build"; $c = "$r\src\common"
New-Item -ItemType Directory -Force $b, "$r\dist" | Out-Null
$net = "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319"; $csc = "$net\csc.exe"
$base = '/nologo', '/target:winexe', '/platform:anycpu', '/optimize+', '/debug-', '/codepage:65001', '/nowarn:1701', "/win32icon:$c\winterland.ico", "/win32manifest:$c\app.manifest",
    "/r:$net\WPF\PresentationFramework.dll", "/r:$net\WPF\PresentationCore.dll", "/r:$net\WPF\WindowsBase.dll", '/r:System.Xaml.dll', '/r:System.Core.dll', '/r:Microsoft.CSharp.dll', '/r:System.IO.Compression.dll',
    "/res:$c\banner.jpg,banner.jpg", "/res:$c\logo.png,logo.png"
if ($Render) { $base += '/define:RENDER' }
function Invoke-Csc($o) { & $csc @base @o "$c\Core.cs" "$c\Ui.cs"; if ($LASTEXITCODE) { throw "csc: $LASTEXITCODE" } }
$app = if ($Render) { "$b\Winterland.render.exe" } else { "$b\Winterland.exe" }
Invoke-Csc @("/out:$app", "$r\src\app\App.cs")
if (-not $Render) {
    & "$r\src\scene\build.bat"; if ($LASTEXITCODE) { throw 'scene' }
    $z = "$b\payload.zip"; if (Test-Path $z) { Remove-Item $z }
    Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
    $zip = [IO.Compression.ZipFile]::Open($z, 'Create')
    foreach ($f in @($app, "$b\WinterlandScene.exe")) { [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $f, (Split-Path $f -Leaf)) }
    foreach ($f in Get-ChildItem "$r\assets" -File) { [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $f.FullName, "assets/$($f.Name)") }
    $zip.Dispose()
}
$set = if ($Render) { "$b\WinterlandSetup.render.exe" } else { "$r\dist\WinterlandSetup.exe" }
Invoke-Csc @("/out:$set", "/res:$b\payload.zip,payload.zip", "$r\src\setup\Setup.cs")
"OK $set"
