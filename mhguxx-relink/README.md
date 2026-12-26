# 更好的镜头 2.0.0-preview.2 · Windows x64 Relink

BY_Daze/岛子乐 · GU 1.4.0

独立 Runtime Mod，支持狩技、勇气回避、武士道回避、近战命中震动、过肩构图和遮挡保护。只在绘制时临时调整视角和视野，随后还原。地形、极端俯仰或距离不适合特写时保留游戏镜头。无需 Forge、猎人衣橱或 Anime Toon。

## 安装与更新

关闭游戏，停用旧镜头 NRO。解压完整包，运行 Install.cmd，选择含 mhguxx-relink.exe 的文件夹。手动安装时复制 runtime_mods/better-camera，在 runtime_mods/enabled.txt 末尾另起一行加入 better-camera。升级时保留现有启用列表和配置文件。

## 使用独立面板

1. 按 **F1 → 模组 → 更好的镜头 · 打开面板**。在 4f3d6fa1 上按 F1 可在面板与启动器设置之间切换，按 Esc 或点 × 返回设置，再按 F1 继续游戏。在旧版 bda3906c 上面板显示在设置旁边，按 F1 收起。
2. 展开「镜头风格」可选舒适、均衡、电影。舒适减小推近和震动并关闭侧倾，均衡恢复默认，电影增强广角和侧倾。选择风格会更新整套参数和开关。「撤销本次调整」恢复本次打开面板时的值。
3. 左右拖动数值即可调整。狩技、勇气回避、武士道回避和近战命中震动各有开关与强度。展开「构图与视角」调整过肩位置、斜视角度、广角和侧倾。面板以度显示侧倾，配置文件的 roll 仍以 0.1 度记录。
4. 在任务中收刀站定，开启总开关与狩技特写，点击「预览狩技镜头」。新版在面板旁直接预览，旧版点击后按 F1 关闭设置再预览。条件不合适时最多等待五秒。预览只改变机位，不发动攻击或消耗狩技槽。主动转镜可提前结束特写。
5. 参数即时生效，自动保存到 runtime_mods/better-camera/data/settings.ini。若此文件不存在，首次加载会读取 preview.1 的 config.ini。没有旧配置时使用均衡。旧 Forge 的 settings.bin 不会导入。要停用插件，从 enabled.txt 移除单独的 better-camera 行并重启。

## 兼容与验证

修复了同名的地面检测接口在早期分支和主线上参数格式不同导致的特写失效。log.txt 中的 Better Camera 在 4f3d6fa1 / API v17 上显示 ground=guest_call_ex 和 panel=focus，在 bda3906c / API v13 上显示 ground=private stack 和 panel=legacy。缺少可用接口或游戏版本不符时停止初始化。

在上述两个版本的任务 101 中验证了面板、预览、配置迁移与切换其他面板。自动触发逻辑另有 30 / 60 / 120 / 240 FPS 测试，尚未逐武器完成实战验收。

源码包内执行 python build.py --zig zig --out out。请以独立目录作为构建输出。执行 zig cc -O2 test.c -o camera_test.exe 后运行测试程序。发布 DLL 默认不定义 CAMERA_QA。代码随附 GPL-3.0 许可证，host 中的 Relink 接口与 CPU 结构节选随附木兰宽松许可证第 2 版。
