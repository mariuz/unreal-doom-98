@echo off
rem Copies Epic's XR mannequin hands from the engine's templates into the project, where DoomUE '98 uses
rem them for the hands on its weapons (Doom98ViewModel.h). They are Epic's content: git-ignored here, never
rem committed. Without them the game draws the hands its own art script made.
rem
rem   Tools\copy_unreal_hands.bat          UE_ENGINE overrides the engine folder, as for run_tests.bat
setlocal
set ENGINE=C:\Program Filespic Games_5.9ngine
if not "%UE_ENGINE%"=="" set ENGINE=%UE_ENGINE%
set SRC=%ENGINE%\..\Templates\TemplateResources\Standard\XRMannequins\Content
set DST=%~dp0..\Content\XRMannequins
if not exist "%SRC%\Meshes\SKM_MannyXR_right.uasset" (echo No XR mannequins in "%SRC%" ^& exit /b 1)
xcopy "%SRC%" "%DST%" /E /I /Y /Q
echo Copied to %DST%
