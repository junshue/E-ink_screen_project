# 显示驱动方案：EC060KH1 on epdiy / FreeInk

## 1. epdiy 上游现状（重要）

本地参考克隆：`C:\123\_refs\epdiy`（vroland/epdiy）。

- **`main` 分支没有 EC060KH3 / EC060KH5 / Kaleido 支持**，也没有 CFA 字段。
  `src/displays.c` 只有 ED/EC 系列黑白屏（ED060SCT、ED060XC3、ED097OC4、ED097TC2、
  ED133UT2、ED047TC1/TC2、ED078KC1、ED052TC4、ED103MC2）。
- Kaleido 彩色支持只存在于 martinberlin 维护的分支 **`origin/s3_color_implementation`**
  （未合入 main，最后一次相关提交在 2024 年）：
  - `9f06102` #266 Start adding support for EC060KH* Kaleido（2023-12-07）
  - `6fdfdf6` #266 Preparation to get Kaleido color lookup
  - `780dbde` #266 Add Color Filter type（简单 CFA 枚举）
  - `d43f590` Update Kaleido model since KH3 has different color pattern（EC060KH3 → EC060KH5）
  - `afcaa45` Kaleido working as expected
- 分支新增：
  - `enum EpdColorFilterType { DISPLAY_CFA_NONE, DISPLAY_CFA_KALEIDO, DISPLAY_CFA_DES }`，
    `EpdDisplay_t.display_color_filter`。
  - `EC060KH5` 配置：`.width=1448, .height=1072, .bus_width=8, .bus_speed=20,
    .default_waveform=&epdiy_ED097TC2, .display_color_filter=DISPLAY_CFA_KALEIDO`。
  - 彩色绘制 API：`epd_set_gamma_curve(gamma)`、`epd_get_kpanel_color(x,y,r,g,b)`、
    `epd_draw_cpixel(x,y,r,g,b,fb)`。
  - 核心映射（Kaleido）：`c = (x + y) % 3`，`c==0 → b`、`c==1 → g`、否则 `r`；
    即该位置的 CFA 滤光片颜色所对应的通道值决定该子像素的 4-bit 灰度（减色法：
    滤光片透过其颜色，背板反射强度由子像素灰度控制）。
  - 示例：`examples/color/main/main.c`（彩色色块测试）、`examples/www-image/`
    （v7_raw 板 + SD 卡看图）。

> 注意：`lvgl_epaper_drivers` 的 `lvgl_tft/epdiy_epaper.cpp` 里出现的
> `epd_init(&epd_board_v7, &EC060KH3, ...)` 来自该彩色分支的早期版本（KH3 改名 KH5 之前），
> 不能在 epdiy main 上编译。

## 2. EC060KH1 需要移植的内容

### 2.1 CFA 排列（必须真机标定）
公开资料里 KH1 与 KH3/KH5 的 CFA 排列不同，且没有现成代码。步骤：
1. 先用 `EC060KH5` 的 `(x+y)%3 → B,G,R` 映射跑彩色测试图。
2. 如果颜色错位/串色，写一个 **CFA 探针图**：在屏幕上画若干大色块（纯红/绿/蓝），
   每个色块内部按预期的 3 种相位之一把对应通道置亮/其余置暗，观察实际颜色。
3. 把结果固化成一个 `epd_get_kpanel_color()` 的变体（可能需要 `x`、`y` 的系数或
   偏移量不同，例如 `(x + 2*y + phase) % 3` 或行交替顺序），并用实拍图确认。
4. 同时确认屏幕默认扫描方向：epdiy 彩色分支对 KH5 使用 `DISPLAY_TYPE_GENERIC`，
   KH1 若出现旋转/镜像需加 `DISPLAY_TYPE_HORIZONTAL_MIRRORED` 或在绘制时旋转坐标。

### 2.2 波形与刷新档位
- 分支里 KH5 借用 `epdiy_ED097TC2` 波形（1448×1072 与 ED097TC2 的 1200×825 不同，
  只是权宜之计）。KH1 应尽量拿到官方波形；拿不到时：
  - 灰度/黑白模式：先验证 `MODE_GC16`、`MODE_GL16`、`MODE_DU` 的实际效果和残影；
  - 记录温度和刷新次数对残影的影响，决定是否周期性全刷。
- 刷新速度参考：epdiy v7 使用 ESP32-S3 LCD_CAM 外设并行输出，8-bit 总线、20 MHz
  （`bus_speed`）是分支里 KH5 的设置，KH1 可先沿用再微调。

### 2.3 内存与 API
- 4bpp 帧缓冲 776,128 B；`epd_hl_init()` 需要 front+back 两帧 ≈ 1.55 MB PSRAM。
- 4bpp 编码：每字节 2 像素，**偶数列在低半字节、奇数列在高半字节**；
  `0x0` = 黑，`0xF` = 白（与 FreeInk `EpdiyLcd` 注释一致）。
- 灰度绘制（非彩色模式）直接用 epdiy 的 4bpp 灰度/`epd_draw_pixel` 即可；
  彩色模式用 `epd_draw_cpixel` 或在宿主侧先把 RGB 图像转成 4bpp 子像素灰度。

## 3. 与 CrossMux / FreeInk SDK 的对接

