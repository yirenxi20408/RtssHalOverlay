# 共享内存 ABI（消费者必读）

本文是 `RTSSHalSharedMemory` 的数据契约。所有数值都在 VS 2022/2026 x86（`#pragma pack(push, 4)`）下实测确认。

## 名称与常量

| 项目 | 值 |
|---|---|
| 映射名 | `RTSSHalSharedMemory` |
| 互斥体名 | `RTSSHalSharedMemoryMutex` |
| 签名 `dwSignature` | `0x5348414C`（即多字符常量 `'SHAL'`） |
| 版本 `dwVersion` | `0x00010001` |
| 结构体大小 `dwStructSize` | `62884` 字节 |
| 指标容量 | `256` 条（`RTSS_HAL_MAX_METRICS`） |

> 注意：签名是 `'SHAL'` → `0x5348414C`。早期文档里写成 `0x4C414853` 是错的（那是"字节序反过来"的值），
> 以本文和 `HalSharedMemory.h` 里的宏为准。

## 校验顺序（必须做）

1. `dwSignature == 0x5348414C`
2. `dwVersion == 0x00010001`
3. `dwStructSize == 62884`（防止架构/版本不匹配）
4. `dwFlags & 0x00000001`（`RTSS_HAL_MEMORY_FLAG_VALID`）

任何一条不满足就当作"没有数据"处理，**不要强行解析**。

## 同步：seqlock

写入端用 `dwSeq` 做 seqlock：

- 写之前 `dwSeq++`（变成奇数）
- 写之后 `dwSeq++`（变回偶数）
- **奇数 = 正在写**，**偶数 = 稳定快照**

读取算法：

```text
1. seq1 = dwSeq
2. 若 seq1 是奇数 → 让出 CPU / 重试
3. 复制整个结构体
4. seq2 = dwSeq
5. 仅当 seq1 == seq2 且 seq2 为偶数时才接受这份数据
```

`qwHostQpcNs` 是 QPC 纳秒时间戳。**它不再变化 = 写入端已经停了**（RTSS 退出、插件被禁用、游戏退出）。

## 整体布局

`RTSS_HAL_SHARED_MEMORY` 共 62884 字节，各段偏移如下：

| 偏移 | 大小 | 内容 |
|---:|---:|---|
| 0 | 56 | 头部（12 个 DWORD + QPC 时间戳） |
| 56 | 308 | `RTSS_HAL_SHARED_FRAME frame` |
| 364 | 56 | `RTSS_HAL_SHARED_QUICK quick` |
| 420 | 244 × 256 | `RTSS_HAL_SHARED_METRIC metrics[256]` |

### 头部字段

| 偏移 | 类型 | 字段 |
|---:|---|---|
| 0 | DWORD | `dwSignature` |
| 4 | DWORD | `dwVersion` |
| 8 | DWORD | `dwStructSize` |
| 12 | DWORD | `dwFlags` |
| 16 | DWORD | `dwSeq`（seqlock） |
| 20 | DWORD | `dwSequence`（单调递增的发布计数） |
| 24 | DWORD | `dwUpdateTick`（`GetTickCount()`） |
| 28 | DWORD | `dwWriterProcessId`（写入者 PID，通常是 RTSS） |
| 32 | DWORD | `dwMetricCount`（**有效指标条数**，上界 256） |
| 36 | DWORD | `dwMetricCapacity` |
| 40 | DWORD | `dwReserved0` |
| 44 | DWORD | `dwReserved1` |
| 48 | ULONGLONG | `qwHostQpcNs`（QPC 纳秒） |

### `frame`（偏移 56，大小 308）

| 相对偏移 | 类型 | 字段 |
|---:|---|---|
| 0 | DWORD | `dwProcessId` |
| 4 | char[260] | `szProcessName` |
| 264 | float | `fltFramerate` |
| 268 | float | `fltFrametime`（**毫秒**） |
| 272 | float | `fltFramerateMin` |
| 276 | float | `fltFramerateAvg` |
| 280 | float | `fltFramerateMax` |
| 284 | float | `fltFramerate1Dot0PercentLow` |
| 288 | float | `fltFramerate0Dot1PercentLow` |
| 292 | ULONGLONG | `qwTimestamp` |
| 300 | DWORD | `dwFlags` |
| 304 | DWORD | `dwReserved` |

只有当 RTSS 正在跟踪某个应用时才有意义；`dwProcessId == 0` 表示当前没有游戏在跑。

### `quick`（偏移 364，大小 56）

12 个 float 依次排列，末尾是有效位掩码：

