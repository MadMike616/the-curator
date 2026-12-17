@echo off
setlocal
cd /d "%~dp0"
cmake --preset windows-x64-release -S "%~dp0"
if errorlevel 1 exit /b %errorlevel%
cmake --build --preset windows-x64-release
exit /b %errorlevel%
