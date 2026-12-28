# Stage a fresh mod folder. This helper does not launch or modify the game.
[CmdletBinding()]
param([Parameter(Mandatory)][string]$Destination,[switch]$CheckOnly)
$ErrorActionPreference='Stop'
$root = Split-Path -Parent $PSScriptRoot
$runtime = Join-Path $root 'build\Runtime'
$target = [IO.Path]::GetFullPath($Destination)
$parent = Split-Path -Parent $target
$final = Join-Path $target 'Runtime'
if ($final.Length -gt 185 -or $final -match '[^\x20-\x7e]|\]==\]') {
    throw 'Choose a shorter ASCII path compatible with the Lua loader.'
}
$utf8 = [Text.UTF8Encoding]::new($false)
$template = [IO.File]::ReadAllText((Join-Path $root 'src\bootstrap.lua'),$utf8)
if (-not $template.Contains('@RUNTIME@/')) { throw 'Missing bootstrap path marker.' }
$entry = $template.Replace('@RUNTIME@',$final.Replace('\','/'))
$files = @('wing.dll','history-read.dll','quick-start.dll','menu-service.dll','MenuSession.exe','capstone.dll')
$files += @(Get-ChildItem -LiteralPath "$root\src\lua" -File -Filter '*.lua' | ForEach-Object { $_.Name })
$files += @('roster.ini','round.ini','catalog.tsv','audit-room.py','audit-weapons.py')
foreach ($name in $files) {
    $file=Get-Item -LiteralPath (Join-Path $runtime $name) -Force
    if ($file.PSIsContainer -or !$file.Length -or ($file.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
        throw "Missing or unsafe runtime file $name"
    }
}
if ((Get-FileHash -LiteralPath "$runtime\capstone.dll").Hash -ne '651096794B3C3C2A1DF24345E22844A0311FCA56A4F74EA1CFA29107983760E1') {
    throw 'This build requires the x64 Capstone 5.0.6 Windows wheel.'
}
if ($CheckOnly) { Write-Output 'Build and destination checks passed.'; return }
if (Test-Path -LiteralPath $target) { throw 'Destination already exists. Preserve your previous installation first.' }
if (!(Test-Path -LiteralPath $parent -PathType Container)) { throw 'Missing parent directory.' }
$staging = Join-Path $parent ('.solo-stage-'+[guid]::NewGuid().ToString('N'))
[IO.Directory]::CreateDirectory("$staging\Runtime") | Out-Null
[IO.Directory]::CreateDirectory("$staging\Scripts") | Out-Null
foreach ($name in $files) {
    $a=Join-Path $runtime $name
    $b=Join-Path "$staging\Runtime" $name
    [IO.File]::Copy($a,$b,$false)
    if ((Get-FileHash -LiteralPath $a).Hash -ne (Get-FileHash -LiteralPath $b).Hash) {
        throw "Copy failed for $name"
    }
}
[IO.File]::WriteAllText("$staging\Scripts\main.lua",$entry,$utf8)
[IO.File]::WriteAllText("$staging\enabled.txt",'',$utf8)
[IO.Directory]::Move($staging,$target)
Write-Output "Staged SoloTDM in $target"
