# Validation Summary

The following results were confirmed on the target machine during development.

## Passed

- Plugin enumeration by `Plugins\Client` directory was confirmed.
- `RtssHalOverlay` appears in the RTSS plugin list.
- Shared memory mapping stays resident after plugin enable and RTSS restart.
- Root cause of large-scale null HAL metrics was identified and fixed:
  exporter must mark all HAL sources dirty and call async polling.
- FPS entry selection fixed by falling back to active RTSS app entries.
- Frametime unit fixed to milliseconds.
- Min/avg/max scaling confirmed against RTSS UI.
- VRAM regression from `NvAPI_GPU_GetMemoryInfoEx` reverted to the proven legacy path.
- Temperature sentinel `255 C` filtered.
- 100 ms shared-memory export timer confirmed active.
- Build is clean: 0 errors and 0 warnings.

## Current defaults

- JSON output disabled.
- Custom runtime log file removed.
- Ping/network latency source removed.
- Shared-memory export interval: 100 ms.

## Known limitations

- NVIDIA NDA-only data such as some PerfCap, fan, voltage and power-percent
  sources are unavailable with the public NVAPI SDK.
- Old runtime log files on an existing machine are not deleted automatically.
  Delete `%LOCALAPPDATA%\LibrePanel\RtssHalOverlay.log` manually if present.
