@echo off
cd /d "%~dp0"
title Wolf3D Online Co-op - JOIN (oyuncu 2)
echo ==================================================
echo  Wolf3D Online Co-op - JOIN (oyuncu 2)
echo ==================================================
echo.
echo Oyun penceresinde kodun gorunur (panoya da kopyalanir): arkadasina gonder,
echo onun kodunu oyun penceresine Ctrl+V ile yapistirip Enter'a bas.
echo Oyunda: ESC menu (ikiniz de durur), Tab harita, Alt+Enter pencere/tam ekran, F10 cikis
splitwolf-wolf3d.exe --join
if errorlevel 1 (
  echo.
  echo Oyun hata ile kapandi. net-log.txt ve net-code.txt dosyalarini gonder.
  pause
)
