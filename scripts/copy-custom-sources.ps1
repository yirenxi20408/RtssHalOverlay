param(
    [Parameter(Mandatory = $true)]
    [string] $RtssOverlayEditorDir,

    [Parameter(Mandatory = $true)]
    [string] $PluginsClientDir
)

$repoRoot = Split-Path -Parent $PSScriptRoot

New-Item -ItemType Directory -Force -Path $RtssOverlayEditorDir | Out-Null
New-Item -ItemType Directory -Force -Path $PluginsClientDir | Out-Null

Copy-Item "$repoRoot\src\RtssHalOverlay\HalSharedMemory.h" "$RtssOverlayEditorDir\HalSharedMemory.h" -Force
Copy-Item "$repoRoot\src\RtssHalOverlay\HalSharedMemory.cpp" "$RtssOverlayEditorDir\HalSharedMemory.cpp" -Force
Copy-Item "$repoRoot\src\RtssHalOverlay\nvapi_nda_compat.h" "$RtssOverlayEditorDir\nvapi_nda_compat.h" -Force
Copy-Item "$repoRoot\config\RtssHalOverlay.cfg.example" "$PluginsClientDir\RtssHalOverlay.cfg" -Force

Write-Host "Custom source files copied."
Write-Host "Next: follow docs/Integration.md to patch the RTSS SDK project."
