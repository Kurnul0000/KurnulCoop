@echo off
rem Hosts a KurnulCoop server and gives you a link for your friends.
rem Put cloudflared.exe next to this file (https://github.com/cloudflare/cloudflared/releases,
rem cloudflared-windows-amd64.exe, renamed to cloudflared.exe), then open KurnulCoop.exe and tick "I'm hosting".
cd /d "%~dp0"
kurnulcoop-server.exe --tunnel
pause
