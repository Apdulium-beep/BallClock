$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$release=Join-Path $root 'releases\2.0'
$windows=Join-Path $release 'windows'
$publish=Join-Path $root 'publish\BallClock'
New-Item -ItemType Directory -Force $release,$windows,(Join-Path $windows 'qt_app') | Out-Null
# Read only the installed dependency directory; never replace a running EXE/DLL.
Get-ChildItem (Join-Path $root 'qt_app') | ForEach-Object {Copy-Item -LiteralPath $_.FullName -Destination (Join-Path $windows 'qt_app') -Recurse -Force}
Copy-Item -LiteralPath (Join-Path $root 'build\qt\BallClockController.exe'),(Join-Path $root 'build\qt\clockengine.dll') -Destination (Join-Path $windows 'qt_app') -Force
Copy-Item -LiteralPath (Join-Path $root 'launcher.exe'),(Join-Path $root 'AP-SECURITY.md') -Destination $windows -Force
Copy-Item -LiteralPath (Join-Path $publish 'LICENSES.md'),(Join-Path $publish 'licenses') -Destination $windows -Recurse -Force
Copy-Item -LiteralPath (Join-Path $root 'android\BallClock.apk') -Destination (Join-Path $root 'android\BallClock-2.0.apk') -Force
Copy-Item -LiteralPath (Join-Path $root 'android\BallClock-2.0.apk') -Destination (Join-Path $release 'BallClock-2.0.apk') -Force
Copy-Item -LiteralPath (Join-Path $root 'firmware\firmware.bin') -Destination (Join-Path $release 'BallClock-ESP8266-2.0.bin') -Force
Copy-Item -LiteralPath (Join-Path $root 'firmware\firmware.bin') -Destination (Join-Path $root 'firmware\BallClock-ESP8266-2.0.bin') -Force
Copy-Item -LiteralPath (Join-Path $root 'AP-SECURITY.md') -Destination $release -Force
$zip=Join-Path $release 'BallClock-PC-2.0-Windows-x64.zip'
Compress-Archive -Path (Join-Path $windows '*') -DestinationPath $zip -CompressionLevel Optimal -Force
$assets=@('BallClock-2.0.apk','BallClock-ESP8266-2.0.bin','BallClock-PC-2.0-Windows-x64.zip','AP-SECURITY.md')
$lines=foreach($asset in $assets){$file=Join-Path $release $asset;((Get-FileHash $file -Algorithm SHA256).Hash.ToLower()+'  '+$asset)}
[IO.File]::WriteAllLines((Join-Path $release 'SHA256SUMS.txt'),$lines,[Text.Encoding]::ASCII)
# Promote only an explicit public allowlist. Never copy backups, .pio, logs,
# local profiles, signing material, or device flash dumps.
Get-ChildItem (Join-Path $root 'source') | ForEach-Object {Copy-Item -LiteralPath $_.FullName -Destination (Join-Path $publish 'source') -Recurse -Force}
foreach($dir in @('src','test','tools')){Copy-Item -LiteralPath (Join-Path $root ('firmware\'+$dir)) -Destination (Join-Path $publish 'firmware') -Recurse -Force}
foreach($name in @('platformio.ini','README.md','NOTICE-BallClock-MIT.txt','USB_PROTOCOL.md','firmware.bin')){Copy-Item -LiteralPath (Join-Path $root ('firmware\'+$name)) -Destination (Join-Path $publish ('firmware\'+$name)) -Force}
Get-ChildItem (Join-Path $root 'api') -File | ForEach-Object {Copy-Item -LiteralPath $_.FullName -Destination (Join-Path $publish 'api') -Force}
Get-ChildItem (Join-Path $windows 'qt_app') | ForEach-Object {Copy-Item -LiteralPath $_.FullName -Destination (Join-Path $publish 'qt_app') -Recurse -Force}
foreach($name in @('build.cmd','build-firmware.cmd','build-android.cmd','AP-SECURITY.md','INTERNET.md','README.txt','launcher.exe')){Copy-Item -LiteralPath (Join-Path $root $name) -Destination (Join-Path $publish $name) -Force}
Get-ChildItem (Join-Path $root 'build') -Filter '*.cmd' -File | ForEach-Object {Copy-Item -LiteralPath $_.FullName -Destination (Join-Path $publish 'build') -Force}
Copy-Item -LiteralPath (Join-Path $release 'BallClock-2.0.apk') -Destination $publish -Force
Copy-Item -LiteralPath (Join-Path $release 'SHA256SUMS.txt') -Destination (Join-Path $publish 'docs\SHA256SUMS-2.0.txt') -Force
Write-Output 'Release assets:'
$lines
