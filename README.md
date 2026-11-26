# RtssHalOverlay

把 [RivaTuner Statistics Server](https://www.guru3d.com/download/rtss-rivatuner-statistics-server-download/)（RTSS）
OverlayEditor 插件采集到的 **HAL 硬件监控数据**，通过命名共享内存 `RTSSHalSharedMemory`
公开给任意外部程序读取。

一句话：**让 RTSS 已经采集到的 CPU / GPU / 内存 / 帧率数据，能被你自己的程序读到。**

[下载已编译的 DLL](../../releases/latest) · [安装使用](docs/安装与使用.md) · [共享内存 ABI](docs/SharedMemory-ABI.md) · [自己编译](docs/Build-and-Deploy.md)

> **English summary** — An unofficial patched build of the RTSS OverlayEditor plugin that
> publishes the full HAL (NVAPI / ADL / IGCL) metric set through the named shared memory
> `RTSSHalSharedMemory`, so third-party apps can consume RTSS hardware telemetry without
> re-implementing GPU/CPU sensor polling. The prebuilt DLL is distributed on the Releases
> page as an unofficial derivative binary; read `NOTICE.md` before redistributing it.

---

## 为什么需要这个

RTSS 的 OverlayEditor 已经能把 NVAPI / ADL / IGCL 采到的传感器数据画在 OSD 上，
但这些数据**没有任何对外开放的读取接口**：

- RTSS 自己的共享内存（`RTSSSharedMemory`）只有每个进程的帧率表，没有硬件传感器；
- HWiNFO / MSI Afterburner 的共享内存只覆盖部分指标，而且必须额外常驻一个采集程序；
- 想在自制小屏面板、Stream Deck 插件、录屏工具里用 HAL 指标，只能自己重写一遍 NVAPI 采集，
  还要处理 PerfCap、显存、VBlank、多 GPU 枚举这些坑。

本项目直接接管 OverlayEditor 的 HAL 数据源，把结果每 100 ms 打成一个**定长结构体**写进共享内存。
外部程序 `OpenFileMapping` 打开就能读，不需要 COM、不需要 socket、不需要装任何额外运行时。

覆盖层本身的显示功能完全保留，只是换了个名字（`RtssHalOverlay.dll`），
这样原版 `OverlayEditor.dll` 可以继续留在机器上、只需在插件列表里禁用它。

## 特性

- 导出**全量 HAL 指标**（最多 256 条，含名称 / 单位 / 分组 / 数值 / 采样时间）
- 额外提供一份常用值的 `quick` 快照：FPS、帧时间、CPU 频率 / 占用 / 温度、
  GPU 占用 / 温度 / 功耗、内存占用、显存占用、PerfCap、显示器刷新率
- 帧统计：当前 / 最小 / 平均 / 最大 FPS、1% Low、0.1% Low、进程名与 PID
- seqlock 无锁快照，读取端不会读到写了一半的数据
- QPC 纳秒时间戳，读取端可以判断数据是否还在刷新
- 100 ms 刷新一次（10 Hz），最小可配到 50 ms
- 可选 JSON 文件输出（默认关闭）
- 移除了原版的运行时日志文件和 Ping / 网络延迟功能

## 快速开始（直接用现成 DLL）

**1. 下载**

打开 [Releases](../../releases/latest)，下载最新的 `RtssHalOverlay-v*-win32.zip`，
解压得到：

```text
RtssHalOverlay.dll
RtssHalOverlay.cfg
SharedMemoryTest.exe
使用说明.txt
文件校验.txt
```

**2. 安装**

把 `RtssHalOverlay.dll` 和 `RtssHalOverlay.cfg` 一起复制到 RTSS 的插件目录：

```text
C:\Program Files (x86)\RivaTuner Statistics Server\Plugins\Client\
```

> 找不到目录？RTSS 主界面 → **Setup** → **Plugins** 标签页会列出从这个目录加载的插件。
> 两个文件**必须放在同一目录**，`RtssHalOverlay.cfg` 缺失时插件会使用默认配置。

**3. 切换插件**

在 RTSS 的 Plugins 标签页里：

- 取消勾选原版 `OverlayEditor`
- 勾选 `RtssHalOverlay`

**4. 重启 RTSS**（托盘图标右键 → 退出，再重新打开）

**5. 验证**

```powershell
.\SharedMemoryTest.exe 3
```

正常输出大致是：

```text
[0] sig=0x5348414C ver=0x00010001 seq=36 update=... pid=1234 count=113 qpc=...
     fps=144.02 frametime=6.943 ms
     cpu.freq=4900.0 MHz
     cpu.load=23.45 %
     cpu.temp=58.00 C
     gpu.load=97.50 %
     gpu.temp=64.00 C
     gpu.power=310.25 W
     mem.load=41.20 %
     gpu.mem.load=63.00 %
     display.refresh=144.00 Hz
     [00] GPU.Core.Clock                           = 2610.000 MHz
     ...
```

关键是 `sig=0x5348414C`、`ver=0x00010001`、`count` 不为 0、`seq` 是偶数。
`OpenFileMapping failed` 说明插件没加载或没有启用。

## 系统要求

| 项目 | 要求 |
|---|---|
| 系统 | Windows 10 / 11（x64 系统跑 32 位插件，正常） |
| RTSS | 7.3.x，实测 7.3.5 与 7.3.7 |
| 运行库 | VC++ 2015-2022 运行库（`VCRUNTIME140.dll`、`MSVCP140.dll`、`mfc140.dll`） |
| 显卡 | NVIDIA 走 NVAPI（主要路径）；AMD ADL / Intel IGCL 在当前构建里是编译期桩 |
| 位数 | **仅 32 位（x86）**。RTSS 是 32 位进程，64 位 DLL 加载不进去 |

RTSS 本身是 freeware，**不包含在本仓库里**，需要你自己装。

## 谁适合用 / 不适合

适合：

- 想给自制监控面板、小屏、桌面小工具喂实时硬件数据
- 需要一个"已经在跑、且带 NVIDIA PerfCap / 显存 / 1% Low"的数据源
- 只想读数据，不想自己碰 NVAPI / ADL

不适合：

- 只是想在游戏里看 OSD —— 原版 OverlayEditor 就够了，不需要本项目
- 需要 AMD / Intel 显卡完整传感器 —— 当前构建的这两条路径没接通
- 需要 64 位插件

## 在自己的程序里读取

C++ 直接复用 `src/RtssHalOverlay/HalSharedMemory.h`：

```cpp
#include "HalSharedMemory.h"

CRtssHalSharedReader reader;

if (reader.Open())
{
    RTSS_HAL_SHARED_MEMORY s;

    if (reader.Read(s))          // 内部做 seqlock 重试
    {
        printf("%.1f FPS, GPU %.0f C\n", s.frame.fltFramerate, s.quick.fltGpuTemp);
    }
}
```

其他语言按固定偏移解析即可，最小 Python 示例见
[docs/SharedMemory-ABI.md](docs/SharedMemory-ABI.md#python-最小读取示例)。
完整布局、偏移和校验规则都在那份文档里。

## 配置

`RtssHalOverlay.cfg`（与 DLL 同目录）：

```ini
[Settings]
Layout=GameStats.ovl
SharedMemoryEnabled=1
SharedJsonEnabled=0
SharedJsonPath=
SharedJsonIntervalMs=1000
SharedMemoryIntervalMs=100
```

| 键 | 默认 | 说明 |
|---|---|---|
| `Layout` | `GameStats.ovl` | 启动时加载的 OSD 布局文件 |
| `SharedMemoryEnabled` | `1` | 是否创建 `RTSSHalSharedMemory` 映射 |
| `SharedJsonEnabled` | `0` | 是否额外写 JSON 文件。**默认关闭** |
| `SharedJsonPath` | 空 | 留空则用 `%LOCALAPPDATA%\LibrePanel\hal.json` |
| `SharedJsonIntervalMs` | `1000` | JSON 写入间隔 |
| `SharedMemoryIntervalMs` | `100` | 共享内存刷新间隔，最小 `50` |

改完配置需要重启 RTSS 生效。旧配置里没有 `SharedJsonEnabled` 时，它跟随 `SharedMemoryEnabled`。

## 自己编译

仓库**不包含** RTSS SDK 工程，只包含改动文件。你需要在本机装好的 RTSS SDK 里
把 `src/RtssHalOverlay/` 的源文件合进去，再改名构建。步骤见
[docs/Build-and-Deploy.md](docs/Build-and-Deploy.md) 和 [docs/Integration.md](docs/Integration.md)。

## 已知限制

- 公开版 NVAPI 拿不到的 NDA 独占数据（部分 PerfCap 位、风扇、电压、功耗百分比）不可用
- AMD / Intel 传感器路径是编译期桩，实际不采集
- 仅测过 RTSS 7.3.5 / 7.3.7；其他版本大概率能用但没有验证
- 每次 RTSS 重启插件会重新创建映射，读取端需要重新 `Open()`（已做失败重试即可）
- 与原始 `OverlayEditor.dll` **不能同时启用**，否则覆盖层会画两遍

## 仓库边界

本仓库只放**自己写的部分**：共享内存导出源码、消费端插件、测试工具、配置模板、文档。
**不包含** RTSS 安装文件、RTSS SDK 源码或头文件、原版 `OverlayEditor.dll`、NVAPI SDK 文件。
详见 [NOTICE.md](NOTICE.md)。

## 免责声明

- 本项目是**非官方**改动，与 Unwinder / Guru3D 无关，未获其认可或支持
- 插件在 RTSS 进程内运行，代码缺陷可能让 RTSS 崩溃；装之前请确认你接受这个风险
- 只改显示和数据导出，**不涉及反作弊规避**，也不修改任何游戏
- 用本插件导致的任何问题（封号、数据错误、系统异常）由使用者自行承担
- 反作弊对 RTSS 叠加层的判定由游戏厂商决定，与本项目无关

## 许可证

本仓库自己写的代码用 MIT，见 [LICENSE](LICENSE)。
⚠️ **该许可证不覆盖 Releases 里那个 DLL** —— 它是基于 RTSS OverlayEditor 的衍生二进制，
版权归原作者，见 [NOTICE.md](NOTICE.md)。商用或二次分发前请自行评估。
