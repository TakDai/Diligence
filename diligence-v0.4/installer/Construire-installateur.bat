@echo off
rem Double-cliquez sur ce fichier : il compile Diligence et produit dist\Diligence-Setup-x.y.z.exe
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0build.ps1" %*
pause
