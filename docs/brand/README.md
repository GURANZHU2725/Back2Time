# Back2Time 狐狸图标

狐狸回头看向左侧，弧形背部和白尾尖组成数字「2」。中间的圆点借用了录制键的造型，颜色固定，录制状态以 OBS 和插件的提示为准。

![橙狐和薄荷绿狐狸，下排依次为 48、32、24、16 像素](preview.png)

| 配色 | Windows 图标 | 矢量原稿 | 1024 像素 PNG |
| --- | --- | --- | --- |
| 橙狐（默认） | [ICO](../../v2/Back2Time.ico) | [SVG](../../v2/Back2Time.svg) | [PNG](Back2Time.png) |
| 薄荷绿狐狸（备选） | [ICO](Back2Time-Mint.ico) | [SVG](Back2Time-Mint.svg) | [PNG](Back2Time-Mint.png) |

[OBS 工具菜单](tools.png) · [白天](day.png) · [夜晚](night.png) · [角标预览](schedule.png) · [安装向导](setup.png)

插件和安装器使用同一个 `v2/Back2Time.ico`。在项目根目录运行 `./v2/make-icon.ps1`，脚本会用项目的 Qt 工具链从两份 SVG 重新导出 ICO 和 PNG。修改主图标后再运行 `./v2/build.ps1`，即可将新图标嵌入 DLL 和安装器。
