@echo off
rem Cambia entre dos pantallas y pantalla dividida (Activado= de SniperElite.DosPantallas.ini).
rem Funciona desde la carpeta del juego o desde scripts.
setlocal
title Sniper Elite - pantallas del coop local
set "INI=%~dp0scripts\SniperElite.DosPantallas.ini"
if not exist "%INI%" set "INI=%~dp0SniperElite.DosPantallas.ini"
if not exist "%INI%" (
  echo No encuentro SniperElite.DosPantallas.ini.
  echo Pon este archivo en la carpeta del juego y abre el juego una vez con el mod instalado.
  goto fin
)
findstr /r /b /c:"Activado=0" "%INI%" >nul && (set "DE=0" & set "A=1") || (set "DE=1" & set "A=0")
powershell -NoProfile -Command "$f=$env:INI; $e=[Text.Encoding]::Default; $t=[IO.File]::ReadAllText($f,$e); [IO.File]::WriteAllText($f,($t -replace ('(?m)^Activado='+$env:DE),('Activado='+$env:A)),$e)"
findstr /r /b /c:"Activado=%A%" "%INI%" >nul || (echo No se pudo cambiar el archivo. & goto fin)
echo.
if "%A%"=="1" (echo   Ahora: DOS PANTALLAS, un monitor para cada jugador) else (echo   Ahora: PANTALLA DIVIDIDA en un solo monitor)
echo.
tasklist /fi "imagename eq SniperElite.exe" | findstr /i "SniperElite.exe" >nul && echo   El juego esta abierto: se aplicara cuando lo cierres y lo vuelvas a abrir.
:fin
if not defined SIN_PAUSA timeout /t 5
