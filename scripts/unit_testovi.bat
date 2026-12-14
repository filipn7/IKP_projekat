@echo off
rem Pokrece sve jedinicne testove (Release, x64).
rem Izlazni kod 0 znaci da su svi testovi prosli.
setlocal
set "BIN=%~dp0..\x64\Release"

if not exist "%BIN%\UnitTests.exe" goto :nema_exe

"%BIN%\UnitTests.exe"
exit /b %ERRORLEVEL%

:nema_exe
echo Nema "%BIN%\UnitTests.exe". Prvo uradi Build (Release, x64).
exit /b 1