### 3.1 现有 `EpdiyLcd` 是什么
`freeink-sdk/libs/display/EpdiyLcd/` 是 FreeInk 为 **Read Pico**（ESP32-S3 + E0470
1216×684 裸屏 + SY7636A 电源 + CW32L010 PMU）引入的 epdiy 裁剪版（vendored epdiy
v2.0.0 fork，LGPL-3.0-or-later），只包含 LCD_CAM 输出路径和 E0470 波形，**没有 Kaleido
CFA 支持**，并且假定 2-bit 选择平面/1bpp 底图的灰阶叠加模式（`EpdiyLcdRefresh`:
Full/Half/Fast/TextTurn）。

epdiy 是 LGPL-3.0-or-later，CrossMux 是 MIT；FreeInk 已经以 vendored 形式引入过
epdiy（Read Pico），需要保留版权声明与可重链接等合规要求。

### 3.2 建议的接入方式（分两步）
**步骤 A（灰度先跑通）**
- 新增一个 Kaleido 版 epdiy 后端库（例如 `freeink-sdk/libs/display/EpdiyKaleido/`
  或扩展 `EpdiyLcd`），直接整合：
  - 当前 epdiy main（或彩色分支）的 `output_lcd/` + `board/epd_board_v7.c` +
    `board/tps65185.c`；
  - 新增 `EC060KH1` 显示描述与 CFA 映射；
  - 板级电源时序（TPS651851 + UPSEQ）放在 FreeInk 的 `BoardEC060KH1` 里。
- 先以 1bpp → 4bpp 的灰度路径工作（阅读、表盘、AirPage 初始版本）。
- 1448×1072 在 CrossMux 中启用高分 UI：参考 `readpico` env 的
  `-DCROSSMUX_UI_PROFILE_HIGH_DPI`；同时检查 300 DPI 下字号/行高是否需要额外放大
  （`BoardProfile::uiScale`）。

**步骤 B（彩色）**
- 给后端增加整帧 RGB888 → 4bpp 子像素灰度路径：
  - 渲染/解码出 RGB 图（AirPage 的 BMP/JPEG、休眠图）→ 抖动（误差扩散或有序抖动）
    + 伽马校正（分支示例 `epd_set_gamma_curve(0.4)`，实际值按观感调）→ 按 CFA 排列
    将 R/G/B 通道写入对应子像素 4-bit 灰度。
  - 刷新用 GC16（16 灰阶）；全彩照片刷新时间会明显长于文字翻页，符合预期。
- 阅读界面建议保持灰阶/黑白以换取刷新速度和对比度；封面/图库/照片/休眠图用彩色。

### 3.3 板级 Profile 需要提供的字段（FreeInk `BoardProfile`）
参考 `freeink-sdk/libs/hardware/BoardConfig/include/BoardConfig.h` 中 `READ_PICO`：
- `board = Board::EC060KH1`，`name = "ec060kh1"`
- `inputStyle`：物理按键（需按实际按键方案选择/扩展 InputStyle）
- `displayController`：沿用 `LgfxEpd`/新增 `EpdiyKaleido` 标识（取决于驱动选择方式）
- `displayWidth = 1448`，`displayHeight = 1072`
- `display` SPI 引脚可填 `PIN_UNASSIGNED`（并行总线配置放独立 `EpdiyKaleidoConfig`）
- `sdmmc`：4-bit SD 引脚（从原理图核对）
- `sensors`：I2C 引脚（SDA=39, SCL=40）+ `rtc = Pcf8563`（地址 0x51）
- `power`：TPS651851 的 I2C 地址/中断、按键/电池引脚
- `grayscaleLevels = 16`（Kaleido 4-bit 背板）
- `uiScale`：根据 300 DPI 观感设定（默认 1.0 先跑通再调）

### 3.4 新环境（待实现）
```ini
[ec060kh1_hardware]
extends = base, firmware_tuned
board = esp32-s3-devkitc1-n16r8        ; 与 readpico 相同模组档位
board_build.mcu = esp32s3
board_build.arduino.memory_type = dio_opi
build_flags =
  ...
  -DFREEINK_DEVICE_EC060KH1=1
  -DCROSSMUX_UI_PROFILE_HIGH_DPI
  -DBOARD_HAS_PSRAM
  ...

[env:ec060kh1]
extends = ec060kh1_hardware, mode_dev

[env:simulator_ec060kh1]
extends = env:simulator
build_flags =
  ${env:simulator.build_flags}
  -DSIMULATOR_DEVICE_EC060KH1
  -DCROSSMUX_UI_PROFILE_HIGH_DPI
```

## 4. 参考代码位置（本地 `C:\123\_refs`）

| 参考 | 路径/分支 | 用途 |
|---|---|---|
| epdiy 彩色分支 | `epdiy` @ `origin/s3_color_implementation` | Kaleido CFA、`epd_draw_cpixel`、`examples/color`、`examples/www-image` |
| epdiy-hardware | `epdiy-hardware/versions/v7-kaleido-34` | v7-kaleido-34 原理图/PCB/BOM |
| FreeInk EpdiyLcd | 仓库内 `freeink-sdk/libs/display/EpdiyLcd` | v7 风格 LCD_CAM epdiy 接入、1bpp/灰阶转换、电源钩子 |
| CrossMux Read Pico 文档 | `docs/engineering/read-pico.md` | ESP32-S3 + 并行墨水屏的工程经验与踩坑记录 |
| lvgl_epaper_drivers | `C:\123\_refs\lvgl_epaper_drivers/lvgl_tft/epdiy_epaper.cpp` | 早期 EC060KH3 彩色渲染示例（RGB233 → 子像素） |
