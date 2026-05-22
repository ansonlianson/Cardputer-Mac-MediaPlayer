# Cardputer Mac Media Player 🎵

![Hero Image](https://raw.githubusercontent.com/m5stack/M5Cardputer/master/docs/img/Cardputer_01.jpg)

[English](#english-version) | [中文版](#中文版)

---

## English Version

A beautiful, macOS 26-inspired Media Player Companion for the **M5Stack Cardputer**. This project connects your Cardputer to your Mac via Bluetooth Low Energy (BLE) to display real-time Apple Music playback status, stream album artwork, and use the Cardputer's physical keyboard to control media playback remotely!

### Features 🌟
- **macOS 26 Glassmorphism UI**: Beautifully crafted dark-mode gradient background with rounded borders.
- **Silky Smooth 60FPS UI**: Double-buffered `LGFX_Sprite` rendering guarantees absolute zero flickering.
- **Real-Time Album Art**: The Mac host silently intercepts high-quality album art, compresses it into tiny JPEG fragments, and streams it to the Cardputer over BLE.
- **Two-Way Remote Control**: Use the Cardputer's physical matrix keyboard to control your Mac!
  - `Space` / `Enter`: Play or Pause
  - `>`, `.`, or `d`: Next Track
  - `<`, `,`, or `a`: Previous Track
- **Marquee Scrolling**: Long track titles and artist names smoothly scroll across the screen automatically.

### How to Install 🚀

#### 1. Flash the Cardputer
1. Download the pre-compiled firmware: `MacMediaPlayer.bin` from the [Releases](releases/) folder.
2. Drag and drop the `.bin` file into the root of your Cardputer's MicroSD card.
3. Use **M5Launcher** (or any app launcher) to run the binary. 

#### 2. Start the Mac Host Server
1. Open your Mac Terminal.
2. Install the required Python dependencies:
   ```bash
   pip3 install Pillow bleak --break-system-packages
   ```
3. Run the host server:
   ```bash
   python3 mac_host/media_server.py
   ```
4. Open **Apple Music** and play a track! The Cardputer will instantly connect and stream your music data.

### Build from Source 🛠️
To modify the firmware, open the `firmware/media-companion` folder using [PlatformIO](https://platformio.org/).

---

## 中文版

为 **M5Stack Cardputer** 打造的极致美学 macOS 26 风格媒体播放器搭子！本项目通过低功耗蓝牙 (BLE) 将你的 Cardputer 连接到 Mac，不仅能实时同步 Apple Music 的播放状态与专辑封面，还能反向利用 Cardputer 的物理键盘直接遥控 Mac 切歌！

### 核心功能 🌟
- **macOS 26 拟物玻璃 UI**: 精心调教的暗色渐变背景与玻璃卡片圆角风格。
- **60FPS 丝滑零闪烁**: 全局采用 `LGFX_Sprite` 双缓冲精灵绘图技术，彻底告别屏幕刷新闪烁。
- **专辑封面极速串流**: Mac 后台会实时截取 Apple Music 高清原声带封面，利用极限压缩算法切碎为微小 JPEG 碎片，通过蓝牙流媒体通道发射至 Cardputer 硬件解码渲染！
- **双向物理遥控**: 把 Cardputer 当成你的实体播放控制器！
  - `Space (空格)` / `Enter`: 播放与暂停
  - `.` / `>` / `d`: 下一首
  - `,` / `<` / `a`: 上一首
- **跑马灯滚动**: 超长歌曲名与歌手名会自动识别并平滑滚动。

### 安装与使用 🚀

#### 1. 烧录 Cardputer
1. 从项目的 [Releases](releases/) 文件夹中下载编译好的固件：`MacMediaPlayer.bin`。
2. 将该 `.bin` 文件拖入 Cardputer 的 MicroSD 卡根目录。
3. 通过 **M5Launcher** 或其他启动器运行它。 

#### 2. 启动 Mac 后台服务
1. 打开 Mac 终端。
2. 安装必备的 Python 图像与蓝牙通信库：
   ```bash
   pip3 install Pillow bleak --break-system-packages
   ```
3. 启动主机控制台服务：
   ```bash
   python3 mac_host/media_server.py
   ```
4. 打开 Mac 的 **Apple Music** 并随便播放一首歌，尽情享受沉浸的桌面新搭子吧！

### 从源码编译 🛠️
如果需要深度定制 UI 或逻辑，请使用 [PlatformIO](https://platformio.org/) 打开 `firmware/media-companion` 文件夹进行二次开发。
