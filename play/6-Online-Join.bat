@echo off
cd /d "%~dp0"
title Wolf3D Online Co-op - JOIN (oyuncu 2)
echo ==================================================
echo  Wolf3D Online Co-op - JOIN (oyuncu 2)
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
echo.
echo Oyun aciliyor ve host'a baglaniyor (2 dakikaya kadar dener). Cikis: F10
splitwolf-wolf3d.exe --join %PEER% --windowed
if errorlevel 1 (
  echo.
  echo Oyun hata ile kapandi. net-log.txt dosyasini Claude'a gonder.
  pause
)
