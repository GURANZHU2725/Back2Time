# Back2Time 构建和维护

日常改动从 [v2](v2/) 开始。根目录的 [build.ps1](build.ps1) 用于 1.0 和旧版升级比对，当前插件的构建入口是 [v2/build.ps1](v2/build.ps1)。

[使用说明](v2/README.md) · [代码位置](#代码位置) · [分项复测](#分项复测) · [更新版本](#更新版本) · [许可和素材](#许可和素材)

## 第一次构建

在 Windows x64 上用 **PowerShell 7.4 或更高版本** 打开项目根目录。这里记录的是 2.8.0 实测环境。

- OBS Studio 32.0.2 x64 安装在默认位置 `%ProgramFiles%\obs-studio`。脚本使用其中的 DLL 和 Qt 运行库。
- 命令行能找到 Python 3.11 以上版本、`curl.exe`、MSYS2 UCRT64 的 `gcc.exe` 与 `windres.exe`。本次使用 GCC 15.2.0、GNU ld 2.46。录制测试还需要 `ffmpeg.exe` 和 `ffprobe.exe`。
- 先运行 `python --version`。如果打开了 Microsoft Store，检查 `Get-Command python.exe -All`，把已安装的 Python 目录放在当前终端 PATH 的 WindowsApps 之前。打包脚本也会调用 `python.exe`。

```powershell
python .\v2\prepare.py
.\v2\build.ps1
.\v2\unit.ps1
```

[prepare.py](v2/prepare.py) 按 [toolchain.json](v2/toolchain.json) 下载 MSVC、Windows SDK 和 Qt，核对 SHA-256 后解压至 `build/sdk/`。已有同名压缩包会先校验再复用。日常修改从第二条命令开始即可。

生成的 `dist/v2.8/Back2Time-2.8.0-Setup-x64.exe` 和 `dist/v2.8/back2time.dll` 都未签名。构建不会安装插件。可用下列命令与 [2.8.0 实测记录](docs/v2.8.0/verification.md#安装与录制回归) 末尾的文件表核对。

~~~powershell
Get-FileHash -Algorithm SHA256 -LiteralPath .\dist\v2.8\Back2Time-2.8.0-Setup-x64.exe, .\dist\v2.8\back2time.dll
~~~

### 从空目录恢复

- **升级比对**　安装器用原始 1.0.0 DLL 的字节识别旧安装。若本地 `dist/back2time.dll` 缺失或校验不符，构建会在 `build/obj/legacy/` 重建比对文件并校验。只有这份比对文件复现了初版的事件编号和链接地址。不要把它安装进 OBS。
- **遇到比对失败**　检查 GCC、链接器与 OBS 版本。若保留了原始 1.0.0 DLL，可核对 [构建脚本中的 SHA-256](v2/build.ps1)，确认一致后放回 `dist/back2time.dll`。普通 1.0 构建使用修正后的事件编号，不能代替原始文件。
- **更新记录**　[releases.json](v2/releases.json) 由 [version.rc](v2/version.rc) 原样嵌入 DLL。[Git 属性](.gitattributes) 保留它的换行字节。只改换行也会改变 DLL 和安装包的校验值。

## 代码位置

| 想改的地方 | 先看这些文件 |
| --- | --- |
| OBS 加载、退出和菜单 | [plugin.cpp](v2/plugin.cpp)、[obs.hpp](v2/obs.hpp)、[共享 API 声明](src/obs_api.h) |
| 应用匹配、规则保存、自动启停 | [model.hpp](v2/model.hpp)、[engine.hpp](v2/engine.hpp) |
| 录像、回放与色彩 | [record.hpp](v2/record.hpp)、[replay.hpp](v2/replay.hpp)、[hdr.hpp](v2/hdr.hpp) |
| 主窗口、规则编辑与全局偏好 | [studio.hpp](v2/studio.hpp)、[editor.hpp](v2/editor.hpp)、[settings-pages.hpp](v2/settings-pages.hpp) |
| AI 请求和前台窗口截图 | [vision.hpp](v2/vision.hpp) |
| 角标、保存提示和音效 | [game-badge.hpp](v2/game-badge.hpp)、[saved-badge.hpp](v2/saved-badge.hpp)、[sound.hpp](v2/sound.hpp) |
| 版本号、安装包和升级识别 | [release.ps1](v2/release.ps1)、[pack.py](v2/pack.py)、[setup.c](v2/setup.c) |

## 分项复测

改了录制逻辑或打包流程，先跑下面两组。它们在 `build/` 下复制便携 OBS，解出安装包中的 DLL，用纯色场景测试。第一组覆盖全程录像，第二组增加回放测试。脚本校验输出的帧率、音轨并做全流解码。

```powershell
.\v2\integration.ps1 -Package -Advanced
.\v2\integration.ps1 -Package -Advanced -Replay
```

这套 [便携环境](tests/portable.ps1) 不加载显示器、窗口、摄像头和系统音频采集模块。它能验证录制流程。真实游戏是否黑屏、混音器收到了什么声音，仍需另外试录。AI 单元测试在本机组装请求，用模拟响应验证判断逻辑。

### 安装器升级

```powershell
.\v2\installer-test.ps1
```

这项测试还需要历版原始 DLL。1.0.0 放在 `dist/back2time.dll`，2.0.0 放在 `dist/v2/back2time.dll`，2.1 至 2.7 分别放在 `dist/v2.1/` 至 `dist/v2.7/`。这些文件单独归档，Git 里没有。新检出的目录可以先用上面的 `-Package` 完成当前安装包的自检、解包和录制测试。

### 界面与角标

```powershell
.\v2\qa-badge.ps1 -Film
.\v2\qa-capture.ps1
.\v2\qa-display.ps1
.\v2\qa-game.ps1
.\v2\qa-ui.ps1 -HistoryFilm -Rebuild -Hybrid
.\v2\qa-ui.ps1 -History -Reduced
.\v2\qa-ui.ps1 -Empty
.\v2\qa-ui.ps1
.\v2\qa-ui.ps1 -Reopen
.\v2\qa-ui.ps1 -Hybrid
.\v2\qa-ui.ps1 -Prefs -Hybrid
.\v2\qa-ui.ps1 -Estimate profile
.\v2\qa-ui.ps1 -Estimate tracks
.\v2\qa-ui.ps1 -Estimate live
.\v2\qa-ui.ps1 -Timed
.\v2\qa-ui.ps1 -Movie -Hybrid
.\v2\qa-ui.ps1 -Live
```

- `qa-badge` 在隔离桌面验证角标，`-Film` 导出无声预览。`qa-capture` 只采集两个测试窗口。`qa-display` 读取 HDR 状态和参考白。`qa-game` 模拟前台窗口选择，在便携 OBS 中实际录制和保存回放。
- `qa-ui` 共用 `build/visual-qa/`，逐条执行。改测试代码后加 `-Rebuild`。`-Reopen` 紧接普通界面测试运行，复查重启后的目录设置。`-Hybrid` 使用混合 MP4，`-Timed` 等待下一分钟切换主题。
- `-History` 核对版本记录、搜索和未提交的设置。`-HistoryFilm` 录制更新页。`-Movie` 用单独的预览构建抓取插件窗口，再按触发时间混入四个按钮音效。

### NVIDIA 编码和 HDR

需要相应编码能力的 NVIDIA 显卡。`-Pace` 和 `-ExtraLoad` 会增加 GPU 负载，按需要单独运行。

```powershell
.\v2\integration.ps1 -Package -Nvenc -Replay
.\v2\integration.ps1 -Package -Nvenc
foreach ($mode in 'auto','manual','custom','external') {
    .\v2\qa-pipeline.ps1 -Tag "white-$mode" -WhiteTest $mode -SourceHDR -Adaptive -Fps 60
}
.\v2\qa-pipeline.ps1 -Tag chart -Adaptive -SourceHDR -Fps 60 -Mode 2 -SaveMp4
.\v2\qa-pipeline.ps1 -Tag pq -Adaptive -SourceHDR -Fps 60 -Mode 2 -SaveMp4 -Color pq -Codec hevc
.\v2\qa-pipeline.ps1 -Tag hlg -Adaptive -SourceHDR -Fps 60 -Mode 1 -Color hlg -Codec av1
.\v2\qa-pipeline.ps1 -Tag fallback -Opus -SaveMp4 -Mode 1
.\v2\qa-pipeline.ps1 -Tag divider -Pace -Heavy -Fps 30 -Count 6
.\v2\qa-pipeline.ps1 -Tag motion -Moving -Pace -ExtraLoad -Mode 2 -Fps 60 -Count 6 -Steady
```

- `-WhiteTest` 用测试 DLL 把合成的 10 位 PQ 阶梯标为游戏捕获，模拟参考白从 440 变成 240。四轮分别检查自动跟随、手动锁定、已有 OBS 自定义值和录制中外部调整。测试不动 Windows 滑块。
- `-Mode` 的 0、1、2 分别对应全程录像、只回放和两者同时。`-Steady` 打开游戏优先。`-Moving` 加入滚动测试画面。指定 `-Version 2.6` 或 `-Version 2.7` 前要先备齐对应 DLL。
- 每轮输出目录在终端中打印。查看目录下的 `measures.json` 和录像。有 Afterburner 数据时只读 GPU 和视频引擎占用率。

## 更新版本

1. 改版本号前，保留当前安装包和 DLL，记录字节数及 SHA-256。把这版 DLL 的长度和摘要加入 [setup.c](v2/setup.c) 的 `is_known_release` 和 `upgradeable`，以便下一版识别它。
2. 在 [releases.json](v2/releases.json) 最前面新增记录。第一项决定界面、DLL、安装器和输出目录使用的版本。更新 [首页](README.md) 和 [使用说明](v2/README.md) 的版本信息。
3. 重新构建，运行单元测试和受影响的分项测试。把实测环境、结果、未覆盖项和最终文件校验值放进 `docs/v版本号/verification.md`。保留与安装包对应的源码版本。

## 本机文件

普通安装版 OBS 的规则保存在 `%AppData%\obs-studio\plugin_config\back2time\settings.json`，界面和输出偏好在同目录的 `appearance.json`。规则可能包含窗口标题、录制条件、个人目录和经 Windows DPAPI 加密的密钥。换电脑时重新配置密钥。

[忽略规则](.gitignore) 排除了构建缓存、安装包、原始音效和个人配置。提交前用 `git status --short --untracked-files=all` 核对文件，尤其注意 `docs/` 中能看到的窗口标题、文件路径和账户信息。截图和演示用测试规则生成。安装包、历史 DLL 和个人录像需要自行留存。

## 许可和素材

Back2Time 采用 [GNU GPL 第 2 版或任何后续版本](LICENSE)（`GPL-2.0-or-later`）。按 [OBS 的插件说明](https://obsproject.com/forum/threads/forum-resource-and-ip-policy.178569/) 和 [GPL 第 3 条](https://github.com/obsproject/obs-studio/blob/master/COPYING)，分发安装包或 DLL 时应向接收者提供对应版本的完整源码和构建脚本，附上许可文本。仓库本身可以保持私有。

- 插件直接链接 [OBS Studio](https://github.com/obsproject/obs-studio) 和 OBS 附带的 Qt 6。安装器只部署 Back2Time 插件。OBS、Qt、构建工具和测试用 FFmpeg 均由各自项目提供。
- [狐狸图标](docs/brand/README.md) 的矢量源文件和导出脚本在仓库内。四个界面音效来自 Sound 生成的按键音，经剪辑后存为 [μ-law 资源](v2/sounds/)，处理过程见 [2.3 实测记录](docs/v2.3.0/verification.md)。
