@echo off
setlocal
cd /d "%~dp0"
set "EXE=cebenchmark.exe"
if not exist "%EXE%" if exist "build\Release\cebenchmark.exe" set "EXE=build\Release\cebenchmark.exe"
if not exist "%EXE%" if exist "build\cebenchmark.exe" set "EXE=build\cebenchmark.exe"
if not exist "%EXE%" (
 echo Build City Evolution Benchmark first using the README.
 pause
 exit /b 1
)
if not "%~1"=="" (
 "%EXE%" %*
 exit /b %errorlevel%
)
echo CITY EVOLUTION BENCHMARK 0.1
"%EXE%" --list-apis
set "API=dx11"
set /p "API=API [dx11]: "
set "PROFILE=standard"
set /p "PROFILE=Profile [standard/low]: "
set "RES=1280x720"
set /p "RES=Resolution [1280x720]: "
set "LABEL=Windows"
set /p "LABEL=Environment [Windows]: "
if not exist results mkdir results
"%EXE%" --api "%API%" --profile "%PROFILE%" --resolution "%RES%" --label "%LABEL%" --output "results\CE-%API%-%RANDOM%-%RANDOM%.json"
pause
