$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$output=Join-Path $root 'build\android-host'
New-Item -ItemType Directory -Force $output | Out-Null
$sources=@('WifiLeasePolicy','ApPasswordPolicy','AdaptiveLayout','ClockFrame','FrameInterpolator') | ForEach-Object {Join-Path $PSScriptRoot ('java\local\ballclock\controller\'+$_+'.java')}
$tests=@('WifiLeasePolicyTest','ApPasswordPolicyTest','AdaptiveLayoutTest','ClockFrameTest','FrameInterpolatorTest')
$testSources=$tests | ForEach-Object {Join-Path $PSScriptRoot ('tests\'+$_+'.java')}
& javac.exe -encoding UTF-8 --release 8 -d $output @sources @testSources
if($LASTEXITCODE -ne 0){throw 'Android host tests did not compile'}
foreach($test in $tests){& java.exe -cp $output ('local.ballclock.controller.'+$test);if($LASTEXITCODE -ne 0){throw ('Failed: '+$test)}}
