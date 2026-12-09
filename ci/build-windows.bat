@echo off
setlocal enabledelayedexpansion

rem 本脚本在 ShipDriver 模板根目录执行，仅构建 Windows x64 tarball。
set "SCRIPTDIR=%~dp0"
set "CONFIGURATION=RelWithDebInfo"
set "PLATFORM=x64"

call "%SCRIPTDIR%..\buildwin\win_deps.bat"
if errorlevel 1 exit /b 1

if exist build rmdir /s /q build
mkdir build
if errorlevel 1 exit /b 1
cd build

cmake -A x64 -G "Visual Studio 17 2022" ^
  -DCMAKE_GENERATOR_PLATFORM=x64 ^
  -DCMAKE_BUILD_TYPE=%CONFIGURATION% ^
  -DwxWidgets_LIB_DIR="%wxWidgets_LIB_DIR%" ^
  -DwxWidgets_ROOT_DIR="%wxWidgets_ROOT_DIR%" ^
  -DOCPN_TARGET_TUPLE=msvc-64;10;x86_64 ^
  ..
if errorlevel 1 exit /b 1

cmake --build . --target tarball --config %CONFIGURATION%
if errorlevel 1 exit /b 1

set "TARBALL="
set "METADATA="
for %%f in (*.tar.gz) do set "TARBALL=%%f"
for %%f in (*.xml) do set "METADATA=%%f"
if not defined TARBALL exit /b 1
if not defined METADATA exit /b 1

echo Built tarball: %TARBALL%
echo Built metadata: %METADATA%
for /r app %%f in (BerthingPi.dll) do dumpbin /dependents "%%f"

endlocal
