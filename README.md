# Waybar Lexiaoyao

基于 Waybar 0.16.0，固定上游提交见 `UPSTREAM`。`upstream/` 为包含本地修改的完整源码，`baseline/` 保存迁移前的本机配置与采样脚本。

本阶段把 CPU、内存、根文件系统占用、上传和下载采样直接编译到 Waybar。默认配置、CSS 和托盘替换 SVG 通过 GResource 编译到程序，直接运行 `build/waybar` 即使用内置配置。日历、网络、音频的 Qt/QML 程序继续使用现有安装。

## 布局约束

- 相邻模块**可见内容**之间为 8 个逻辑像素；指标内部图标和读数可见边缘之间为 3px，不设置空白占位槽。
- `optical-align` 按渲染 alpha > 8/255 的边界去掉字形左右留白，用 alpha 加权重心垂直居中，而非依赖字体基线。
- 单图标模块可设置 `"optical-center": "bounds"`，按实际上下轮廓居中；适合天气云朵等轮廓上下分布不均的图标。图标变化时重新计算，其他模块仍使用原有重心算法。
- 图标、读数分别绘制。CPU、内存、磁盘读数使用等宽数字和固定总宽度，最大显示 99%，宽度余量留在数字与百分号之间，避免字形可见宽度变化引发布局抖动。网速按 KB/s、MB/s、GB/s、TB/s 中最宽格式固定总宽度，宽度余量留在数字与单位之间，两端可见边缘保持对齐，图标到数字仍为 3px、相邻模块仍为 8px。字形不横向拉伸或压缩。动态读数以固定参考文字确定垂直基线，刷新时不再根据当前数字的视觉重心移动；静态图标仍独立做光学居中。
- `"center-anchor": "custom/clock"` 将时钟作为中间区域的居中基准，两侧从时钟向外排列。媒体控件在天气温度右侧显示或隐藏时，时钟、天气与左边的图标保持原位。省略该选项时沿用整组居中。
- 启用 `optical-align` 的 `custom/clock` 使用等宽数字和当前格式的固定宽度，将宽度余量留在日期与时间之间（纯时间格式留在冒号后），保持中间图标与文字的可见间距；手动切换时钟格式时按新格式重新测量。
- `mpris` 跟随当前播放器，放在天气温度右侧（无天气组件的内置配置中紧跟时钟）。按钮右侧的标题区由 `title-width` 指定，默认配置为 160 个逻辑像素。短标题静止，超宽标题停留 1 秒后以每秒 30 个逻辑像素向左循环滚动。不设置该选项时只显示原有格式。播放时显示暂停按钮，暂停时显示灰色播放按钮，停止或没有播放器时自动隐藏。左键切换播放与暂停，中键上一首，右键下一首。悬停查看曲名、歌手和操作提示。外部配置可将 `mpris` 插入 `modules-center` 的 `custom/weather-temperature` 后，并从 `upstream/resources/lexiaoyao/` 复制同名配置和 `#mpris` 样式。
- 频谱默认关闭（`spectrum-width` 为 0），不采集音频，不占用标题右侧空间。设为 62 可启用 16 段实时频谱。启用后，`spectrum-music-only` 默认为 `true`，优先检查播放器提供的媒体类型，再按音乐网站、歌曲链接、本地音频扩展名和专用播放器推断。普通视频和来源不明的媒体只显示控制按钮和标题。播放器缺少类型信息时可能误判。设为 `false` 可为所有媒体开启频谱。播放时通过 PulseAudio 或 PipeWire 的 PulseAudio 兼容接口读取默认输出的混音，包含同时播放的其他应用声音。采样只在内存中做频谱分析。暂停时断开采集并保留等宽灰色圆点，停止时随媒体模块一起隐藏。
- 图标在整数布局中不足一个逻辑像素的宽度余量，通过最多一个设备像素的横向伸缩消化；动态读数不伸缩，允许整数布局产生不足一个逻辑像素的尾部余量。
- 托盘和应用图标去除透明左右边缘，垂直补齐透明画布使视觉重心居中；工作区数字也采用光学标签，按钮及选中背景为居中的 24×24px 正方形。
- 右侧固定顺序从右往左为关机、网络、音量、键盘、CachyOS 更新、磁盘、内存、CPU、上传、下载。键盘与更新使用 `tray#system`，通过 `include-list` 精确匹配应用 Id，`orders` 固定两者顺序；其余托盘图标位于下载左侧。现有用户配置可用 `python3 scripts/deploy_right_order.py` 生成预览配置，再用 `python3 scripts/deploy_right_order.py --apply` 备份配置、安装并重启生效。
- 只对内置配置启用；外部配置可通过 `--config /path/config.jsonc --style /path/style.css` 使用原有布局。

