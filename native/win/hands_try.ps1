# hands_try.ps1 PROGRAM HANDS PEN ROOM : what people do with the window of a test copy. Its size is changed while the mouse draws, it is put away and comes back, files are dropped on it and opened from outside,
# Windows logs off, and a pen and fingers draw. PROGRAM has "-test" in its name; HANDS is native/handtest.cpp, PEN is native/pentest.cpp, both made into programs. What is drawn has to be in the drawing each time.
param($exe,$hands,$pen,$room)
$script:bad=0; function ok($what,$t){ if($t){"  ok   $what"}else{"  WRONG $what"; $script:bad++; if(Test-Path "$exe.log"){ Get-Content "$exe.log" -Tail 12 | % { "       $_" } } } }
function fresh($n){ $d="$room\$n"; mkdir -Force $d | out-null; $env:DS_DATA=$d; Remove-Item "$exe.log" -EA 0; $d }
function lines($d){ $f="$d\autosave.slop"; if(!(Test-Path $f)){ return -1 }; $n=0; foreach($l in (Get-Content -Raw $f | ConvertFrom-Json).doc.layers){ $n+=@($l.items).Count }; $n }
function good($what){ ok "$what, and every picture was finished" (!(Select-String -Path "$exe.log" -Pattern 'not finished|not painted|no memory|failed' -Quiet)) }
$env:DS_SCRIPT=$null; $env:DS_BACK='1'
'1 another size while the mouse draws, put away, back'; $d=fresh 'size'
& $hands $exe start - wait 4000 down 300 300 move 320 310 move 340 320 size 800 700 wait 300 move 400 340 move 440 360 size 980 720 wait 300 move 480 300 up 480 300 wait 800 min wait 800 back wait 800 down 300 450 move 340 460 move 380 455 move 420 470 up 420 470 wait 1500 close
ok "two lines: $(lines $d)" ((lines $d) -eq 2); good 'drawn'
'2 files that are dropped, and opened from outside'; $d=fresh 'files'; Copy-Item "$room\size\autosave.slop" "$room\from elsewhere.slop"; Copy-Item "$env:WINDIR\Fonts\arial.ttf" "$room\Some font.ttf"
Add-Type -A System.Drawing; $b=New-Object Drawing.Bitmap 90,60; $b.Save("$room\picture.png"); $b.Save("$room\picture.tif",[Drawing.Imaging.ImageFormat]::Tiff); [IO.File]::WriteAllText("$room\Mine.gpl","GIMP Palette`nName: Mine`n#`n255 0 0 red`n0 255 0 green`n")
& $hands $exe start - wait 4000 drop "$room\Some font.ttf" wait 2500 drop "$room\picture.tif" wait 2500 drop "$room\Mine.gpl" wait 2500 again "$room\from elsewhere.slop" wait 3000 title close
ok 'the font is there' ([bool](Get-ChildItem $d -Recurse -Filter *.ttf)); ok 'the picture is there' ([bool](Get-ChildItem "$d\Photos" -EA 0)); ok 'the palette is there' ([bool](Get-ChildItem $d -Recurse -File | ? { $_.Length -lt 200kb } | Select-String -SimpleMatch 'Mine' -List)); ok "the drawing is open: $(lines $d) lines" ((lines $d) -eq 2)
'3 Windows logs off'; $d=fresh 'off'; & $hands $exe start - wait 4000 down 300 300 move 340 310 move 380 330 up 400 340 wait 300 leave wait 500 kill; ok "the line is kept: $(lines $d)" ((lines $d) -eq 1); & $hands $exe start - wait 4000 close; ok 'it is not called a crash' (!(Test-Path "$d\crashes.txt"))
# Not the side of a hand (4 of pentest): Windows hands that on from a program as fingers that lift, with no word that it took them back.
'4 a pen and fingers'; Remove-Item env:DS_BACK; try { Set-DisplayResolution -Width 1920 -Height 1080 -Force } catch { "  the screen stays as it is: $_" }; $d=fresh 'pen'; [IO.File]::WriteAllText("$d\window.txt","0 0 1700 1000 0")
$p=Start-Process $exe -PassThru; sleep 7; $r=@(); function hand($k,$n,$what){ $q=Start-Process $pen "500 400 120 $k" -PassThru -Wait; $script:r+=$q.ExitCode; foreach($i in 1..24){ sleep -m 500; $m=lines $d; if($m -eq $n -and $i -gt 7){ break } }; if(!$q.ExitCode){ ok "$what`: $m lines" ($m -eq $n) } }
hand 0 1 'a line with the pen'; if($r[0]){ "  no pen can be played here ($($r[0]))" } else { hand 0 2 'a second one'; hand 3 1 'two fingers tap: one taken back'; hand 5 2 'three fingers tap: there again'; hand 2 2 'two fingers zoom and turn'; hand 8 2 'the pen only hovers' }; & $hands $exe wait 1 >$null; $null=$p.CloseMainWindow(); ok 'closed' ($p.WaitForExit(15000)); if(!$r[0]){ "    answers $r"; good 'drawn'
 $f=(Get-Content -Raw "$d\autosave.slop"); ok 'the pen presses' ($f -match '"w":0\.[0-9]') }
Get-Process Drawslop-test -EA 0 | Stop-Process
if($script:bad){ "$($script:bad) WRONG"; exit 1 } else { 'ALL OK' }
