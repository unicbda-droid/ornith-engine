@echo off
REM Build complete animated character: export + merge
REM Usage: build_character.bat [--gender 0.5] [--age 0.5] [--clothes male_casualsuit02] [--hair bob02]

set BLENDER="C:\Program Files\Blender Foundation\Blender 5.1\blender.exe"
set SCRIPTS=C:\Users\ionco\engine\scripts
set OUT=C:\Users\ionco\build\character\Release

echo === Step 1: Export character with textures ===
%BLENDER% --background --python "%SCRIPTS%\export_complete_character.py" -- ^
    --name "TestClothed" ^
    --gender 0.5 --age 0.5 ^
    --rig game_engine ^
    --clothes male_casualsuit02 --hair bob02 ^
    --output "%OUT%\combined_character.glb"
if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

echo.
echo === Step 2a: Generate idle animation ===
%BLENDER% --background --python "%SCRIPTS%\generate_idle_animation.py"
if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

echo.
echo === Step 2b: Generate walk cycle ===
%BLENDER% --background --python "%SCRIPTS%\generate_walk_cycle.py"
if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

echo.
echo === Step 3: Merge animations into character ===
%BLENDER% --background --python "%SCRIPTS%\merge_animation.py"
if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

echo.
echo === Done! Files in %OUT%: ===
dir "%OUT%\combined_character.glb" "%OUT%\animated_character.glb" "%OUT%\idle_cycle.glb" "%OUT%\walk_cycle.glb"
