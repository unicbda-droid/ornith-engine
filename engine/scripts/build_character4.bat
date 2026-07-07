@echo off
setlocal enabledelayedexpansion
set "BLENDER=C:\Program Files\Blender Foundation\Blender 5.1\blender.exe"
set "SCRIPT_DIR=C:\Users\ionco\engine\scripts"
set "CHAR_DIR=C:\Users\ionco\build\character4\Release"

echo === Export character4 (naked body) ===
"%BLENDER%" --background --python "%SCRIPT_DIR%\export_character4.py"
if %errorlevel% neq 0 exit /b %errorlevel%
echo Done!
echo.
echo Output: %CHAR_DIR%\Character4.glb
