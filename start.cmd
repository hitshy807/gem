@echo off
rem start.cmd [config file]
cd /d "%~dp0"
set "CFG=%~1"
if not defined CFG set "CFG=config\gem_config.json"
bin\GemDriver.exe "%CFG%"
pause
