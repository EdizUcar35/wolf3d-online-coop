@echo off
cd /d "%~dp0"
title Wolf3D Online Co-op - HOST (oyuncu 1)
echo ==================================================
echo  Wolf3D Online Co-op - HOST (oyuncu 1)
echo ==================================================
echo.
echo 1) Bu bilgisayarin kodu aliniyor...
splitwolf-wolf3d.exe --netcode
if errorlevel 1 (
  echo.
  echo Kod alinamadi. Internet baglantisini ve Windows Guvenlik Duvari
  echo iznini kontrol et. Ayrinti: net-code.txt
  pause
  exit /b 1
)
echo.
echo 2) Yukaridaki CODE satirini arkadasina gonder (panoya kopyalandi).
echo    NAT satiri SYMMETRIC diyorsa baglanti bu agda muhtemelen kurulamaz.
echo.
set PEER=
set /p PEER=3) Arkadasinin kodunu buraya yapistir ve Enter: 
if "%PEER%"=="" exit /b 1
set EP=
set /p EP=4) Bolum (1-6, bos birakirsan 1): 
if "%EP%"=="" set EP=1
set /a LEVEL=(%EP%-1)*10
set DIF=
set /p DIF=5) Zorluk (1 kolay, 2 normal, 3 zor; bos = 2): 
set DIFARG=--normal
if "%DIF%"=="1" set DIFARG=--easy
if "%DIF%"=="3" set DIFARG=--hard
echo.
echo Oyun aciliyor. Oyuncu 2 baglanana kadar pencere bekler. Cikis: F10
splitwolf-wolf3d.exe --host --peer %PEER% --tedlevel %LEVEL% %DIFARG% --windowed
if errorlevel 1 (
  echo.
  echo Oyun hata ile kapandi. net-log.txt dosyasini Claude'a gonder.
  pause
)
