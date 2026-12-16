# EC060KH1 墨水屏阅读器（ESP32-S3）移植说明

本仓库是 [CrossMux](https://github.com/0x1abin/crossmux) 的 fork，目标是把已有的
阅读器应用层（EPUB/TXT、AirPage、老黄历/时钟表盘、WiFi、BLE 翻页、桌面模拟器）
落到一套新硬件上：

| 项目 | 选型 |
|---|---|
| 主控 | ESP32-S3-WROOM-1，**N16R8**（16 MB Flash + 8 MB Octal PSRAM） |
| 面板 | E Ink **EC060KH1**，6.0" Kaleido 彩色 CFA，1448×1072，300 DPI，34-pin TTL |
| 底板 | `vroland/epdiy-hardware` 的 `versions/v7-kaleido-34`（ESP32-S3 + TPS651851 + PCF8563 RTC + TP4056 充电 + 4-bit SD） |
| 固件底座 | CrossMux + FreeInk SDK（PlatformIO / Arduino 框架） |
| 显示驱动 | 以 epdiy 的 Kaleido 彩色分支为蓝本，新增 `EC060KH1` 配置（先灰度、后彩色） |

## 已确认的方向

1. **固件路线**：fork CrossMux，加板级支持，不重新造阅读器/联网/AirPage/表盘。
2. **显示策略**：先跑通 16 灰阶（阅读/表盘/按键/AirPage），再实现 Kaleido 彩色
   子像素渲染（用于照片、AirPage、休眠画面）。UI 可继续保持黑白/灰阶。
3. **第一步**：工程骨架 + 桌面模拟器先跑通（PC 上验证 UI/表盘/AirPage），再做
   面板驱动 bring-up 与真机验证。

## 文档索引

- [hardware.md](hardware.md)：面板与底板的关键事实、打样/焊接核对清单、风险项。
- [display-driver.md](display-driver.md)：epdiy Kaleido 彩色支持现状、`EC060KH1`
  移植步骤、与 CrossMux/FreeInk `EpdiyLcd` 的对接方案。
- [simulator-windows.md](simulator-windows.md)：本机 Windows 桌面模拟器的环境与构建说明。

## 阶段路线图

### 阶段 0：工程骨架 + 模拟器（进行中）
- 仓库成为 CrossMux fork，`upstream` 指向 `0x1abin/crossmux`（注意本仓库为浅克隆，
  后续可按需 `git fetch --unshallow upstream`）。
- Windows 桌面模拟器可构建运行（见 [simulator-windows.md](simulator-windows.md)）。
- 代码里新增板型标识的规划：
  - 设备宏：`FREEINK_DEVICE_EC060KH1`（或 `EC060KH1` 板名，待定）
  - 硬件环境：`[env:ec060kh1]`，`board = esp32-s3-devkitc1-n16r8`，`memory_type = dio_opi`
  - 模拟器环境：`[env:simulator_ec060kh1]`，`-DSIMULATOR_DEVICE_EC060KH1`
    `-DCROSSMUX_UI_PROFILE_HIGH_DPI`（1448×1072 属高分屏）
- 模拟器先验证：中文界面、老黄历/时钟表盘、AirPage 的图源流程、按键映射。

### 阶段 1：面板驱动 bring-up（ESP-IDF 最小固件或 CrossMux 测试 env）
- 在 epdiy 中新增 `EC060KH1` 显示描述：`1448×1072`、`bus_width`、`bus_speed`、
  波形、CFA 类型。
- 最小测试图：全白/全黑/棋盘格/灰阶条 + **CFA 相位测试图**（R/G/B 隔离块），
  在真屏上确认：
  1. 扫描方向/横竖屏/镜像；
  2. `(x+y)%3` 子像素排列的相位和 RGB 顺序（KH1 与 KH3/KH5 不同）；
  3. VCOM 最佳值（从约 1560 mV 起试，逐步校准）；
  4. 波形刷新档位（GC16/GL16/DU 等）与残影；
  5. 8-bit 总线在 v7 底板上的实际接线是否正确。
- 同步验证：TPS651851 上电时序、RTC（PCF8563）、SD（4-bit SDMMC）、充电状态、
  休眠电流。

### 阶段 2：CrossMux 新板级 Profile
- FreeInk SDK 新增板级配置（`BoardConfig` 的 `BoardProfile`、`Board::EC060KH1`），
  显示后端接入 `EpdiyLcdDriver` 路径或新增 Kaleido 专用后端。
- 输入：物理按键（上一页/下一页/确认/返回/电源等）映射到 `InputManager`；
  BLE 翻页用现有 `BleInput`/`BleKeyboardHost`。
- 存储：SD 卡挂载、字体/书籍目录、休眠图缓存。
- RTC：待机表盘与定时刷新、低功耗唤醒。
- 高分辨率 UI 适配：`CROSSMUX_UI_PROFILE_HIGH_DPI`、字号/布局检查。

### 阶段 3：彩色通路（Kaleido）
- AirPage 上传的 BMP/JPEG 与休眠画面走 RGB → 子像素灰度（含抖动/伽马）→ 4bpp
  帧缓冲 → 彩色显示。
- 评估是否将彩色渲染用于封面、图片查看等场景；阅读正文保持灰阶以保证刷新速度。

### 阶段 4：整机完善
- 待机/休眠策略、刷新策略、功耗实测、OTA、整机验收。

## 待决事项

- 物理按键：v7-kaleido-34 底板上没有现成的用户按键，需要确认飞线/小板方案与空闲 GPIO。
- 前面板灯/前光：底板未见前光电路，按需决定是否加装。
- 波形文件：向屏厂索取 EC060KH1 的波形/LUT 与 TCON 初始化参数是最稳妥的路径；
  否则先用 epdiy 内置波形做功能验证。