## 采样

`lexiaoyao/cpu`、`lexiaoyao/memory`、`lexiaoyao/disk`、`lexiaoyao/net-up`、`lexiaoyao/net-down` 共用后台采样器；相同网卡的多输出也共享。CPU/内存/磁盘每 2 秒，网络每秒；读取 `/proc`、`/sys`、`statvfs`，不启动 Python、cat 或采样子进程，不写运行时 JSON。

内存按 MemAvailable 计算；磁盘为 used/(used+available)，保留旧脚本对保留空间的处理。网速使用单调时钟及十进制字节单位，最小单位为 KB/s，在线时最低显示 0.01 KB/s（包含零流量），不显示 B/s。单位前的数值（含小数点）固定为 4 个字符：一位整数保留两位小数，两位整数保留一位小数；舍入达到 100 时切换到下一级单位，例如 100 KB/s 显示为 0.10 MB/s。断线显示四字符不可用占位 `-.--`，重连或计数器下降重新建立基线。默认网卡为本机 `ens18`，可在模块 `interface` 中配置。无权限或无效数据不显示伪造的 0%。

图标和文字沿用已安装字体：SF Pro Display、Noto Sans CJK SC、FontAwesome、JetBrainsMono Nerd Font Propo；字体本体未打包。CPU、内存、磁盘已取消左键启动 btop，右键仍打开终端。其他点击行为沿用现有程序，通过 `$HOME/.local/bin` 找到，无固定用户名或 UID。QML 面板仍依赖已有 omarchy-waybar；外框连续圆角的独立补丁与部署方式见下文。

## 构建与测试

本机工具链为 GCC 16、Meson、Ninja。构建脚本启用 MPRIS，需要 `playerctl` 提供的 libplayerctl 和运行时的 playerctld。频谱需要 `libpulse-mainloop-glib` 和 `fftw3f`（Arch 的 `libpulse` 和 `fftw`）。常规 Waybar 构建依赖之外还需要 `wayland-protocols` 和 `gdbus-codegen`（Arch 的 `glib2-devel`）。当前机器缺少的两项已解包到忽略的 `.deps/`，构建脚本自动使用；未安装系统包。其他机器可通过包管理器安装依赖。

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

安装到 `~/.local/bin/waybar-lexiaoyao`，首次安装增加独立的 systemd 用户服务 drop-in；后续更新保留已有 drop-in 的启动参数，继续加载用户自定义配置及小组件。保留 `/usr/bin/waybar` 和原有配置。新程序确认运行后停用旧 Python 采样服务。安装前的文件和服务状态保存在 `~/.local/state/waybar-lexiaoyao/`；启动检查失败自动恢复。

## 插件弹窗连续圆角

日历、网络、音频使用独立的 layer-shell 透明窗口，不受 niri 普通窗口规则的圆角裁剪影响。`integrations/continuous-panel-corners.patch` 为共用的 `KeyboardPanel` 外框启用半径 18 逻辑像素的四阶超椭圆，与本机 niri 的 `rounding_alpha.frag` 相同。背景和边框共用轮廓，保留渐变和分边宽度支持；内部控件沿用原样。每角 64 段的轮廓在 2× 缩放下最大弦线误差小于 0.01 个设备像素。

```sh
python3 scripts/deploy_panel_corners.py
```

部署前检查补丁可应用且插件服务已运行，备份后同步 `~/Projects/waybar-plugins` 源码与 `~/.local/share/omarchy-waybar` 安装资源，只重启 `omarchy-waybar.service`。补丁面向修改前的五个文件，已应用时会拒绝重复部署。备份及回退命令在部署输出中；回退使用 `python3 scripts/deploy_panel_corners.py --rollback <备份目录>`。不需要重新编译 Waybar 或 Qt 插件程序。

已验证三个面板均可加载、1×/2× 外框渲染、16 种边框边组合及未启用连续圆角时原有几何输出不变。预览与日志保存在忽略的 `artifacts/rounded-panels/`。
