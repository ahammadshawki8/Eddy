@echo off
rem Double-click to test both pressure sensors on the Pi.
rem Change PI if the Pi gets a different IP address.
set PI=qnxuser@10.217.160.229
title Eddy sensor test
echo Testing pressure sensors on %PI% ...
"%SystemRoot%\System32\OpenSSH\ssh.exe" -i "%USERPROFILE%\.ssh\eddy_pi" -o MACs=hmac-sha2-256 -c aes128-ctr -o BatchMode=yes -o ConnectTimeout=10 -o LogLevel=ERROR -o HostKeyAlias=10.173.41.229 %PI% "sh -s" < "%~dp0sensor-test.sh"
if errorlevel 255 echo. & echo Could not reach the Pi. Is it powered on and on the same Wi-Fi?
echo.
pause
