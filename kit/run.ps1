# run.ps1 : measures every *-test.exe next to it with every drawing, in a window of its own, and puts the logs in out\. Touches nothing outside its own folder.
$ErrorActionPreference='Stop'
Add-Type -Namespace K -Name P -MemberDefinition '[DllImport("kernel32.dll")] public static extern uint SetThreadExecutionState(uint f);'
[void][K.P]::SetThreadExecutionState(2147483651) # awake, screen too, for as long as this runs; nothing is changed in the settings
 $here=Split-Path -Parent $MyInvocation.MyCommand.Path; $out="$here\out"; New-Item -ItemType Directory -Force $out | Out-Null
"computer: $((Get-CimInstance Win32_ComputerSystem).Model), $((Get-CimInstance Win32_Processor).Name)" | Out-File "$out\about.txt" -Encoding utf8
Get-CimInstance Win32_VideoController | ForEach-Object { "card: $($_.Name) $($_.CurrentHorizontalResolution)x$($_.CurrentVerticalResolution) $($_.CurrentRefreshRate) Hz, driver $($_.DriverVersion)" } | Out-File "$out\about.txt" -Append -Encoding utf8
"power: $((Get-CimInstance Win32_Battery | Select-Object -First 1).BatteryStatus) (2 is plugged in)" | Out-File "$out\about.txt" -Append -Encoding utf8
$limit = if ($env:KIT_LIMIT) { $env:KIT_LIMIT } else { 240 }
$rounds = if ($env:KIT_ROUNDS) { [int]$env:KIT_ROUNDS } else { 2 }
foreach ($r in 1..$rounds) { foreach ($d in Get-ChildItem "$here\*.slop") { foreach ($e in Get-ChildItem "$here\*-test.exe") {
  $n="$($e.BaseName)-$($d.BaseName)-$r"; $data="$here\data"; if (Test-Path $data) { Remove-Item -Recurse -Force $data }; New-Item -ItemType Directory $data | Out-Null; Copy-Item $d.FullName "$data\autosave.slop"
  (Get-Content "$here\$($d.BaseName).txt") -replace 'SHOT', "$out\$n" | Set-Content "$here\now.txt" -Encoding ascii
  $env:DS_REAL='1'; if (Test-Path "$here\size.txt") { $env:DS_SIZE=(Get-Content "$here\size.txt").Trim() }; $env:DS_DATA=$data; $env:DS_SCRIPT="$here\now.txt"; $p=Start-Process $e.FullName -PassThru; if (-not $p.WaitForExit([int]$limit*1000)) { $p.Kill(); $p.WaitForExit(); Start-Sleep 2; "too long: $n" | Out-File "$out\about.txt" -Append -Encoding utf8 }
  if (Test-Path "$($e.FullName).log") { Move-Item -Force "$($e.FullName).log" "$out\$n.log" }
  "$n $($p.ExitCode)" } } }
Remove-Item -Recurse -Force "$here\data","$here\now.txt" -ErrorAction SilentlyContinue
