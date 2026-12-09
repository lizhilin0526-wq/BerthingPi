@echo off
setlocal enabledelayedexpansion

rem 本脚本在 ShipDriver 模板根目录执行，仅构建 Windows x86 tarball。
set "SCRIPTDIR=%~dp0"
set "CONFIGURATION=RelWithDebInfo"
set "PLATFORM=Win32"

call "%SCRIPTDIR%..\buildwin\win_deps.bat"
if errorlevel 1 exit /b 1

rem win_deps 的 refreshenv 会重建 PATH，重新初始化 MSVC 和 dumpbin。
for /f "tokens=* USEBACKQ" %%p in (`"%programfiles(x86)%\Microsoft Visual Studio\Installer\vswhere" -latest -property installationPath`) do call "%%p\VC\Auxiliary\Build\vcvars32.bat"
if errorlevel 1 exit /b 1

if exist build rmdir /s /q build
mkdir build
if errorlevel 1 exit /b 1
cd build

cmake -A Win32 -G "Visual Studio 17 2022" ^
  -DCMAKE_GENERATOR_PLATFORM=Win32 ^
  -DCMAKE_BUILD_TYPE=%CONFIGURATION% ^
  -DwxWidgets_LIB_DIR="%wxWidgets_LIB_DIR%" ^
  -DwxWidgets_ROOT_DIR="%wxWidgets_ROOT_DIR%" ^
  -DOCPN_TARGET_TUPLE=msvc-wx32;10;x86 ^
  ..
if errorlevel 1 exit /b 1

cmake --build . --target tarball --config %CONFIGURATION%
if errorlevel 1 exit /b 1

set "TARBALL="
set "METADATA="
set "PLUGIN_DLL="
for %%f in (*.tar.gz) do set "TARBALL=%%f"
for %%f in (*.xml) do set "METADATA=%%f"
for /r app %%f in (berthingpi_pi.dll) do if exist "%%f" set "PLUGIN_DLL=%%f"
if not defined TARBALL exit /b 1
if not defined METADATA exit /b 1
if not defined PLUGIN_DLL exit /b 1

echo Built tarball: %TARBALL%
echo Built metadata: %METADATA%
dumpbin /dependents "%PLUGIN_DLL%"
if errorlevel 1 exit /b 1

endlocal
