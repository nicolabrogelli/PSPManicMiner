@echo off
rem Compila out\PSP\GAME\MANICMINER\EBOOT.PBP in WSL. "build clean" cancella i file intermedi.
wsl --cd "%~dp0." bash ./build.sh %*
