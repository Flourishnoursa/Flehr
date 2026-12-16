@echo off
rem Builds Flehr and FlehrFX (VST3 + standalone). Needs CMake and Visual Studio 2022 or newer.
cmake -S . -B build -A x64
if errorlevel 1 exit /b 1
cmake --build build --config Release --parallel --target Flehr_VST3 Flehr_Standalone FlehrFX_VST3 FlehrFX_Standalone
if errorlevel 1 exit /b 1
echo.
echo Done. Plugins are in build\Flehr_artefacts\Release\VST3 and build\FlehrFX_artefacts\Release\VST3
