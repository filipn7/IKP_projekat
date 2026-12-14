@echo off
rem Prati performance brojace procesa tokom testa i upisuje ih u rezultati\perf_<proces>.csv:
rem CPU, broj niti, broj handle-ova, memoriju, context switch-eve u sekundi i mrezu.
rem Pokrenuti u posebnom prozoru dok test radi.
rem
rem Upotreba: perf_monitor.bat <ime procesa bez .exe> [broj sekundi, podrazumevano 60]
rem Primer:   perf_monitor.bat TestServer 120
rem
rem Napomena: saobracaj preko 127.0.0.1 ne prolazi kroz mreznu karticu, pa
rem "Network Interface" pokazuje 0; za lokalni test gledati "TCPv4\Segments/sec".
setlocal
set "PROC=%~1"
set "N=%~2"
set "OUT=%~dp0..\rezultati"
if "%PROC%"=="" goto :upotreba
if "%N%"=="" set "N=60"
if not exist "%OUT%" mkdir "%OUT%"

echo Pracenje procesa %PROC% %N% s, rezultat: "%OUT%\perf_%PROC%.csv"
typeperf ^
 "\Process(%PROC%)\%% Processor Time" ^
 "\Process(%PROC%)\Thread Count" ^
 "\Process(%PROC%)\Handle Count" ^
 "\Process(%PROC%)\Private Bytes" ^
 "\Process(%PROC%)\Working Set" ^
 "\System\Context Switches/sec" ^
 "\TCPv4\Segments/sec" ^
 "\Network Interface(*)\Bytes Total/sec" ^
 -si 1 -sc %N% -f CSV -o "%OUT%\perf_%PROC%.csv" -y
exit /b %ERRORLEVEL%

:upotreba
echo Upotreba: perf_monitor.bat ^<ime procesa bez .exe^> [broj sekundi]
echo Primer:   perf_monitor.bat TestServer 120
exit /b 1
