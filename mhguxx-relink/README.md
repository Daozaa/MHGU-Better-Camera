# 更好的镜头 2.0.0-preview.1 · Windows x64 Relink

BY_Daze/岛子乐 · GU 1.4.0

以 Relink 原生 DLL 运行。可选安装，不依赖 Forge。保留狩技、勇气回避、武士道、近战命中、侧倾、构图和遮挡保护，沿用原版地面与水面查询。地形不适合特写时保留游戏镜头。只在绘制过程中暂时调整视角和视野，结束后恢复。

## 安装和调整

1. 关闭游戏并停用旧版镜头插件。解压完整包，运行 Install.cmd，选择含 mhguxx-relink.exe 的文件夹。手动安装时复制 runtime_mods/better-camera，在 runtime_mods/enabled.txt 末尾另起一行加入 better-camera。
2. 打开 F1 → 模组 → Better Camera。参数由启动器管理，使用 F1 的保存操作。没有迁移旧 Forge 的 settings.bin。本预览版使用均衡默认参数和独立调节项。
3. 在任务中启用狩技特写，点「预览狩技镜头」，关掉设置后移动或挥刀。五秒内遇到允许特写的动作时预览一次。预览不消耗狩技槽，不会触发攻击。禁用时从 enabled.txt 移除 better-camera 并重启。
4. 查看 log.txt 里的 Better Camera。ground=guest_call_ex 表示使用分支提供的调用接口。群版 bda3906c 使用 ground=private stack，通过已有导出和约 64 KiB 独立缓冲区进行地面查询。缺少两种方式或游戏版本不符时停止初始化。

## 验证范围与开发

在群版 v13 的任务中验证了预览镜头的地面检测、取景和视野调用。自动触发逻辑另有 30 / 60 / 120 / 240 帧测试，尚未逐武器完成实战验收。分支 v17 已通过无头宿主 DLL 初始化测试，未在完整 v17 游戏中验证。

源码包内执行 `python build.py --zig zig --out out`。不要把构建输出指向游戏目录。执行 `zig cc -O2 test.c -o camera_test.exe` 后运行测试程序。发布 DLL 默认不定义 CAMERA_QA。代码随附 GPL-3.0 许可证，host 中的 Relink 接口与 CPU 结构节选随附木兰宽松许可证第 2 版。
