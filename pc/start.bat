@echo off
cd /d "%~dp0"
set PATH=%PATH%;C:\Users\fedor\AppData\Local\Android\Sdk\platform-tools
adb reverse tcp:8888 tcp:8888
"for mobile.exe"
pause