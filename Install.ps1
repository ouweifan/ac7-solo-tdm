# The UE4SS loader must already be installed. Never replace another mod/profile.
[CmdletBinding()]
param([Parameter(Mandatory)][string]$GameDirectory,[switch]$CheckOnly)
$ErrorActionPreference='Stop'
$game = (Get-Item -LiteralPath $GameDirectory -Force).FullName
$loader = Join-Path $game 'ue4ss'
$mods = Join-Path $loader 'Mods'
$target = Join-Path $mods 'SoloTDM'
function Assert-PlainItem([string]$Path) {
    $item=Get-Item -LiteralPath $Path -Force
    if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Unexpected link at $Path" }
}
function Assert-GameClosed {
    if (Get-Process -Name Ace7Game -ErrorAction SilentlyContinue) { throw 'Exit AC7 first.' }
}
function Assert-Binary([string]$Path,[string]$Expected) {
    Assert-PlainItem $Path
    if ((Get-FileHash -LiteralPath $Path).Hash -ne $Expected) { throw "Unsupported version of $Path" }
}
Assert-GameClosed
foreach ($path in @($game,$loader,$mods,"$loader\UE4SS-settings.ini")) { Assert-PlainItem $path }
Assert-Binary "$game\Ace7Game.exe" 'C7DA97F5F8A807D4F1264ADBB074146FCFFE9BDC2FFA98791B822CD28E558F4F'
Assert-Binary "$loader\UE4SS.dll" '7C6219D0B13B7FCFFCE59F5B62111A783EB64E02B206DBF8D43517E7EB540ACD'
Assert-Binary "$game\dwmapi.dll" 'EA3CDBB755DD61B9F4DE70590B78A15974BE65BA5FB3837EA2E1799D78D4C116'
$settings = Get-Content -LiteralPath "$loader\UE4SS-settings.ini" -Raw
foreach ($pair in @('EnableDumping = 1','FullMemoryDump = 0')) {
    $key=($pair -split ' ')[0]
    if ([regex]::Matches($settings,"(?im)^\s*$key\s*=").Count -ne 1 -or $settings -notmatch "(?m)^$pair\r?$") {
        throw "Check UE4SS-settings.ini. The tested setting is $pair"
    }
}
& "$PSScriptRoot\tools\Stage.ps1" -Destination $target -CheckOnly
if ($CheckOnly) {
    if (Test-Path -LiteralPath $target) { Write-Warning 'Existing SoloTDM found. Installation would stop without replacing it.' }
    Write-Output 'Game and loader checks passed. No changes made.'
    return
}
if (Test-Path -LiteralPath $target) { throw 'SoloTDM already exists. Move the old folder outside Mods first.' }
$profile=[Environment]::GetFolderPath('LocalApplicationData')
$saveRoot=Join-Path $profile 'BANDAI NAMCO Entertainment\ACE COMBAT 7\SaveGames'
$saves=@(Get-ChildItem -LiteralPath $saveRoot -Directory | ForEach-Object {
    $p=Join-Path $_.FullName 'ACE7Save.sav'
    if (Test-Path -LiteralPath $p -PathType Leaf) { Get-Item -LiteralPath $p }
})
if ($saves.Count -ne 1 -or !$saves[0].Length) { throw 'Expected one nonempty AC7 save. No changes made.' }
$source=$saves[0].FullName
Assert-PlainItem $source
$before=(Get-FileHash -LiteralPath $source).Hash
$backup=Join-Path $profile ('AC7SoloTDM\backups\install-'+(Get-Date -Format 'yyyyMMdd-HHmmss-fff'))
[IO.Directory]::CreateDirectory($backup) | Out-Null
Assert-PlainItem $backup
[IO.File]::Copy($source,"$backup\ACE7Save.sav",$false)
if ((Get-FileHash -LiteralPath "$backup\ACE7Save.sav").Hash -ne $before -or
    (Get-FileHash -LiteralPath $source).Hash -ne $before) { throw 'Backup verification failed.' }
Write-Output "Verified save backup in $backup"
Assert-GameClosed
& "$PSScriptRoot\tools\Stage.ps1" -Destination $target
Write-Output 'Check Mods\mods.txt for conflicting SoloTDM entries. Launch AC7 from Steam and press F6.'
