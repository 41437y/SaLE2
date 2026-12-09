@echo off
rem Choisit un autre ISO de DiRT 2 pour le lanceur.
powershell -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File "%~dp0lanceur.ps1" -ChangerIso
