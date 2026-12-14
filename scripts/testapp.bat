@echo off
rem Stress test 1: alokacija i dealokacija 4 GiB iz 1, 2, 5, 10 i 50 niti.
rem Pokrece ceo skup: CRT malloc/free, AHM rr i try (N = broj jezgara), AHM rr (N = 1),
rem 5 prolaza po kombinaciji (prvi se odbacuje), rezultat u rezultati\testapp.csv.
rem
rem Upotreba: testapp.bat [dodatne opcije za TestApp.exe, npr. -p 3]
setlocal
set "BIN=%~dp0..\x64\Release"
set "OUT=%~dp0..\rezultati"

if not exist "%BIN%\TestApp.exe" goto :nema_exe
if not exist "%OUT%" mkdir "%OUT%"

"%BIN%\TestApp.exe" -a all -o "%OUT%\testapp.csv" %*
exit /b %ERRORLEVEL%

:nema_exe
echo Nema "%BIN%\TestApp.exe". Prvo uradi Build (Release, x64).
exit /b 1
