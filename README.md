# Waybar Lexiaoyao

基于 Waybar 0.16.0，固定上游提交见 `UPSTREAM`。`upstream/` 为包含本地修改的完整源码，`baseline/` 保存迁移前的本机配置与采样脚本。

本阶段把 CPU、内存、根文件系统占用、上传和下载采样直接编译到 Waybar。默认配置、CSS 和托盘替换 SVG 通过 GResource 编译到程序，直接运行 `build/waybar` 即使用内置配置。日历、网络、音频的 Qt/QML 程序继续使用现有安装。

## 布局约束

- 相邻模块**可见内容**之间为 8 个逻辑像素；指标内部图标和读数可见边缘之间为 3px，不设置空白占位槽。
- `optical-align` 按渲染 alpha > 8/255 的边界去掉字形左右留白，用 alpha 加权重心垂直居中，而非依赖字体基线。
- 图标、读数分别绘制。取消数字栏、百分比栏及单位栏的空白占位；读数紧邻图标，网速的数字与单位使用细空格。读数按固定参考宽度绘制，通过对紧凑文字整体做横向适配保持宽度稳定，100% 也不挤动前方模块；不会把宽度差转换成图标后或单位前的大空白。动态读数以固定参考文字确定垂直基线，刷新时不再根据当前数字的视觉重心移动；静态图标仍独立做光学居中。
- 整数布局中不足一个逻辑像素的宽度余量，通过最多一个设备像素的横向伸缩消化，避免将余量加入模块间距。
- 托盘和应用图标去除透明左右边缘，垂直补齐透明画布使视觉重心居中；工作区数字也采用光学标签，按钮及选中背景为居中的 24×24px 正方形。
- 只对内置配置启用；外部配置可通过 `--config /path/config.jsonc --style /path/style.css` 使用原有布局。

## 采样

`lexiaoyao/cpu`、`lexiaoyao/memory`、`lexiaoyao/disk`、`lexiaoyao/net-up`、`lexiaoyao/net-down` 共用后台采样器；相同网卡的多输出也共享。CPU/内存/磁盘每 2 秒，网络每秒；读取 `/proc`、`/sys`、`statvfs`，不启动 Python、cat 或采样子进程，不写运行时 JSON。

内存按 MemAvailable 计算；磁盘为 used/(used+available)，保留旧脚本对保留空间的处理。网速使用单调时钟及十进制字节单位，断线显示 N/A，重连或计数器下降重新建立基线。默认网卡为本机 `ens18`，可在模块 `interface` 中配置。无权限或无效数据不显示伪造的 0%。

图标和文字沿用已安装字体：SF Pro Display、Noto Sans CJK SC、FontAwesome、JetBrainsMono Nerd Font Propo；字体本体未打包。CPU、内存、磁盘已取消左键启动 btop，右键仍打开终端。其他点击行为沿用现有程序，通过 `$HOME/.local/bin` 找到，无固定用户名或 UID。QML 面板仍依赖已有 omarchy-waybar；未修改其设置、代码或服务。

## 构建与测试

本机工具链为 GCC 16、Meson、Ninja。常规 Waybar 构建依赖之外需要 `wayland-protocols` 和 `gdbus-codegen`（Arch 的 `glib2-devel`）。当前机器缺少的两项已解包到忽略的 `.deps/`，构建脚本自动使用；未安装系统包。其他机器可通过包管理器安装依赖。

```sh
./scripts/build.sh
./scripts/test.sh
./build/waybar --version
```

测试包含统计口径、guest CPU 不重复计数、计数器重置、缺失 MemAvailable、百分比舍入、网速单位切换，以及 1x/2x 光学渲染的可见边缘、8px 间隔、重心误差。光学测试需要连接 Wayland 显示，使用离屏窗口；Wayland 离屏窗口本身固定报告 1x，因此 2x 测试显式驱动生产代码的栅格缩放路径。图像和测量结果在 `artifacts/`。本机实际 3840×64 栅格自绘预览另经 `python tests/check_bar.py` 检查，右侧模块与托盘的可见大间隔全部为 16 个设备像素。可通过 `WAYBAR_SNAPSHOT_DIR=/绝对路径 build/waybar` 在启动 4.5 秒后导出状态栏自身的图像，不截取桌面。

## 安装与回退

```sh
python3 scripts/deploy.py
python3 scripts/deploy.py rollback
```

安装到 `~/.local/bin/waybar-lexiaoyao`，增加独立的 systemd 用户服务 drop-in，保留 `/usr/bin/waybar` 和原有配置。新程序确认运行后停用旧 Python 采样服务。安装前的文件和服务状态保存在 `~/.local/state/waybar-lexiaoyao/`；启动检查失败自动恢复。
