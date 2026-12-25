# 更好的镜头 · MHGU Better Camera

**Windows MHGUXX-Relink 版** · [下载 v2.0.0-preview.1 预览版](https://github.com/Daozaa/MHGU-Better-Camera/releases/tag/v2.0.0-preview.1) · [安装说明和源码](mhguxx-relink/README.md)

**v1.6.0**　狩技与成功回避会根据怪物位置调整取景，转动镜头可提前淡出。大剑蓄力和挥空使用原版镜头，实际命中沿用通用近战反馈。

**MHGU Recomp 0.22.3 for Windows · Forge 2.0.0 · GU 1.4.0**  
Adaptive shoulder shots for Hunter Arts and successful Valor and Adept evades. Turning the camera fades out the shot. Great Sword charging uses the stock view. Confirmed melee hits can add a short impact cue.

[下载安装包 / Download](https://github.com/Daozaa/MHGU-Better-Camera/releases/download/v1.6.0/MHGU_Better_Camera_v1.6.0.zip) · [实机预览 / Gameplay preview](https://github.com/Daozaa/MHGU-Better-Camera/releases/download/v1.6.0/MHGU_Better_Camera_v1.6.0.mp4) · [GitHub 版本记录 / Releases](https://github.com/Daozaa/MHGU-Better-Camera/releases)

## 安装

1. 关闭游戏。解压 `MHGU_Better_Camera_v1.6.0.zip`，将 `MHGU_Better_Camera` 文件夹放进游戏的 `mods` 目录。
2. 确认插件位于 `mods/MHGU_Better_Camera/romfs/nativeNX/plugins/better_camera.nro`。
3. 启动游戏后打开 **Insert → Plugin UI → 更好的镜头 MHGU Better Camera**。设置即时生效，点「保存设置」后下次启动沿用。游戏日志中应有 `[BetterCamera] v1.6.0 ready=1 ground=1`。命中反馈需要 `contact=1`。

**从 1.5.x 升级**　保留 `romfs/nativeNX/better_camera/settings.bin` 即可沿用自定义设置。旧版蓄力和挥剑选项会自动忽略。

**从动态猎人升级**　把旧的 `MHGU_Kinetic_Hunter` 文件夹移出 mods，避免双重加载。要保留自定义设置，可将旧目录下的 `romfs/nativeNX/kinetic/settings.bin` 复制到新版的 `romfs/nativeNX/better_camera/settings.bin`，启动后再点保存。1.4 的通用参数和开关会保留，已移除的太刀 GP 和怪物倒地不会恢复。卸载时退出游戏并将新版目录移出 mods。

**English installation**　Exit the game, extract the release ZIP into `mods`, and open **Insert → Plugin UI → MHGU Better Camera**. Remove the old `MHGU_Kinetic_Hunter` directory when upgrading. The in-game controls are labeled in Chinese. Click **保存设置** to save.

## 战斗镜头

| 功能 | 触发与画面 |
| --- | --- |
| 狩技特写 | 广角过肩视角斜向前方。绝对闪避和临战会给翻身动作留出空间。 |
| 勇气 Y 回避 | 仅在游戏确认回避成功后推近，随后随撤身回拉。按住 Y 准备与普通收刀不触发。 |
| 武士道回避 | 完美回避时短暂推近，保留翻身和移动方向的空间。 |
| 近战命中反馈 | 本机直接命中同区大型怪物并确认掉血时，画面短震、视野轻微收紧。幅度随掉血量变化，连续命中限制重复震动。挥空和远程瞄准不触发命中震动。 |
| 自动选边 | 过肩特写以起手时画面内最近的大型怪物为参照。怪物在左，猎人靠右，反之亦然。没有目标或目标居中时默认靠右。选定后锁定同一侧和同一只怪物。怪物靠近或横穿画面时，会适当拉开距离、调整朝向，给双方留出空间。 |
| 手动转镜 | 特写期间，原版视线偏转约 5° 后开始减弱特写，约 25° 时完全淡出。一次特写中途松开摇杆也不会突然重新拉近。 |
| 遮挡与地面保护 | 比较抬高后撤与同侧绕开的视线，结合附近大型怪物的位置调整机位。检查机位和视线中段的地面，俯仰极端、过于贴墙或地面数据不可靠时减弱或跳过特写。 |

走跑、村庄、普通翻滚及猎人被击飞沿用原版。任务完成后的可操作倒计时仍可使用狩技特写。插件只调整渲染镜头，保留原版人物动作、卡肉、伤害、判定和游戏速度。太刀反击或击倒怪物时若产生符合条件的近战命中，仍有普通命中反馈。

## 设置与预设

切换预设会重新开启各项效果。容易晕镜头可选「舒适」。将震动强度调为 0 可保留特写并关掉震动与命中时的视野收紧。

| 参数 | 舒适 | 均衡（默认） | 电影 |
| --- | ---: | ---: | ---: |
| 镜头震动强度 | 40% | 100% | 120% |
| 武士道推近强度 | 65% | 100% | 115% |
| 过肩构图右侧基准 | 63% | 68% | 71% |
| 勇气回避推近 | 46% | 59% | 64% |
| 特写斜视角度 | 10° | 15° | 19° |
| 狩技推近 | 53% | 67% | 71% |
| 狩技镜头时长 | 80% | 100% | 115% |
| 特写广角参考增量 | 9° | 15° | 20° |
| 特写侧倾 | 0° | 1.4° | 2.1° |

## 兼容性与限制

仅在上述 Windows 版本和离线环境中测试。其他修改相同镜头接口的插件可能冲突。遮挡保护按大型怪物躯干位置估算，无法覆盖所有尾巴、武器和地形。手动转镜按原版机位的方向变化判断，游戏自动转向也可能缩短一次特写。普通命中反馈只跟踪存活的大型怪物，小怪和击杀一击不在覆盖范围。

## 从源码构建 / Build

使用 Python 3.12 和 Zig 0.15.2，在源码根目录执行以下命令。安装包和对应源码包会生成在 `out`。

```powershell
python -X utf8 package.py --zig zig --out out
zig cc test.c -O2 -Wall -Wextra -Werror -o check.exe
./check.exe
```

源码已含狩技入口表，构建无需游戏文件或外部数据库。可选的 `atlas.py` 从本地 `hunter_art_action_entries` 表重新生成 `arts.h`。构建器和链接脚本沿用 MHGU Anime Toon 的 GPL 版本。插件及源码以 GPL-3.0-only 提供，详见 LICENSE。本项目为非官方玩家 MOD。
