# 发布到 GitHub

这份是写给仓库维护者自己的，说明怎么更新和发新版本。

## 当前状态

| 项目 | 值 |
|---|---|
| 仓库 | <https://github.com/yirenxi20408/RtssHalOverlay> |
| 最新 Release | <https://github.com/yirenxi20408/RtssHalOverlay/releases/latest> |
| 已发布版本 | `v1.10.0` |
| Git | `C:\Program Files\Git\cmd\git.exe`（2.55.0.3） |
| gh CLI | 本机免安装版 `D:\RtssDllEditor\_tools\bin\gh.exe`（未装系统 MSI，因为需要管理员权限） |

`gh auth setup-git` 已经配好在 git 的凭据里，`git push` 不会再弹登录窗口。

## 以后更新源码

改完文件直接提交推送（仓库本地身份已配好 `Cikie <142199731+yirenxi20408@users.noreply.github.com>`，
提交会正确关联到 GitHub 账号，且不暴露真实邮箱）：

```powershell
cd D:\RtssDllEditor\GitHubCleanRepo
git add -A
git status              # 先看一眼，确认没有 RTSS 文件或 DLL 混进来
git commit -m "fix: ..."
git push
```

> `git` 不在 PATH 里时，用全路径 `C:\Program Files\Git\cmd\git.exe`。

## 发版（把 DLL 挂上去）

**DLL 不进 git 历史，走 Release 附件。** 仓库里的 `.gitignore` 已经把 `*.dll` / `*.exe` 排除了。

### 1. 打版本 tag

```powershell
git tag -a v1.10.0 -m "RtssHalOverlay v1.10.0 - first public build"
git push origin v1.10.0
```

### 2. 生成发布包

在仓库根目录：

```powershell
$ver   = "v1.10.0"
$stage = "_release\RtssHalOverlay-$ver-win32"
New-Item -ItemType Directory -Force $stage | Out-Null

# DLL 和测试程序来自构建输出，不进 git
Copy-Item "..\OverlayEditor_Delivery\产物\RtssHalOverlay.dll"        $stage
Copy-Item "..\OverlayEditor_Delivery\产物\RtssHalOverlay.cfg"        $stage
Copy-Item "..\OverlayEditor_Delivery\测试程序\SharedMemoryTest.exe"   $stage
Copy-Item "docs\使用说明.txt"                                        $stage

# 包内每个文件的校验值
$lines = Get-ChildItem $stage -File | Sort-Object Name | ForEach-Object {
    "{0}  {1}" -f (Get-FileHash $_.FullName -Algorithm SHA256).Hash.ToLower(), $_.Name
}
[System.IO.File]::WriteAllLines("$stage\文件校验.txt", $lines, (New-Object System.Text.UTF8Encoding($false)))

Compress-Archive -Path "$stage\*" -DestinationPath "_release\RtssHalOverlay-$ver-win32.zip" -Force

# 发版时贴出来的是 zip 本身的校验值
$h = (Get-FileHash "_release\RtssHalOverlay-$ver-win32.zip" -Algorithm SHA256).Hash.ToLower()
[System.IO.File]::WriteAllText("_release\SHA256SUMS.txt", "$h  RtssHalOverlay-$ver-win32.zip`n",
    (New-Object System.Text.UTF8Encoding($false)))
```

### 3. 网页上传

1. 打开仓库 → 右侧 **Releases** → **Draft a new release**
2. **Choose a tag** → 选刚推的 `v1.10.0`
3. **Release title**：`v1.10.0 — 首个公开版本`
4. **Describe this release**：粘贴 `release-notes/v1.10.0.md` 的内容
5. 把 `RtssHalOverlay-v1.10.0-win32.zip` 和 `SHA256SUMS.txt` 拖进 **Attach binaries** 区域
6. 点 **Publish release**

发完之后 README 顶部的 `../../releases/latest` 链接会自动指到最新版本，不用改 README。

### 也可以用命令行发（推荐，本仓库就是这么发的）

```powershell
& "D:\RtssDllEditor\_tools\bin\gh.exe" release create v1.10.0 `
  "_release\RtssHalOverlay-v1.10.0-win32.zip" `
  "_release\SHA256SUMS.txt" `
  --title "v1.10.0 — 首个公开版本" `
  --notes-file "release-notes\v1.10.0.md" `
  --latest
```

> `gh` 没有装到系统里（MSI 需要管理员权限），用全路径调用。

要发新 DLL 就升版本号、准备新一版 `release-notes\vX.Y.Z.md`、打新 tag、重复上面的发版流程。
**不要**为了更新 DLL 而 `git add -f` 把 DLL 塞进仓库——那样仓库会迅速膨胀，
而且每次拉取都拖一个大二进制。

## 发布前检查清单

- [ ] `git status` 里没有 `RivaTuner Statistics Server/`、`OverlayEditor.dll`、`nvapi-main/`
- [ ] 没有任何 `.dll` / `.exe` / `.lib` 被提交（`git ls-files | Select-String -Pattern '\.(dll|exe|lib|sys)$'` 应该没输出）
- [ ] `NOTICE.md` 里关于 DLL 未获授权的声明还在
- [ ] `LICENSE` 的 SCOPE NOTE 还在（明确 MIT 不覆盖那个 DLL）
- [ ] README 里的下载链接是相对路径 `../../releases/latest`
- [ ] Release 说明里写了 DLL 的来源和免责声明

## 出事了怎么办

如果 Unwinder / Guru3D 或 GitHub 提出移除要求：

1. 先把 Release 里的 DLL 附件删掉（Release 页面 → Edit → 删除资产）
2. 需要的话把整条 tag 和 release 删掉：
   ```powershell
   git push origin --delete v1.10.0
   git tag -d v1.10.0
   ```
3. 仓库里只留源码和文档是可以继续存在的
4. 在 README 里加一行说明为什么不再提供预编译二进制

源码部分（共享内存导出、测试工具、文档）是自己写的，不受这个影响。
