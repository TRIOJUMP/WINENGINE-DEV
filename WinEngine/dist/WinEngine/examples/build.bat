@echo off
setlocal
cd /d "%~dp0.."
g++ -std=c++17 -DSFML_STATIC -Iinclude -Iinclude\lua5.4 examples\main.cpp -Lbin -lWinEngine -lopengl32 -lwinmm -lole32 -loleaut32 -lavrt -ldwrite -lrpcrt4 -lversion -lshlwapi -lws2_32 -lsetupapi -lcfgmgr32 -luser32 -lgdi32 -lcomdlg32 -limm32 -luuid -ld3d11 -ldxgi -ldwmapi -lntdll -lsecur32 -lcrypt32 -ladvapi32 -o examples\WinEngineDemo.exe
if errorlevel 1 exit /b %errorlevel%
echo Build succeeded: examples\WinEngineDemo.exe
