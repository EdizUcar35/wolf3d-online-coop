@echo off
cd /d "%~dp0"
title Wolf3D Online Co-op - JOIN (oyuncu 2)
echo ==================================================
echo  Wolf3D Online Co-op - JOIN (oyuncu 2)
echo ==================================================
echo.
echo Simdi CODE gorunecek: host'a gonder, onunkini buraya yapistir.
echo Bu pencereyi kapatma. Oyunda: ESC menu (ikiniz de durur), Tab harita, Alt+Enter pencere/tam ekran, F10 cikis
splitwolf-wolf3d.exe --join
if errorlevel 1 (
  echo.
  echo Oyun hata ile kapandi. net-log.txt ve net-code.txt dosyalarini Claude'a gonder.
  pause
)
