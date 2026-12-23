@echo off
rem Compila SniperElite.DosPantallas.asi (MinGW de 32 bits en C:\MinGW)
cd /d "%~dp0"
C:\MinGW\bin\gcc -O2 -Wall -shared -s -o SniperElite.DosPantallas.asi dospantallas.c -static-libgcc -lgdi32 -luser32
