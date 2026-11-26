# NOTICE / 第三方与许可说明

## 本仓库包含什么

只包含**本项目自己写的文件**：

- `src/RtssHalOverlay/` —— 共享内存导出源码（头文件 + 实现 + NVAPI 兼容垫片）
- `tools/` —— 共享内存测试程序、RTSS 插件枚举探针
- `plugins/rtsshal/` —— LibrePanel 侧的数据源插件
- `config/` —— 配置模板
- `docs/`、`README.md`、`LICENSE` —— 文档

这些文件用 MIT 许可证发布，见 `LICENSE`。

## 本仓库不包含什么

- RTSS（RivaTuner Statistics Server）本体、安装包、任何二进制
- RTSS SDK 的源码、头文件、静态库、示例工程
- 原版 `OverlayEditor.dll`、`OverlayEditor.cfg`、`.ovl` 布局文件、RTSS 资源
- NVIDIA NVAPI SDK（`nvapi.h`、`nvapi.lib` 等）
- AMD ADL / Intel IGCL SDK 文件
- Microsoft Visual Studio / MFC 运行库
- LibrePanel 本体

## 关于 Releases 里的 DLL

Releases 页面附带的 `RtssHalOverlay.dll` 是**基于 RTSS OverlayEditor 修改后编译的衍生二进制**，
不是本项目从零写的。它的文件属性里仍然保留原作者版权声明：

```text
Copyright © 2020-2024 by Alexey Nicolaychuk aka Unwinder
```

因此：

1. **它不受本仓库 MIT 许可证约束。**
2. 作者 **Unwinder / Guru3D 未授权**这次再分发，本仓库也没有获得任何形式的许可。
3. RTSS 是 freeware，不是开源软件。RTSS SDK 用于开发插件，并不等于允许公开再分发
   其源码或衍生二进制。
4. 所以这个 DLL 按"**现状、无任何担保**"提供。如果你决定再分发它（比如镜像、打包进你自己的
   分发版），风险由你承担。
5. 如果你收到权利人的移除要求，应当立即删除相关文件并配合处理。

## 关于 RTSS SDK

想自己编译的话，必须自己去装 RTSS 并取得其 SDK。**不要把 RTSS SDK 的文件提交到公开仓库。**
本仓库的 `docs/Integration.md` 只描述要改哪些地方，不附带 SDK 内容，就是为了守住这条线。

## 关于 NVIDIA NVAPI

公共 NVAPI SDK 自带 `License.txt`，按其条款为 MIT 许可。若你的 fork 里要 vendor NVAPI 文件，
必须同时保留那份许可文本。本仓库没有 vendor 任何 NVAPI 文件。

## 商标

RivaTuner、RTSS、MSI Afterburner、NVIDIA、AMD、Intel 等名称归各自权利人所有。
本项目与这些公司/作者**没有任何隶属、赞助或背书关系**。
