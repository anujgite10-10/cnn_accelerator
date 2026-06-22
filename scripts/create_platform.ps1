# PowerShell script to create Vitis platform using xsct command-line

$XSCT = "C:\AMDDesignTools\2025.2\Vitis\bin\xsct.bat"
$WORKSPACE = "C:\Users\Anuj\cnn_accelerator\vitis_workspace"
$XSA_FILE = "C:\Users\Anuj\cnn_accelerator\hardware_export\cnn_soc_wrapper.xsa"
$PLATFORM_NAME = "cnn_soc_platform"

# Create workspace directory if it doesn't exist
if (-not (Test-Path $WORKSPACE)) {
    New-Item -ItemType Directory -Path $WORKSPACE | Out-Null
}

# Create TCL script for xsct - use forward slashes for TCL
$WORKSPACE_TCL = $WORKSPACE -replace '\\', '/'
$XSA_FILE_TCL = $XSA_FILE -replace '\\', '/'

$tclScript = @"
setws $WORKSPACE_TCL
platform create -name $PLATFORM_NAME -hw $XSA_FILE_TCL
platform generate
puts "Platform created successfully at: $WORKSPACE_TCL/$PLATFORM_NAME"
exit
"@

$tclFile = "$WORKSPACE\create_platform.tcl"
$tclScript | Out-File -FilePath $tclFile -Encoding ASCII

Write-Host "Creating platform from XSA file..." -ForegroundColor Cyan
Write-Host "Workspace: $WORKSPACE" -ForegroundColor Yellow
Write-Host "XSA: $XSA_FILE" -ForegroundColor Yellow
Write-Host ""

# Run xsct with the TCL script
& $XSCT $tclFile

Write-Host ""
Write-Host "Done! Check output above for success/errors." -ForegroundColor Green
