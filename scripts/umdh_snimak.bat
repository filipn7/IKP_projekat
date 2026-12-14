@echo off
rem Pravi UMDH snimak svih zivih alokacija pokrenutog procesa.
rem Rezultat: rezultati\umdh_<naziv>.txt
rem
rem Upotreba: umdh_snimak.bat <ime.exe> <naziv snimka>
rem Primer:   umdh_snimak.bat TestServer.exe pre
rem           umdh_snimak.bat TestServer.exe posle
setlocal
set "DBG=%ProgramFiles(x86)%\Windows Kits\10\Debuggers\x64"
if defined DBG_DIR set "DBG=%DBG_DIR%"
set "BIN=%~dp0..\x64\Release"
set "OUT=%~dp0..\rezultati"
set "EXE=%~1"
set "NAZIV=%~2"

if "%EXE%"=="" goto :upotreba
if "%NAZIV%"=="" goto :upotreba
if not exist "%DBG%\umdh.exe" goto :nema_alata
if not exist "%OUT%" mkdir "%OUT%"

set "PID="
for /f "tokens=2 delims=," %%p in ('tasklist /fi "imagename eq %EXE%" /fo csv /nh') do set "PID=%%~p"
if not defined PID goto :nema_procesa

rem Simboli: nasi .pdb iz Release foldera + Microsoft symbol server (kes u x64\simboli).
set "_NT_SYMBOL_PATH=%BIN%;srv*%~dp0..\x64\simboli*https://msdl.microsoft.com/download/symbols"

echo UMDH snimak procesa %EXE% (PID %PID%) -^> "%OUT%\umdh_%NAZIV%.txt"
"%DBG%\umdh.exe" -p:%PID% -f:"%OUT%\umdh_%NAZIV%.txt"
exit /b %ERRORLEVEL%

:upotreba
echo Upotreba: umdh_snimak.bat ^<ime.exe^> ^<naziv snimka^>
echo Primer:   umdh_snimak.bat TestServer.exe pre
exit /b 1

:nema_procesa
echo Proces %EXE% nije pokrenut.
exit /b 1

:nema_alata
echo Nema "%DBG%\umdh.exe".
echo Instaliraj "Debugging Tools for Windows" (Windows SDK installer, opcija
echo "Debugging Tools for Windows") ili postavi DBG_DIR na folder gde je umdh.exe.
exit /b 1
