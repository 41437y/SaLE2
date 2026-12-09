@echo off
rem Lance DiRT 2 Recomp via le lanceur PowerShell (autorisation de script limitee a ce lancement).
powershell -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File "%~dp0lanceur.ps1"
