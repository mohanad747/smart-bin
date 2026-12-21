@echo off
rem Smart Bin - public link with a QR code for our group. Close this window to end the link.
title Smart Bin public link
cd /d "%~dp0public-link"
node link.js
pause
