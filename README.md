# 抢英雄助手

[下载 Windows x64 单文件版](https://github.com/Kerwin75631591/ChampionPicker/releases/latest/download/ChampionPicker-win64.exe) · [版本记录](https://github.com/Kerwin75631591/ChampionPicker/releases)

Windows 便携工具。基于 [League Akari](https://github.com/LeagueAkari/LeagueAkari/tree/bbace18f6990aaa9c43326674d2c8ecce721a205) 二次开发，非官方版本。采用 C++ Win32 窗口、系统 WebView2 和 Vue 3。界面资源已嵌入 EXE，客户端请求仅通过本机 WinHTTP 发送，选人规则使用 TypeScript 与 Akari 核心脚本。

## 使用

窗口默认置顶，位于屏幕左下角，初始尺寸为 360 × 464（按 Windows 缩放）。点击图钉可取消置顶，拖动边框可调整大小。

Windows 10/11 x64，需要系统已安装 Microsoft Edge WebView2 运行时。先退出旧版，双击 抢英雄助手.exe。只需分发这一个文件。首次运行会创建数据目录，已有配置可能沿用旧版的自动操作开关。--check 执行界面自检，--preview 使用隔离配置离线预览，两者均不连接游戏。

- 进入加载界面或游戏时，助手会取消置顶并最小化。回到大厅会恢复自动收起的窗口，手动最小化的窗口保持不变。
- 选人时点击备战席下方的“选择皮肤”，可切换客户端已解锁且允许选择的皮肤和炫彩。
- 左侧是当前英雄，右侧为个人抽卡和备战席。个人抽卡阶段左键锁定，右键预选。其余时间点击可用头像换入，头像取自本机客户端。
- 在首页搜索名称、称号或别名，点击加入优先名单。拖动或点击上下箭头排序。0 CD 指可换时不额外等待，不会绕过服务器冷却或自动选择第一张卡。未配置优先名单时不自动换人。
- 本局暂停只暂停自动抢英雄，离开选人阶段后复位。
- 自动确认适用于所有匹配模式，离开电脑前请关闭。地图位置提示用于极地大乱斗和海克斯大乱斗。勾选队友可见时，选人阶段会在队伍聊天中发送一次阵营提示。

程序仅使用本机 LCU。设置保存在 %APPDATA%/抢英雄助手/preferences/，无权访问时使用程序旁的 picker-data/preferences/，不保存客户端登录凭据。使用第三方工具存在兼容性与账号风险，请遵守所在区服规定。

## 构建

安装 Node.js 22、PowerShell 7、Visual Studio 2022 C++ Build Tools 和 Windows SDK（含 C++/WinRT）。运行 .\build.ps1 安装前端依赖、校验 WebView2 SDK、执行模拟测试并编译单文件 EXE。运行时无需安装 Node.js 或 Python。

## 来源

ui/bench 从原版 src/renderer/src-secondary-window/activity/champion-bench 提取，修改了资源注入、样式、图标和列数。akari-core.js 来自同一提交的 auto-select/computed-state.ts、bench-controller.ts、aram-team-side-controller.ts 和 lobby-flow-controller.ts。原作版权及许可见 LICENSE-Akari.txt。英雄名称数据取自[腾讯英雄列表](https://game.gtimg.cn/images/lol/act/img/js/heroList/hero_list.js)。

## 许可证

League Akari 的原始代码仍适用 [MIT License](LICENSE-Akari.txt)，保留原作者版权。本仓库维护者独立拥有版权的原创贡献采用 [MIT + No Capture（MITNC-1.1）](LICENSE-MITNC)（源码可用许可，非 OSI 开源许可证）。

原有版本及第三方材料继续适用原许可证。参见 [Anthropic 使用声明](ANTHROPIC-NOTICE.md)。
