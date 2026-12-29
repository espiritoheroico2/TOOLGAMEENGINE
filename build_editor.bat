@echo off
rem Build, test and optionally run ToolEditor on Windows.
rem Usage: build_editor.bat [gpu|nodx12|cpu] [notest] [editoronly] [noselftest] [cpp20] [run|norun] [help|-h|/?]
rem   gpu          = Vulkan + OpenGL + Direct3D 12 (default, preset editor-gpu-dx12, out)
rem   nodx12       = Vulkan + OpenGL only (preset editor-gpu, build\editor-gpu)
rem   cpu          = CPU only (preset editor, build\editor)
rem   notest       = skip ctest and do not force TOOL_BUILD_TESTS=ON
rem   editoronly   = build only --target tool_editor and skip ctest (fast rebuild)
rem   noselftest   = run fast parallel ctest, skip editor_selftest
rem   cpp20        = build with -DTOOL_CXX23=OFF (default is ON)
rem   run / norun  = force launch / no launch of Projeto Final\ToolEditor.exe
rem   help / -h / /? = show this usage and exit 0
setlocal EnableExtensions
cd /d "%~dp0"

if "%~1"=="/?" goto show_help
if /i "%~1"=="-h" goto show_help
if /i "%~1"=="help" goto show_help

set "PRESET=editor-gpu-dx12"
set "BDIR=out"
set "CXX23=ON"
set "TESTS=1"
set "EDITOR_ONLY=0"
set "SELFTEST=1"
set "RUN_EXPLICIT="

set "DOUBLE_CLICK=0"
setlocal EnableDelayedExpansion
set "_CMD=!CMDCMDLINE:"=!"
if not "!_CMD: /c =!"=="!_CMD!" (
  if /i "%~0"=="%~f0" set "DOUBLE_CLICK=1"
)
for /f "delims=" %%D in ("!DOUBLE_CLICK!") do (
  endlocal
  set "DOUBLE_CLICK=%%D"
)

for %%A in (%*) do (
  if /i "%%A"=="help" goto show_help
  if /i "%%A"=="-h" goto show_help
  if /i "%%A"=="gpu" (
    set "PRESET=editor-gpu-dx12"
    set "BDIR=out"
  )
  if /i "%%A"=="nodx12" (
    set "PRESET=editor-gpu"
    set "BDIR=build\editor-gpu"
  )
  if /i "%%A"=="cpu" (
    set "PRESET=editor"
    set "BDIR=build\editor"
  )
  if /i "%%A"=="notest" (
    set "TESTS=0"
    set "SELFTEST=0"
  )
  if /i "%%A"=="editoronly" (
    set "EDITOR_ONLY=1"
    set "TESTS=0"
    set "SELFTEST=0"
  )
  if /i "%%A"=="noselftest" set "SELFTEST=0"
  if /i "%%A"=="cpp20" set "CXX23=OFF"
  if /i "%%A"=="run" set "RUN_EXPLICIT=1"
  if /i "%%A"=="norun" set "RUN_EXPLICIT=0"
)

if defined RUN_EXPLICIT (
  set "RUN=%RUN_EXPLICIT%"
) else (
  set "RUN=%DOUBLE_CLICK%"
)

