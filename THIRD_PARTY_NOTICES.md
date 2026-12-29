# 第三方代码与许可

本项目原创代码使用根目录 `LICENSE` 中的 MIT 许可证。以下内容来自第三方，保留各自许可证：

- **官方 SDK 改动（`firmware/sdk.patch`）**：来自小鸿 AI / 海思 WS63 官方 SDK [xiaohong-fbb_ws63](https://atomgit.com/xiaohong-ai/xiaohong-fbb_ws63)。补丁涉及的原文件主要遵循 Apache-2.0（部分示例文件为 MIT），完整许可文本见 `licenses/SDK-LICENSE.txt` 和 `licenses/SDK-LICENSE.OpenSource.txt`。
- **Lua 5.4（`firmware/src/xh_lua/lua/`）**：Copyright (C) 1994-2025 Lua.org, PUC-Rio，MIT 许可证（源码文件头部有版权声明）。
- **文泉驿微米黑字形（`firmware/src/xh_lua/xh_font.h`）**：Apache-2.0，见 `firmware/src/xh_lua/FONT_LICENSE.txt`。
- **烧录工具（仓库外自行克隆）**：[ws63flash](https://atomgit.com/xiaohong-ai/ws63flash)，MIT 许可证。

音效是程序现场合成的正弦/泛音叠加，不依赖外部音频文件。
