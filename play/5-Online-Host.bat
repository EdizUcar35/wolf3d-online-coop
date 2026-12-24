@echo off
cd /d "%~dp0"
title Wolf3D Online Co-op - HOST (oyuncu 1)
echo ==================================================
echo  Wolf3D Online Co-op - HOST (oyuncu 1)
echo ==================================================
echo.
set SLOT=
set /p SLOT=Kayit yuklensin mi? Slot numarasi (0-9), yeni oyun icin bos birak: 
if not "%SLOT%"=="" goto load
set EP=
set /p EP=Bolum (1-6, bos birakirsan 1): 
if "%EP%"=="" set EP=1
set /a LEVEL=(%EP%-1)*10
set DIF=
set /p DIF=Zorluk (1 kolay, 2 normal, 3 zor; bos = 2): 
set DIFARG=--normal
if "%DIF%"=="1" set DIFARG=--easy
if "%DIF%"=="3" set DIFARG=--hard
set ARGS=--tedlevel %LEVEL% %DIFARG%
goto run
:load
set ARGS=--loadslot %SLOT%
:run
echo.
echo Oyun penceresinde kodun gorunur (panoya da kopyalanir): arkadasina gonder,
echo onun kodunu oyun penceresine Ctrl+V ile yapistirip Enter'a bas.
echo Oyunda: ESC menu (ikiniz de durur), Tab harita, Alt+Enter pencere/tam ekran, F10 cikis
splitwolf-wolf3d.exe --host %ARGS%
if errorlevel 1 (
  echo.
  echo Oyun hata ile kapandi. net-log.txt ve net-code.txt dosyalarini gonder.
  pause
)
