@echo off
setlocal
set "GLIDE4DESK_ARROWS=1"
set "GLIDE4DESK_BUTTONS=1"
set "GLIDE4DESK_SWIPE=1"
cd /d "%~dp0"
start "" "%~dp0glide4desk.exe"
