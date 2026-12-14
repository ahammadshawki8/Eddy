@echo off
rem Eddy test panel: starts the panel server and opens it in the browser.
rem Keep this window open while you use the panel; close it to stop.
cd /d "%~dp0.."
start "" http://localhost:8090
node tools\testpanel\server.mjs
pause
