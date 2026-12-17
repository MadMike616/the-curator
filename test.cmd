@echo off
setlocal
cd /d "%~dp0"
cmake --preset windows-x64-release
if errorlevel 1 exit /b %errorlevel%
cmake --build --preset windows-x64-release
if errorlevel 1 exit /b %errorlevel%
ctest --preset windows-x64-release
exit /b %errorlevel%
