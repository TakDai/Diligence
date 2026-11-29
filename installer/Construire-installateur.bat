@echo off
rem Double-cliquez sur ce fichier : il compile Diligence dans C:\DiligenceBuild et produit dist\Diligence-Setup-x.y.z.exe
rem Autre dossier de compilation : Construire-installateur.bat -BuildDir D:\MonBuild
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0build.ps1" %*
pause
