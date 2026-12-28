# AC7 Solo TDM

[English](docs/English.md) · [构建与安装](#构建与安装) · [实测与限制](docs/Testing.md) · [MITNC-1.0](LICENSE)

在 Windows 版《皇牌空战 7》里玩本地 4 对 4 团队殊死战。玩家带三名 Bot 迎战四名 Bot，沿用游戏的多人房间、机库、选机和战报。结算后回到同一个房间，继续改装或出击。

**445 实验版，仅供单机使用。** 本地模式使用真实游戏存档。测试中，游戏累计了出击记录并触发了 Steam 成就。安装前请先备份存档，尤其是在使用 Steam 云存档时。正常公网匹配没有经过验证，进入线上模式前请停用 Mod 和加载器。

## 怎么玩

从 Steam 启动游戏，在标题或主菜单按 **F6**。保持房间为 8 人团队殊死战。默认每局 180 秒。

| 所在界面 | 按键 | 操作 |
| --- | --- | --- |
| 原版大厅 | Enter / 空格 | 选中 SORTIE 后出击，选机倒计时内确认机体组 |
| 原版大厅 | F6 | 直接打开出击界面 |
| 原版大厅 | F5 | 进入机库，在机库首页再按一次返回 |
| 原版大厅 | F8 | 编辑七名 Bot |
| Bot 编辑 | F5 / 方向键 | 切换席位，选择机体、武器、零件或随机模式 |
| Bot 编辑 | Enter / F6 / Esc | 装卸零件、保存编队、取消 |
| Bot 编辑 | F8 | 七席全部改为均衡随机 |
| 原版大厅 | F4 | 通过 Steam 重启游戏，离开本地模式 |

打完一局，按游戏提示翻完战报，等回房和存档备份完成。原版就绪人数偶尔会显示为 0，八席实际到齐后仍可按 F6 或选中 SORTIE 按 Enter。正常连局保留当前进程。若旧局未释放或备份失败，界面会明确提示需要重建房间，此时按 F6 会重启游戏。

## Bot 配装

每架飞机的 COST 为机体、特殊武器和已装零件之和。目录包含 47 种机体、141 个武器槽组合和 105 个零件。房间支持 2000、2250、2500 和无限制四档。每架最多八个零件，同时检查同组互斥和分类槽位。

- **均衡随机**以玩家出击时最后确认的机体组为参考，优先对空武器，并减少重复机型。目标是两队总 COST 相差不超过较低一方的 5%。
- **完全随机**允许对地武器，仍遵守房间费用上限。
- **跟随 A1**复制玩家本局配装。**自定义**固定手选配装。这些席位和完全随机席位不会被均衡算法改动，队费差距可能超过目标。

随机席位在出击时重新抽选，编辑页显示的是预览。COST 接近不保证实际战果接近。

## 构建与安装

需要 Windows x64、Steam 版游戏、Visual Studio 2022 的 C++ 桌面开发工具和 Windows SDK、.NET Framework 4.x 的 x64 编译器，以及 64 位 Python。源码仓库不提供游戏、加载器或预编译 Mod。

1. 准备独立的 AC7 加载器环境。使用 [Playmore 的 PM-UE4SS-ZR1903](https://www.moddb.com/downloads/unreal-engine-scripting-system-ac7)。游戏目录中应有 `Ace7Game.exe`、`dwmapi.dll` 和 `ue4ss\UE4SS.dll`。请先备份已有的加载器配置，避免覆盖其他 Mod。
2. 在 `ue4ss\UE4SS-settings.ini` 中检查 `EnableDumping = 1` 与 `FullMemoryDump = 0`。这是本机测试通过的退出兼容配置。小型转储可能包含本机信息，不要公开上传。请在独立配置中停用其他插件。
3. 克隆仓库，在 PowerShell 中运行以下命令。安装脚本会核对游戏、加载器和 Capstone 的版本，并拒绝覆盖已有的 SoloTDM 文件夹。请将示例路径改成实际游戏目录，使用较短的 ASCII 路径。

```powershell
git clone https://github.com/ouweifan/ac7-solo-tdm.git
Set-Location ac7-solo-tdm
python -m pip install --only-binary=:all: --target .deps capstone==5.0.6
.\build.cmd
$game = 'D:\SteamLibrary\steamapps\common\ACE COMBAT 7'
.\Install.ps1 -GameDirectory $game -CheckOnly
.\Install.ps1 -GameDirectory $game
```

4. 新安装会在 `ue4ss\Mods\SoloTDM` 下建立启动脚本、`enabled.txt` 和 `Runtime`。如果使用 `Mods\mods.txt` 管理加载顺序，请确保 SoloTDM 条目为 `SoloTDM : 1` 且没有重复条目。测试时只启用了该 Mod。
5. 开始前确认本机已有且仅有一份可识别的 `ACE7Save.sav`。首次安装、本地建房和每局正常回房时会复制并核对存档，备份位于 `%LOCALAPPDATA%\AC7SoloTDM\backups`。备份不会自动清理，也无法撤回已经触发的 Steam 成就。

### 更新、停用和恢复

完全退出游戏后，将整个 `ue4ss\Mods\SoloTDM` 文件夹移到 Mods 目录之外，保留其中的 `Runtime\roster.ini` 和 `Runtime\round.ini`。更新时重新构建和安装，确认格式兼容后再复制这两个配置文件。切换到原版游戏时还需按加载器的说明停用专用 UE4SS，恢复此前的配置。不要移除其他程序或 Mod 共享的文件。

## 开发

- [Lua 层](src/lua) 负责原版菜单衔接、Bot 策略和配装。
- [原生层](src/native) 负责本地多人会话、战斗事件、战报和房间复用。游戏更新可能导致接口失效，请保留兼容性检查。
- [存档助手](src/service/MenuSession.cs) 负责校验、备份、日志归档和显式重启。
- [实测与测试方法](docs/Testing.md) 包含编译后的核验步骤和已知限制。

## 授权

本项目原创代码和文档采用 [MIT + NO CLAUDE License 1.0](LICENSE)，标识为 `LicenseRef-MITNC-1.0`。这是包含特定主体排除条款的源码公开许可。请阅读完整条款后再使用或分发。参见[上游固定版本](https://github.com/the-shop/mitnc/tree/v1.0)。

本项目为非官方玩家 Mod。游戏、角色、商标与第三方依赖的权利归各自权利人所有。仓库中的兼容性参数只用于与用户自行安装的游戏配合。[PM-UE4SS](https://github.com/Playmore-ModdingConcepts/PM-UE4SS)、[Capstone](https://github.com/capstone-engine/capstone) 和测试工具 [Lupa](https://github.com/scoder/lupa) 各自适用上游许可。
