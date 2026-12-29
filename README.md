# 掌上星球（pocket-planet）

每专注一个番茄，像素星球就演化一步；六个番茄养成一颗，收进星图。

运行在「小鸿 AI」桌面小方块（海思 WS63，240×240 像素屏）上的开源番茄钟。像素画面、提示音、存档都在设备本地完成，不联网、不登录。

[![封面](docs/images/cover_16x9.png)](https://www.bilibili.com/video/BV14q2Pz4EeX/)

B站宣传片：[我做了个能养星球的番茄钟，专注 6 次，点亮一颗星！【开源】掌上星球](https://www.bilibili.com/video/BV14q2Pz4EeX/)

> 同系列另一个番茄钟：[pocket-chick](https://github.com/nasawz/pocket-chick)（[B站宣传片](https://www.bilibili.com/video/BV1NB2PzdEyS/)）。两个程序共用一套固件，存档各存一段、互不影响。

## 界面预览

![全部界面](docs/images/planet_screens.png)

首页计时、专注生长、暂停、养成揭晓、得到勋章、休息、星图、图鉴和设置等 20 个画面（程序渲染示意图）。

十类星球从种子到养成的六个阶段：

![十类星球的生长](docs/images/planet_growth.png)

随机生成的星球（每颗由 32 位种子决定，共十类星球、十种奇观）：

![随机星球](docs/images/planet_random.png)

## 先试玩（不用设备）

用浏览器直接打开 `game-art/planet/play.html`，键盘 `←` / `→` 对应左右侧边键，`空格` 或 `M` 对应 M 键，也可以点屏幕下方的按钮。

## 直接刷机安装（不用编译）

仓库已带编译好的固件和程序包。只需要 Python 3 和官方烧录工具 [ws63flash](https://atomgit.com/xiaohong-ai/ws63flash)（Mac 串口驱动按芯片自备）：

```bash
# 1. 克隆官方烧录工具并编译（只需一次）
git clone https://atomgit.com/xiaohong-ai/ws63flash.git
cd ws63flash && cargo build --release && cd ..

# 2. 刷固件（只写应用分区，不动引导和配置区）
./flash.sh firmware/timer_power.fwpkg

# 3. 把番茄钟装进设备（断电不丢，开机自动运行）
./xh.py install games/planet
```

刷固件时看到「请复位设备」，30 秒内**同时按音量+ 和音量- 再松开**，写入约一分钟，中途不要拔线。
`install` 只通过 USB 传程序，不需要进刷机模式，十几秒就完成。之后改脚本、换另一个番茄钟都只要重新 `install`，不用重刷固件。

常用命令：

```bash
./xh.py ping                  # 检查设备连接
./xh.py boot                  # 运行已安装的程序
./xh.py stop                  # 回到默认画面（开机按住 M 键也能跳过已安装程序）
python3 lua-tools/backup_save.py save   # 备份设备里的存档到 backups/
```

## 改应用代码

源码在 `game-art/` 下，改完重新生成 `main.luac` 再安装即可（只需要 Node.js 和 C 编译器，不需要官方 SDK）：

```bash
node game-art/planet/make_lua.js && ./xh.py install games/planet
```

玩法、按键、成就和设计方案见 [docs/番茄钟策划.md](docs/番茄钟策划.md)，设备上 Lua 的全部 API 见 [docs/lua-api.md](docs/lua-api.md)。

## 从源码编译固件

固件 C 源码在 `firmware/src/xh_lua/`，对官方 SDK 其他部分的改动在 `firmware/sdk.patch`。只有改 C 代码才需要重编固件（需要 Docker）：

```bash
git clone https://atomgit.com/xiaohong-ai/xiaohong-fbb_ws63.git
git -C xiaohong-fbb_ws63 checkout 151ec5c22657cd7d9b5f328f7867a3f71a6fddc5
tools/sdk.sh restore            # 把仓库里的源码和补丁放进 SDK
./build.sh timer_power          # 生成 firmware/timer_power.fwpkg
./flash.sh firmware/timer_power.fwpkg
```

## 电脑模拟器与自动测试

电脑模拟器直接编译仓库里的 `firmware/src/xh_lua/`，不需要克隆 2.2 GB 的官方 SDK（需要 Mac/Linux 和 `cc`）：

```bash
lua-tools/build_sim.sh
mkdir -p /tmp/planet-test
python3 lua-tools/test_timer.py /tmp/planet-test
python3 lua-tools/test_dark.py /tmp/planet-test
node game-art/planet/test.js
```

`lua-tools/sim32.sh` 可以在 Docker 里编 32 位模拟器跑测试，内存数字更接近真机。`lua-tools/device_*.py` 是接真机串口跑的检查（会占串口，按脚本开头说明使用，部分会动存档的先看清说明）。

## 目录说明

| 目录 / 文件 | 内容 |
|---|---|
| `xh.py` | USB 传脚本、安装游戏、查看输出，只用 Python 标准库 |
| `flash.sh` / `build.sh` | 刷应用分区固件 / Docker 编译固件 |
| `firmware/src/xh_lua/` | 固件 C 源码：Lua 运行时、绘图、星球绘制、存档、语音芯片声音、省电 |
| `firmware/sdk.patch` | 对官方 SDK 其他文件的补丁，用 `tools/sdk.sh restore` 套用 |
| `firmware/timer_power.fwpkg` | 预编译省电固件（黑屏、电量、提示音、按键音） |
| `game-art/planet/` | 本番茄钟的 Lua 与网页试玩源码 |
| `games/planet/` | 可直接 `install` 的设备程序包 |
| `lua-tools/` | 电脑模拟器、自动测试、真机检查、存档备份 |
| `tools/sdk.sh` | 在仓库与官方 SDK 之间同步/核对固件源码 |

## 许可

本项目原创代码使用 [MIT](LICENSE)。第三方组件（官方 SDK 改动、Lua 5.4、文泉驿字形等）保留各自许可证，见 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)。
