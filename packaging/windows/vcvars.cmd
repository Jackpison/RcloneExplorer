@rem Visual Studio's compiler for this command window: "call" it before CMake.
@for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do @set "VSDIR=%%i"
@call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat"
