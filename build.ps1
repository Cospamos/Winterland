# Сборка: powershell -ExecutionPolicy Bypass -File build.ps1  ->  dist\WinterlandSetup.exe
#         ... build.ps1 -Store  ->  ещё и dist\Winterland.msix для Microsoft Store (имя и издатель берутся из src\store\identity.json)
# Нужны Visual Studio Build Tools (C++). C# собирается компилятором из .NET Framework, который есть в Windows.
param([switch]$Render, [switch]$Store)      # -Render: проверочная сборка окон (снимок в файл), в dist не попадает
$ErrorActionPreference = 'Stop'; $r = $PSScriptRoot; $b = "$r\build"; $c = "$r\src\common"
New-Item -ItemType Directory -Force $b, "$r\dist" | Out-Null
$net = "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319"; $csc = "$net\csc.exe"
$base = '/nologo', '/target:winexe', '/platform:anycpu', '/optimize+', '/debug-', '/codepage:65001', '/nowarn:1701', "/win32icon:$c\winterland.ico", "/win32manifest:$c\app.manifest",
    "/r:$net\WPF\PresentationFramework.dll", "/r:$net\WPF\PresentationCore.dll", "/r:$net\WPF\WindowsBase.dll", '/r:System.Xaml.dll', '/r:System.Core.dll', '/r:Microsoft.CSharp.dll', '/r:System.IO.Compression.dll',
    "/r:$env:WINDIR\System32\WinMetadata\Windows.ApplicationModel.winmd", "/r:$env:WINDIR\System32\WinMetadata\Windows.Foundation.winmd", '/r:System.Runtime.InteropServices.WindowsRuntime.dll', '/r:System.Runtime.dll',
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

if ($Store) {
    $sdk = Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\bin\10.*\x64\makeappx.exe" | Sort-Object { [version]$_.Directory.Parent.Name } | Select-Object -Last 1 -ExpandProperty DirectoryName
    if (-not $sdk) { throw 'Windows SDK' }
    $id = Get-Content "$r\src\store\identity.json" -Raw | ConvertFrom-Json; $m = "$b\msix"; $ver = (Get-Item $app).VersionInfo.FileVersion
    if (Test-Path $m) { Remove-Item -Recurse -Force $m }
    New-Item -ItemType Directory "$m\images", "$m\assets" | Out-Null
    Copy-Item $app, "$b\WinterlandScene.exe" $m; Copy-Item "$r\assets\*" "$m\assets"; Copy-Item "$r\src\store\images\*" "$m\images"
    $x = [IO.File]::ReadAllText("$r\src\store\AppxManifest.xml").Replace('@NAME@', $id.name).Replace('@PUBLISHER@', $id.publisher).Replace('@DISPLAY@', $id.publisherDisplayName).Replace('@VERSION@', $ver)
    [IO.File]::WriteAllText("$m\AppxManifest.xml", $x)
    # список картинок всех размеров для меню "Пуск" и панели задач
    & "$sdk\makepri.exe" createconfig /cf "$b\pri.xml" /dq en-US /o | Out-Null; if ($LASTEXITCODE) { throw 'makepri config' }
    $c2 = [xml](Get-Content "$b\pri.xml" -Raw); $n = $c2.resources.SelectSingleNode('packaging'); if ($n) { [void]$c2.resources.RemoveChild($n) }; $c2.Save("$b\pri.xml")
    & "$sdk\makepri.exe" new /pr $m /cf "$b\pri.xml" /of "$m\resources.pri" /mn "$m\AppxManifest.xml" /o | Out-Null; if ($LASTEXITCODE) { throw 'makepri' }
    & "$sdk\makeappx.exe" pack /d $m /p "$r\dist\Winterland.msix" /o | Out-File "$b\msix.log"; if ($LASTEXITCODE) { Get-Content "$b\msix.log" -Tail 12; throw 'makeappx' }
    "OK $r\dist\Winterland.msix ($($id.name) $ver)"
}
