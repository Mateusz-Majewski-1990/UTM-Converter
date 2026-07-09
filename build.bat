@echo off
setlocal
set "MINGW=C:\Users\Mateusz\AppData\Local\Microsoft\WinGet\Packages\BrechtSanders.WinLibs.POSIX.MSVCRT_Microsoft.Winget.Source_8wekyb3d8bbwe\mingw64\bin"
set "PATH=%MINGW%;%PATH%"
cd /d "%~dp0"

set "WV2INC=third_party\webview2\pkg\build\native\include"
set "WV2DLL=third_party\webview2\pkg\build\native\x64\WebView2Loader.dll"

if exist ico.png (
    where node >nul 2>&1 && node -e "const fs=require('fs'),{execSync}=require('child_process');if(fs.existsSync('ico.png'))fs.writeFileSync('app.ico',execSync('npx --yes png-to-ico ico.png',{encoding:'buffer',maxBuffer:10*1024*1024}));" >nul 2>&1
)

windres utm_gk.rc -o utm_gk_res.o
if errorlevel 1 exit /b 1

g++ main.cpp app.cpp geodesy.cpp map_view.cpp layout.cpp utm_gk_res.o -o UtmGkConverter.exe ^
    -O2 -s -mwindows -municode -static -static-libgcc ^
    -fno-exceptions -fno-rtti ^
    -finput-charset=UTF-8 ^
    -I"%WV2INC%" ^
    -lgdi32 -luser32 -lcomctl32 -ldwmapi -luxtheme -lshell32 -lole32 -loleaut32 -luuid -lshlwapi

if errorlevel 1 exit /b 1

copy /Y "%WV2DLL%" WebView2Loader.dll >nul

if exist utm_gk_res.o del /q utm_gk_res.o

for %%F in (UtmGkConverter.exe) do echo OK: %%~nxF (%%~zF bytes)
echo WebView2Loader.dll copied next to exe.
