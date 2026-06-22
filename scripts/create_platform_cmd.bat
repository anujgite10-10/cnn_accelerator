@echo off
REM Create Vitis Platform using XSCT (Command Line)

echo ========================================
echo Creating Vitis Platform from XSA
echo ========================================

set XSCT="C:\AMDDesignTools\2025.2\Vitis\bin\xsct.bat"
set WORKSPACE=C:\Users\Anuj\cnn_accelerator\vitis_workspace
set XSA_FILE=C:\Users\Anuj\cnn_accelerator\hardware_export\cnn_soc_wrapper.xsa

cd /d %WORKSPACE%

echo.
echo Running XSCT to create platform...
echo.

%XSCT% -eval "platform create -name cnn_soc_platform -hw %XSA_FILE% -out %WORKSPACE%; platform generate; exit"

echo.
echo ========================================
echo Platform creation complete!
echo Location: %WORKSPACE%\cnn_soc_platform
echo ========================================
pause
