# Integration into an RTSS 7.3.7 SDK OverlayEditor project

This repository does not contain the RTSS SDK project. You must obtain the
RTSS SDK yourself and integrate the custom files into your local copy.

## 1. Copy custom files

From this repository:

- `src/RtssHalOverlay/HalSharedMemory.h`
- `src/RtssHalOverlay/HalSharedMemory.cpp`
- `src/RtssHalOverlay/nvapi_nda_compat.h`

Copy them into your local SDK OverlayEditor project directory.

Copy:

- `config/RtssHalOverlay.cfg.example`

to:

- `<RTSS>\Plugins\Client\RtssHalOverlay.cfg`

Copy:

- `plugins/rtsshal`

to your LibrePanel plugin directory.

A helper script is available:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\copy-custom-sources.ps1 -RtssOverlayEditorDir "D:\path\to\SDK\Plugins\Client\OverlayEditor" -PluginsClientDir "D:\path\to\RTSS\Plugins\Client"
```

## 2. Project changes

In the local `OverlayEditor.vcxproj`:

- Add `HalSharedMemory.cpp`.
- Add `nvapi_nda_compat.h`.
- Remove `PingThread.cpp` and `PingThread.h` from the build.
- Set `TargetName` to `RtssHalOverlay`.
- Set `OutDir` to `..\Plugins\Client\`.
- Remove explicit `OutputFile` if present.
- Update `.def` library name to `RtssHalOverlay`.
- Update resource `OriginalFilename` to `RtssHalOverlay.dll`.
- Link against the public NVIDIA NVAPI library if NVAPI support is desired.

## 3. Source integration summary

Apply these changes manually in your local RTSS SDK copy:

- `OverlayEditor.h`: include `HalSharedMemory.h`; declare global exporter.
- `OverlayEditor.cpp`: define global exporter; close it on plugin stop.
- `OverlayEditorClientWnd.cpp`:
  - read shared-memory / JSON config
  - create exporter
  - start a 100 ms timer for exporter updates
  - stop timer and close exporter on destroy
- `Overlay.cpp`:
  - remove the old per-overlay-refresh exporter call
  - remove all Ping address config and message handling
- `HAL.h/.cpp`:
  - remove Ping thread members and functions
  - initialize NVAPI and log-free handle GPU enumeration internally
- `HALDataSourcesList.cpp` / `HALDataSource.cpp`:
  - remove Ping data source registration and polling branch
- `HALImplementationNVAPI.cpp`:
  - add all HAL sources needed by the exporter
  - ensure exporter marks all sources dirty and calls async polling
  - use zero-based bit indices for NDA compat perf-policy IDs
- `NVAPIWrapper.cpp/.h`:
  - use public `nvapi.h`
  - include `nvapi_nda_compat.h` only for missing NDA-only symbols
  - keep proven `NvAPI_GPU_GetMemoryInfo` path for VRAM values
- `VendorStubs.h`:
  - remove NVAPI stub classes when real NVAPI implementation is used
- Settings UI, messages and macros:
  - remove Ping address setting/control/message/`%PingAddr%`

## 4. Important boundary

Do not commit the modified RTSS SDK source files to a public repository unless
you have explicit permission from the rights holder. This repository only
documents the integration steps.
