@echo off
rem Eddy dashboard: opens the monitor page. Switch Simulation / Live pump at the top of the page.
rem Keep this window open while you use the dashboard; close it to stop.
cd /d "%~dp0.."
start "" http://localhost:8080
node dashboard\server.mjs --port 8080
pause