| 位 | 偏移 | 字段 | 含义 |
|---:|---:|---|---|
| 0x00000001 | 0 | `fltFps` | 当前 FPS |
| 0x00000002 | 4 | `fltFrametime` | 帧时间（ms） |
| 0x00000004 | 8 | `fltCpuFreqMhz` | CPU 频率（MHz） |
| 0x00000008 | 12 | `fltCpuLoad` | CPU 占用（%） |
| 0x00000010 | 16 | `fltCpuTemp` | CPU 温度（℃） |
| 0x00000020 | 20 | `fltGpuLoad` | GPU 占用（%） |
| 0x00000040 | 24 | `fltGpuTemp` | GPU 温度（℃） |
| 0x00000080 | 28 | `fltGpuPower` | GPU 功耗（W） |
| 0x00000100 | 32 | `fltMemLoad` | 内存占用（%） |
| 0x00000200 | 36 | `fltVramLoad` | 显存占用（%） |
| 0x00000400 | 40 | `fltGpuPerfCapMask` | NVIDIA PerfCap 位掩码 |
| 0x00000800 | 44 | `fltDisplayRefresh` | 显示器刷新率（Hz） |
| — | 48 | `dwValidMask` | 上面这些位 |
| — | 52 | `dwReserved` | |

**必须检查 `dwValidMask`**，对应位没置起来时该 float 是脏数据（通常是 0）。
`fltGpuPerfCapMask` 名字里带 `flt` 但装的是位掩码，转成整数用。

### `metrics[]`（偏移 420，每项 244 字节）

| 相对偏移 | 类型 | 字段 |
|---:|---|---|
| 0 | char[128] | `szName`（UTF-8/ANSI，如 `GPU.Core.Clock`） |
| 128 | char[32] | `szUnits`（如 `MHz`、`%`、`C`） |
| 160 | char[64] | `szGroup`（如 `GPU`、`CPU`、`RAM`） |
| 224 | DWORD | `dwId`（数据源内部 ID） |
| 228 | float | `fltValue` |
| 232 | float | `fltPollingTime` |
| 236 | DWORD | `dwFlags` |
| 240 | DWORD | `dwReserved` |

只消费 `dwFlags & 0x00000001`（`RTSS_HAL_METRIC_FLAG_VALID`）的项。
温度哨兵值（如 `255`）已由导出端过滤，不会出现。

## C++ 最小读取示例

```cpp
#include "HalSharedMemory.h"

CRtssHalSharedReader reader;

if (!reader.Open())
    return;                      // 插件没加载 / 没启用

RTSS_HAL_SHARED_MEMORY s;

while (reader.Read(s))           // 内部已处理 seqlock 重试与校验
{
    if (s.quick.dwValidMask & RTSS_HAL_QUICK_GPU_TEMP)
        printf("GPU %.0f C\n", s.quick.fltGpuTemp);

    for (DWORD i = 0; i < s.dwMetricCount; i++)
    {
        const RTSS_HAL_SHARED_METRIC& m = s.metrics[i];

        if (m.dwFlags & RTSS_HAL_METRIC_FLAG_VALID)
            printf("%-40s %10.3f %s\n", m.szName, m.fltValue, m.szUnits);
    }

    Sleep(100);
}
```

## Python 最小读取示例

不依赖任何第三方库，按固定偏移解析（下面的偏移与上表一致，已用真实映射验证）：

```python
import ctypes
import struct
from ctypes import wintypes

SIG, VER, SIZE = 0x5348414C, 0x00010001, 62884
METRIC_OFFSET, METRIC_SIZE = 420, 244

k32 = ctypes.WinDLL("kernel32", use_last_error=True)
k32.OpenFileMappingW.restype = wintypes.HANDLE
k32.OpenFileMappingW.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.LPCWSTR]
k32.MapViewOfFile.restype = ctypes.c_void_p
k32.MapViewOfFile.argtypes = [wintypes.HANDLE, wintypes.DWORD, wintypes.DWORD,
                              wintypes.DWORD, ctypes.c_size_t]

h = k32.OpenFileMappingW(0x0004, False, "RTSSHalSharedMemory")   # FILE_MAP_READ
if not h:
    raise SystemExit("OpenFileMapping failed - is RtssHalOverlay.dll loaded?")

buf = ctypes.string_at(k32.MapViewOfFile(h, 0x0004, 0, 0, 0), SIZE)

sig, ver, size, flags, seq, _, _, pid, count, cap = struct.unpack_from("<10I", buf, 0)
if (sig, ver, size) != (SIG, VER, SIZE):
    raise SystemExit("layout mismatch")
if seq & 1:
    raise SystemExit("writer busy, retry")

gpu_temp = struct.unpack_from("<f", buf, 364 + 24)[0]   # quick.fltGpuTemp
mask = struct.unpack_from("<I", buf, 364 + 48)[0]       # quick.dwValidMask

if mask & 0x40:
    print(f"gpu.temp = {gpu_temp:.1f} C")

for i in range(count):
    base = METRIC_OFFSET + i * METRIC_SIZE
    name = buf[base:base + 128].split(b"\0")[0].decode(errors="replace")
    value = struct.unpack_from("<f", buf, base + 228)[0]
    print(f"{name:40s} = {value:10.3f}")
```

> 32 位 Python 与 64 位 Python 都能读，映射是系统级的，与位数无关。

## 版本演进规则

- 任何字段增删都改 `dwVersion`
- 只追加到末尾也改版本；消费者靠 `dwStructSize` 防御不匹配
- 当前 `dwMetricCapacity` 固定 256，不会动态扩
