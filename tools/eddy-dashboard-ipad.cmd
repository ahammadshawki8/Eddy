@echo off
rem Eddy dashboard for this laptop AND a tablet/phone on the same Wi-Fi (e.g. the iPad).
rem Open the http://...?key=... link it prints on the iPad once; Safari then remembers the key.
rem Keep this window open while you use the dashboard; close it to stop.
cd /d "%~dp0.."
start "" http://localhost:8080
node dashboard\server.mjs --port 8080 --lan
pause
