@echo off
rem Stress test 2: TestServer + TestClient.
rem Pokrece TestServer u novom prozoru sa izabranim alokatorom, pa mali test
rem (2 klijenta x 50 poruka) i veliki test (10 klijenata x 1000 poruka = 10.000 zahteva).
rem Rezultati klijenta se dopisuju u rezultati\testclient.csv.
rem
rem Upotreba: server_klijent.bat ahm    (server koristi AHM)
rem           server_klijent.bat crt    (server koristi CRT malloc/free)
setlocal
set "BIN=%~dp0..\x64\Release"
set "OUT=%~dp0..\rezultati"
set "ALOK=%~1"
if "%ALOK%"=="" set "ALOK=ahm"

if /i not "%ALOK%"=="ahm" if /i not "%ALOK%"=="crt" goto :upotreba
if not exist "%BIN%\TestServer.exe" goto :nema_exe
if not exist "%BIN%\TestClient.exe" goto :nema_exe
if not exist "%OUT%" mkdir "%OUT%"

echo Pokrecem TestServer (%ALOK%) u novom prozoru...
start "TestServer %ALOK%" "%BIN%\TestServer.exe" -a %ALOK%
rem Pauza ~2 s da server pocne da slusa (ping radi i kad ulaz nije konzola).
ping -n 3 127.0.0.1 >nul

echo.
echo === Mali test: 2 x 50 ===
"%BIN%\TestClient.exe" -t mali -l %ALOK% -o "%OUT%\testclient.csv"
echo.
echo === Veliki test: 10 x 1000 ===
"%BIN%\TestClient.exe" -t veliki -l %ALOK% -o "%OUT%\testclient.csv"

echo.
echo Test je zavrsen. U prozoru servera pritisni q (ili Ctrl+C) za uredno gasenje
echo i proveri da AHM_Shutdown prijavljuje 0 B u upotrebi.
exit /b 0

:upotreba
echo Upotreba: server_klijent.bat ahm^|crt
exit /b 1

:nema_exe
echo Nema TestServer.exe ili TestClient.exe u "%BIN%". Prvo uradi Build (Release, x64).
exit /b 1
