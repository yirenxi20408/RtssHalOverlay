# Changelog

本项目版本号沿用 OverlayEditor 的 `1.10.0.x` 作为基础，再带自己的修订号。

## v1.10.0 — 首个公开发布

首个可以把 DLL 直接发给别人用的版本。

### 新增

- 自定义 HAL 共享内存导出器（`HalSharedMemory.h/.cpp`），映射名 `RTSSHalSharedMemory`
- 全量指标导出（最多 256 条）+ `quick` 常用值快照
- seqlock 无锁同步 + QPC 纳秒时间戳
- 帧统计：当前 / 最小 / 平均 / 最大 FPS、1% Low、0.1% Low、进程名与 PID
- 共享内存 C++ 读取器 `CRtssHalSharedReader`
- LibrePanel 数据源插件骨架（`plugins/rtsshal`）
- 共享内存测试程序（`tools/SharedMemoryTest`）
- RTSS 插件目录枚举探针（`tools/RtssPluginProbe`）
- `RtssHalOverlay.cfg.example`，JSON 输出默认关闭
- ABI / 集成 / 构建部署 / 验证四份文档

### 变更

- 插件输出名改为 `RtssHalOverlay.dll`，可与原版并存（不同时启用）
- 共享内存导出间隔默认 100 ms（10 Hz）
- 移除 Ping / 网络延迟监测功能（`PingThread` 不再参与编译）
- 移除自定义运行时日志文件功能
- 修正 ABI 文档中的签名值：应为 `0x5348414C`（`'SHAL'`）

### 修复

- seqlock 初始相位错误
- 全量指标导出时 HAL 数据源未标脏、未触发异步轮询（导致大量指标为 null）
- FPS 应用条目选择回退到 RTSS 活跃条目
- 帧时间单位统一为毫秒
- 温度哨兵值 `255` 未过滤
- 用 `NvAPI_GPU_GetMemoryInfoEx` 替换导致的显存回退，改回已验证的 `NvAPI_GPU_GetMemoryInfo`
- 构建警告与 MSB8012 输出路径不匹配
