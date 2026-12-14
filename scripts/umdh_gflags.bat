@echo off
rem Ukljucuje ili iskljucuje pamcenje stack trace-a alokacija (+ust) za program,
rem sto je potrebno da bi UMDH mogao da pokaze ko je alocirao memoriju.
rem Mora se pokrenuti kao Administrator. Vazi za sva sledeca pokretanja programa.
rem
rem Upotreba: umdh_gflags.bat <ime.exe> ukljuci|iskljuci
rem Primer:   umdh_gflags.bat TestServer.exe ukljuci
setlocal
set "DBG=%ProgramFiles(x86)%\Windows Kits\10\Debuggers\x64"
if defined DBG_DIR set "DBG=%DBG_DIR%"

if "%~1"=="" goto :upotreba
if not exist "%DBG%\gflags.exe" goto :nema_alata

if /i "%~2"=="ukljuci" goto :ukljuci
if /i "%~2"=="iskljuci" goto :iskljuci
goto :upotreba

:ukljuci
"%DBG%\gflags.exe" /i %~1 +ust
exit /b %ERRORLEVEL%

:iskljuci
"%DBG%\gflags.exe" /i %~1 -ust
exit /b %ERRORLEVEL%

:upotreba
echo Upotreba: umdh_gflags.bat ^<ime.exe^> ukljuci^|iskljuci
exit /b 1

:nema_alata
echo Nema "%DBG%\gflags.exe".
echo Instaliraj "Debugging Tools for Windows" (Windows SDK installer, opcija
echo "Debugging Tools for Windows") ili postavi DBG_DIR na folder gde je gflags.exe.
exit /b 1