set "VS_INST="
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" (
  for /f "usebackq delims=" %%I in (`"%VSWHERE%" -latest -prerelease -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
    if not defined VS_INST set "VS_INST=%%I"
  )
)
if defined VS_INST (
  if exist "%VS_INST%\Common7\Tools\VsDevCmd.bat" (
    set "VSCMD_START_DIR=%~dp0"
    call "%VS_INST%\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 -no_logo >nul 2>nul
    cd /d "%~dp0"
  )
)

set "CMAKE=cmake"
set "CTEST=ctest"
where cmake >nul 2>nul
if errorlevel 1 (
  call :findcmake
)
if "%CMAKE%"=="" (
  echo ERROR: CMake not found. Install CMake 3.25+ or Visual Studio with "Desktop development with C++".
  goto pause_fail
)
if not "%CMAKE%"=="cmake" (
  for %%F in ("%CMAKE%") do set "CTEST=%%~dpFctest.exe"
) else (
  where ctest >nul 2>nul
  if errorlevel 1 (
    call :findcmake_ctest
  )
)

where python >nul 2>nul
if errorlevel 1 (
  echo ERROR: Python 3 not found in PATH.
  goto pause_fail
)
if not "%PRESET%"=="editor" (
  where git >nul 2>nul
  if errorlevel 1 (
    echo ERROR: the GPU build needs Git ^(it applies cmake\patches to DiligentCore^).
    goto pause_fail
  )
)

echo Using CMake: %CMAKE%
echo Using CTest: %CTEST%

echo.
echo [1/4] Verificadores estaticos Python
python tools/leis/check_laws.py
if errorlevel 1 goto fail_step
python tools/tests/check_engine_invariants.py
if errorlevel 1 goto fail_step
python tools/shaders/check_bindings.py
if errorlevel 1 goto fail_step
python tools/shaders/build_glsl.py --check
if errorlevel 1 goto fail_step

echo.
echo [2/4] Configurando CMake ^(%PRESET%, C++23=%CXX23%, Tests=%TESTS%, EditorOnly=%EDITOR_ONLY%^)
set "CMAKE_TEST_ARG="
if "%TESTS%"=="1" set "CMAKE_TEST_ARG=-DTOOL_BUILD_TESTS=ON"
"%CMAKE%" --preset %PRESET% -DTOOL_CXX23=%CXX23% %CMAKE_TEST_ARG% > build_log.txt 2>&1
if errorlevel 1 (
  echo ERRO na configuracao CMake. Ultimas linhas de build_log.txt:
  powershell -NoProfile -Command "Get-Content -Tail 40 build_log.txt"
  goto pause_fail
)

set "JOBS=%NUMBER_OF_PROCESSORS%"
if not defined JOBS set "JOBS=8"
if "%JOBS%"=="" set "JOBS=8"
set "TARGET_ARG="
if "%EDITOR_ONLY%"=="1" set "TARGET_ARG=--target tool_editor"

echo.
echo [3/4] Compilando Release ^(--parallel %JOBS%%TARGET_ARG%^)
"%CMAKE%" --build --preset %PRESET% --config Release %TARGET_ARG% --parallel %JOBS% >> build_log.txt 2>&1
if errorlevel 1 (
  echo ERRO na compilacao Release. Linhas de erro:
  findstr /i /c:": error " /c:"LNK" build_log.txt
  goto pause_fail
)
findstr /i /c:"warning C" build_log.txt >nul && echo ^(avisos gravados em build_log.txt^)

echo.
echo [4/4] Executando CTest Release
if "%TESTS%"=="0" (
  if "%EDITOR_ONLY%"=="1" (
    echo ^(testes pulados por editoronly^)
  ) else (
    echo ^(testes pulados por notest^)
  )
  goto done
)
"%CTEST%" --test-dir "%BDIR%" -C Release --parallel 4 -E "^(editor_selftest|window_api_switch)$" --output-on-failure
if errorlevel 1 goto fail_step
if "%SELFTEST%"=="1" (
  "%CTEST%" --test-dir "%BDIR%" -C Release -R "^editor_selftest$" --output-on-failure
  if errorlevel 1 goto fail_step
) else (
  echo ^(editor_selftest pulado por noselftest^)
)

:done
echo.
echo Done: Projeto Final\ToolEditor.exe
if "%RUN%"=="1" start "" "Projeto Final\ToolEditor.exe"
if "%DOUBLE_CLICK%"=="1" pause
exit /b 0

:show_help
echo Usage: build_editor.bat [gpu^|nodx12^|cpu] [notest] [editoronly] [noselftest] [cpp20] [run^|norun] [help^|-h^|/?]
echo   gpu          = Vulkan + OpenGL + Direct3D 12 (default, preset editor-gpu-dx12, out)
echo   nodx12       = Vulkan + OpenGL only (preset editor-gpu, build\editor-gpu)
echo   cpu          = CPU only (preset editor, build\editor)
echo   notest       = skip ctest and do not force TOOL_BUILD_TESTS=ON
echo   editoronly   = build only --target tool_editor and skip ctest (fast rebuild)
echo   noselftest   = run fast parallel ctest, skip editor_selftest
echo   cpp20        = build with -DTOOL_CXX23=OFF (default is ON)
echo   run / norun  = force launch / no launch of Projeto Final\ToolEditor.exe
echo   help / -h / /? = show this usage and exit 0
exit /b 0

:fail_step
echo.
echo ETAPA FALHOU. Veja detalhes acima ou em build_log.txt.
:pause_fail
if "%DOUBLE_CLICK%"=="1" pause
exit /b 1

:findcmake
set "CMAKE="
for %%E in (Insiders Preview Community Professional Enterprise BuildTools) do (
  for %%Y in (18 2026 2025 2022 2019) do (
    for %%P in ("%ProgramFiles%" "%ProgramFiles(x86)%") do (
      if exist "%%~P\Microsoft Visual Studio\%%Y\%%E\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" (
        if "%CMAKE%"=="" set "CMAKE=%%~P\Microsoft Visual Studio\%%Y\%%E\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
      )
    )
  )
)
exit /b 0

:findcmake_ctest
for %%E in (Insiders Preview Community Professional Enterprise BuildTools) do (
  for %%Y in (18 2026 2025 2022 2019) do (
    for %%P in ("%ProgramFiles%" "%ProgramFiles(x86)%") do (
      if exist "%%~P\Microsoft Visual Studio\%%Y\%%E\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\ctest.exe" (
        if "%CTEST%"=="ctest" set "CTEST=%%~P\Microsoft Visual Studio\%%Y\%%E\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\ctest.exe"
      )
    )
  )
)
exit /b 0
