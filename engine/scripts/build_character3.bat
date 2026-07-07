@echo off
REM Build character3 with multiple toggleable clothing/hair/accessory items
REM Usage: build_character3.bat

set BLENDER="C:\Program Files\Blender Foundation\Blender 5.1\blender.exe"
set SCRIPTS=C:\Users\ionco\engine\scripts
set OUT=C:\Users\ionco\build\character3\Release
set EXPORT_ARGS=--name "Character3" --gender 1.0 --age 0.5 --muscle 0.5 --weight 0.5 --rig game_engine --clothes male_worksuit01 male_casualsuit02 --hair afro01 bob02 short01 --shoes shoes01 --hats fedora01
set ANIM_DIR=C:\Users\ionco\build\character\Release

echo === Step 1: Export character3 (base, no animation) ===
%BLENDER% --background --python "%SCRIPTS%\export_character3.py" -- ^
    %EXPORT_ARGS% ^
    --output "%OUT%\combined_character3.glb"
if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

echo.
echo === Step 2: Generate idle animation ===
%BLENDER% --background --python "%SCRIPTS%\generate_idle_animation.py"
if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

echo.
echo === Step 3: Generate walk cycle ===
%BLENDER% --background --python "%SCRIPTS%\generate_walk_cycle.py"
if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

echo.
echo === Step 4: Merge animations into single GLB ===
%BLENDER% --background --python "%SCRIPTS%\merge_animations.py" -- "%ANIM_DIR%\combined_anim.glb"
if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

echo.
echo === Step 5: Re-export character3 with animations ===
%BLENDER% --background --python "%SCRIPTS%\export_character3.py" -- ^
    %EXPORT_ARGS% ^
    --animation "%ANIM_DIR%\combined_anim.glb" ^
    --output "%OUT%\combined_character3.glb"
if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

echo.
echo === Done! ===
echo Output: %OUT%\combined_character3.glb
