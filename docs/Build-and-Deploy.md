# Build and Deploy

## Build

This repository does not contain a complete RTSS SDK project. Build is done in
a local RTSS 7.3.7 SDK copy after integration.

1. Open your local `OverlayEditor.sln` from the RTSS SDK.
2. Select `Release | Win32`.
3. Ensure the project integrates files from `src/RtssHalOverlay`.
4. Ensure the target name is `RtssHalOverlay`.
5. Build.

The output should be:

```text
<RTSS>\Plugins\Client\RtssHalOverlay.dll
```

## Deploy

Copy:

```text
RtssHalOverlay.dll
RtssHalOverlay.cfg
```

to:

```text
<RTSS>\Plugins\Client\
```

Then:

1. Open RTSS plugin list.
2. Disable original `OverlayEditor`.
3. Enable `RtssHalOverlay`.
4. Restart RTSS.

Do not run both plugins at the same time.

## Shared-memory test

Build `tools/SharedMemoryTest`, then run:

```text
SharedMemoryTest.exe 3
```

Check:

- `sig=0x4C414853`
- `ver=0x00010001`
- even `dwSeq`
- `dwSeq` changes about 20 times per 2 seconds at 100 ms export interval
- metric count is non-zero
- quick values are present

## JSON

JSON is disabled by default:

```ini
SharedJsonEnabled=0
```

If enabled, the default path is:

```text
%LOCALAPPDATA%\LibrePanel\hal.json
```

JSON writes are atomic via temporary file plus `MoveFileEx`.

## Plugin probe

`tools/RtssPluginProbe` can be built and placed into `Plugins\Client` to verify
that RTSS enumerates DLL plugins by directory.
