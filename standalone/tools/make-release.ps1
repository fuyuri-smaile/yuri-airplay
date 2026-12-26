# Prepares the files of a GitHub release in standalone\dist (called by
# build-installer.bat):
#   YuriAirPlay-Setup.exe, YuriAirPlay-win64.zip  fixed names for the website
#   update.txt                                    read by the in-app updater
param([Parameter(Mandatory)][string]$Version)
$ErrorActionPreference = 'Stop'
$dist = Join-Path $PSScriptRoot '..\dist'
$setup = Join-Path $dist 'YuriAirPlay-Setup.exe'

Copy-Item (Join-Path $dist "YuriAirPlay-Setup-$Version.exe") $setup -Force
Compress-Archive (Join-Path $dist 'YuriAirPlay') (Join-Path $dist 'YuriAirPlay-win64.zip') -Force

$hash = (Get-FileHash $setup -Algorithm SHA256).Hash.ToLower()
$size = (Get-Item $setup).Length
$text = "version=$Version`nsize=$size`nsha256=$hash`n"
[IO.File]::WriteAllText((Join-Path (Resolve-Path $dist) 'update.txt'), $text)
Write-Host $text
