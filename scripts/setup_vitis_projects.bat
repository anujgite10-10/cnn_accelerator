@echo off
REM Vitis Project Automation Script (Windows Batch)
REM Creates Platform and Application projects

setlocal enabledelayedexpansion

set VITIS=vitis
set WORKSPACE=C:\Users\Anuj\cnn_accelerator\vitis_workspace
set XSA_FILE=C:\Users\Anuj\cnn_accelerator\hardware_export\cnn_soc_wrapper.xsa
set PLATFORM_NAME=cnn_soc_platform
set APP_NAME=cnn_soc_app
set SOURCE_FILE=C:\Users\Anuj\cnn_accelerator\software\src\cnn_soc_app_main.c

echo ==========================================
echo Vitis Project Setup Script
echo ==========================================
echo Workspace:  %WORKSPACE%
echo XSA File:   %XSA_FILE%
echo Platform:   %PLATFORM_NAME%
echo Application: %APP_NAME%
echo ==========================================
echo.

REM Create workspace directory
if not exist "%WORKSPACE%" (
    echo [1] Creating workspace directory...
    mkdir "%WORKSPACE%"
    echo [OK] Workspace created
) else (
    echo [1] Workspace already exists
)
echo.

REM Create Platform Project
echo [2] Creating Platform Project...
call %VITIS% -mode batch -workspace "%WORKSPACE%" ^
    -name %PLATFORM_NAME% -type platform -xsa "%XSA_FILE%"
if errorlevel 1 (
    echo [ERROR] Platform creation failed
) else (
    echo [OK] Platform project created
)
echo.

REM Build Platform Project
echo [3] Building Platform Project...
call %VITIS% -mode batch -workspace "%WORKSPACE%" -build %PLATFORM_NAME%
if errorlevel 1 (
    echo [ERROR] Platform build failed
) else (
    echo [OK] Platform built successfully
)
echo.

REM Create Application Project
echo [4] Creating Application Project...
call %VITIS% -mode batch -workspace "%WORKSPACE%" ^
    -name %APP_NAME% -type application ^
    -platform %PLATFORM_NAME% -processor microblaze_0 ^
    -language c -template "Hello World"
if errorlevel 1 (
    echo [ERROR] Application creation failed
) else (
    echo [OK] Application project created
)
echo.

REM Copy source file (optional - only if file exists)
if exist "%SOURCE_FILE%" (
    echo [5] Copying application source code...
    set APP_SRC=%WORKSPACE%\%APP_NAME%\src\helloworld.c
    copy "%SOURCE_FILE%" "!APP_SRC!"
    echo [OK] Source code copied to !APP_SRC!
) else (
    echo [5] Source file not found at %SOURCE_FILE%
    echo    You can manually copy cnn_soc_app_main.c to the src/ folder
)
echo.

REM Build Application Project
echo [6] Building Application Project...
call %VITIS% -mode batch -workspace "%WORKSPACE%" -build %APP_NAME%
if errorlevel 1 (
    echo [ERROR] Application build failed
) else (
    echo [OK] Application built successfully
)
echo.

echo ==========================================
echo Vitis Setup Complete!
echo ==========================================
echo.
echo Next Steps:
echo 1. Open Vitis workspace: %WORKSPACE%
echo 2. Connect FPGA board and program bitstream (from Vivado)
echo 3. In Vitis, right-click %APP_NAME% ^> Run As ^> Launch on Hardware
echo.
echo ==========================================
pause
