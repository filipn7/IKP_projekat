@echo off
rem Poredi dva UMDH snimka i pravi izvestaj o razlici (alokacije koje su nastale
rem izmedju dva snimka, a nisu oslobodjene = potencijalno curenje).
rem Rezultat: rezultati\umdh_razlika.txt
rem
rem Upotreba: umdh_razlika.bat [naziv prvog, podrazumevano pre] [naziv drugog, podrazumevano posle]
setlocal
set "DBG=%ProgramFiles(x86)%\Windows Kits\10\Debuggers\x64"
if defined DBG_DIR set "DBG=%DBG_DIR%"
set "BIN=%~dp0..\x64\Release"
set "OUT=%~dp0..\rezultati"
set "PRVI=%~1"
set "DRUGI=%~2"
if "%PRVI%"=="" set "PRVI=pre"
if "%DRUGI%"=="" set "DRUGI=posle"

if not exist "%DBG%\umdh.exe" goto :nema_alata
if not exist "%OUT%\umdh_%PRVI%.txt" goto :nema_snimka
if not exist "%OUT%\umdh_%DRUGI%.txt" goto :nema_snimka

set "_NT_SYMBOL_PATH=%BIN%;srv*%~dp0..\x64\simboli*https://msdl.microsoft.com/download/symbols"

"%DBG%\umdh.exe" "%OUT%\umdh_%PRVI%.txt" "%OUT%\umdh_%DRUGI%.txt" -f:"%OUT%\umdh_razlika.txt"
echo Izvestaj: "%OUT%\umdh_razlika.txt"
echo Ako nema curenja, u izvestaju nema stavki sa pozitivnom razlikom iz nasih modula.
exit /b %ERRORLEVEL%

:nema_snimka
echo Nema snimka "%OUT%\umdh_%PRVI%.txt" ili "%OUT%\umdh_%DRUGI%.txt".
echo Prvo napravi snimke sa umdh_snimak.bat.
exit /b 1

:nema_alata
echo Nema "%DBG%\umdh.exe".
echo Instaliraj "Debugging Tools for Windows" ili postavi DBG_DIR na folder gde je umdh.exe.
exit /b 1
