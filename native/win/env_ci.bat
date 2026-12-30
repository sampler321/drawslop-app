@rem What a computer of the build service has of Visual Studio, in place of tools\env.bat.
@for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath`) do @call "%%i\VC\Auxiliary\Build\vcvars64.bat" >nul
