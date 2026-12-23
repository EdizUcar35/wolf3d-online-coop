@echo off
cd /d "%~dp0"
title Wolf3D Online Co-op - HOST (oyuncu 1)
echo ==================================================
echo  Wolf3D Online Co-op - HOST (oyuncu 1)
echo ==================================================
echo.
set EP=
set /p EP=Bolum (1-6, bos birakirsan 1): 
if "%EP%"=="" set EP=1
set /a LEVEL=(%EP%-1)*10
set DIF=
set /p DIF=Zorluk (1 kolay, 2 normal, 3 zor; bos = 2): 
set DIFARG=--normal
if "%DIF%"=="1" set DIFARG=--easy
if "%DIF%"=="3" set DIFARG=--hard
echo.
echo Simdi CODE gorunecek: arkadasina gonder, onunkini buraya yapistir.
echo Bu pencereyi kapatma. Oyunda: ESC menu (ikiniz de durur), Alt+Enter pencere/tam ekran, F10 cikis
splitwolf-wolf3d.exe --host --tedlevel %LEVEL% %DIFARG%
if errorlevel 1 (
  echo.
  echo Oyun hata ile kapandi. net-log.txt ve net-code.txt dosyalarini Claude'a gonder.
  pause
)
