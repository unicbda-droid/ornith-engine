@echo off
REM Build complete animated character: export + merge
REM Usage: build_character2.bat

set BLENDER="C:\Program Files\Blender Foundation\Blender 5.1\blender.exe"
set SCRIPTS=C:\Users\ionco\engine\scripts
set OUT=C:\Users\ionco\build\character2\Release

if not exist "%OUT%" mkdir "%OUT%"

echo === Step 1: Export character (female, young, female_casualsuit01, long01) ===
%BLENDER% --background --python "%SCRIPTS%\export_complete_character.py" -- ^
    --name "FemaleClothed" ^
    --gender -0.7 --age 0.3 --muscle 0.3 --weight 0.4 --height 1.65 ^
    --rig game_engine ^
    --clothes female_casualsuit01 --hair long01 ^
    --output "%OUT%\combined_character.glb"
if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

echo.
echo === Step 2a: Generate idle animation ===
%BLENDER% --background --python "%SCRIPTS%\generate_idle_animation2.py"
if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

echo.
echo === Step 2b: Generate walk cycle ===
%BLENDER% --background --python "%SCRIPTS%\generate_walk_cycle2.py"
if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

echo.
echo === Step 3: Merge animations into character ===
%BLENDER% --background --python "%SCRIPTS%\merge_animation2.py"
if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

echo.
echo === Done! Files in %OUT%: ===
dir "%OUT%\*.glb"
