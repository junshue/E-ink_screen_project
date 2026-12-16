# 硬件事实与核对清单（EC060KH1 + v7-kaleido-34）

> 信息来源：`vroland/epdiy-hardware`（本地参考克隆 `C:\123\_refs\epdiy-hardware`）、
> `vroland/epdiy` 历史提交、公开的 E Ink 面板型号表（Modos-Labs Glider 项目）。
> 标注“待核对”的条目必须在打样/焊接/上电前确认。

## 1. 面板：EC060KH1

| 项目 | 值 | 说明 |
|---|---|---|
| 尺寸 | 6.0" | 玻璃基 CFA 彩色面板（E 前缀） |
| 类型 | E Ink Kaleido（彩色滤光片阵列，CFA） | 底仍是单色电子墨水背板，靠子像素灰度 + CFA 呈色 |
| 分辨率 | **1448 × 1072** | 300 DPI，与 EC060KH3/KH5、ED060KHC 同分辨率 |
| 接口 | TTL 并行，34-pin FPC | 无板载 TCON，主控直接产生行列时序 |
| 年份/平台 | 约 2019，SA1452-FOA（EVB 平台） | PocketBook Color PB633 同款 |
| 反射率/对比度 | R typ 20%，CR typ 16:1 | 彩色模式对比度低于黑白 Carta |

### 与 KH3 / KH5 的差异
epdiy 彩色分支的提交 `d43f590`（"Update Kaleido model since KH3 has different color
pattern"）明确说明 **KH3 的 CFA 排列与后续型号不同**，因此把 `EC060KH3` 配置改名为
`EC060KH5`。目前没有公开代码给出 **KH1** 的 CFA 排列，必须用实测确定（见
[display-driver.md](display-driver.md)）。

## 2. 帧缓冲与内存

- epdiy 4bpp 格式：每像素 4 bit，`1448 × 1072 / 2 = 776,128 B ≈ 758 KiB` 每帧。
- epdiy 高层 `epd_hl_init()` 分配 front/back 两帧（`MALLOC_CAP_SPIRAM`）≈ **1.55 MB**。
- CrossMux 自身的 1bpp 页面缓冲 `1448 × 1072 / 8 ≈ 194 KiB`，灰阶选择平面另算。
- 结论：**PSRAM 必须**。底板原理图中的模组只写了通用型号 `ESP32-S3-WROOM-1`，
  采购/BOM 必须指定 **N16R8**（16 MB Flash + 8 MB Octal PSRAM）或至少 N8R8。

## 3. 底板：epdiy-hardware `versions/v7-kaleido-34`

从 KiCad 原理图/PCB 提取到的关键信息：

| 部件 | 型号/网络 | 备注 |
|---|---|---|
| MCU 模组 | `ESP32-S3-WROOM-1`（通用值，未写 PSRAM 版本） | 打样必须选 N16R8；Octal PSRAM 占用 GPIO33–37 |
| 电子墨水电源 | **TPS651851RSLR**（注意不是 TPS65185） | I2C 配置总线：`SDA=GPIO39`、`SCL=GPIO40`（最终以 v1.1 原理图为准）；`TPS_PWRUP`/`TPS_WAKEUP`/`TPS_nINT` 由 I/O 扩展器控制 |
| I/O 扩展器 | **PCA9535PW**（U2） | 16 位 I2C GPIO 扩展；旧版网表里用于 `EXT1..EXT8`、`EP_MODE`、`EP_OE` 以及 TPS651851 的 `PWRUP/WAKEUP/VCOM_CTRL/nINT` 控制（引脚以 v1.1 原理图为准） |
| RTC | **PCF8563T**（U7） | I2C 挂在配置总线，`RTC_INT` 经焊盘跳线 `JP2 (RTCINT_GPIO1)` 可选接 GPIO38/GPIO1 类引脚；`RTC_CLK` 引出到排针，需核对 |
| 充电 | TP4056（U11） | USB 供电，锂电池充电；`~CHRG`/`~STDBY` 状态脚是否进 MCU 待核对 |
| USB 串口 | CH340C（U9） | 与 ESP32-S3 原生 USB（GPIO19/20）并存 |
| 存储 | microSD 卡座 `THD2528-11SD-GF`（J11），4-bit：`SD_CLK`/`SD_CMD`/`SD_D0..D3` | SDMMC 4 线模式，引脚号待从 v1.1 `kicad_sch` 整理 |
| 电平转换 | RY3730（U6 等） | 用于墨水屏/扩展信号电平 |
| 显示总线（v7） | 16 根数据线 D0–D15（GPIO5–14、15–18、21、47 等）+ XCL/CKV/STH(XSTL)/LEH/STV + EP_MODE/EP_OE/BORDER | 8-bit 面板只用 8 根，且 epdiy 8-bit 模式用 `data[8..15]`，见风险 3 |
| 显示 FPC | 34-pin FPC：`FH34SRJ-6S-0.5SH_99`（J6）、`AXT-310124`（J10） | 适配器版本目录 `versions/v7-kaleido-34`；连接器朝向/线序需核对 |
| 电源/接口 | USB-C（J1）、电池座（J5）、扩展排针（J2/J7 等）、测试点 | 具体引脚见 `v7-kaleido.kicad_sch`（v1.1） |
| 按键/前光 | **原理图中未见用户按键（无 SW_Push）、无前光 LED 驱动** | 阅读器需求需另加（见风险 7） |

> 注意：同目录下的 `v7-kaleido.xml` 网表看起来来自较早版本（没有 SD 网络，J4 仍是
> 34-pin 连接器），与 `v7-kaleido.kicad_sch` v1.1 不一致。引脚映射请以 v1.1 原理图/
> 新导出的网表为准，上表连接器/器件型号取自当前 `kicad_sch`。

原理图路径（本地参考）：`C:\123\_refs\epdiy-hardware\versions\v7-kaleido-34\v7-kaleido.kicad_sch`。

## 4. 打样/上电前核对清单

1. **模组型号**：BOM 明确写 `ESP32-S3-WROOM-1-N16R8`（或 N8R8）。确认底板没有占用
   GPIO33–37（Octal PSRAM 内部使用）；v7 原理图里这些脚未被显示/配置总线使用。
2. **FPC 连接器与方向**：确认 EC060KH1 的 FPC 是 34-pin 同向/反向、金手指朝向与
   `v7-kaleido-34` 连接器一致；核对 pin 1 位置与原理图符号。
3. **8-bit 数据总线映射（重点）**：epdiy 的 LCD 输出在 `bus_width=8` 时使用
   `data[8..15]` 这 8 个引脚（见 `src/output_lcd/lcd_driver.c` 中
   `for (i = 16 - bus_width; i < 16; i++)`）。而 v7-kaleido-34 的 34-pin 面板数据线
   `D0–D7` 接在 ESP32-S3 的 GPIO5/6/7/15/16/17/18/8（即 epdiy v7 的 `D0..D7`，
   位于 `data[0..7]`），`D8–D15` 是给 50-pin 屏用的。因此在面板配置为 `bus_width=8`
   时，必须**把 `lcd_bus_config_t.data[8..15]` 重映射为面板 D0–D7 对应的 GPIO**
   （或在 epdiy 中调整 8-bit 模式取哪 8 个 data 索引），否则数据会输出到未连接的
   引脚上。这是 bring-up 时首先要验证的点（可先用 GPIO 翻转/逻辑分析仪确认）。
4. **TPS651851 上电时序**：TI E2E 上 epdiy-hardware 作者反馈，较新的 Kaleido/Carta 1300
   面板需要非默认 `UPSEQ`（VSS→VDD→VNEG→VPOS→VCOM 等），需在 standby 下写
   `UPSEQ0/UPSEQ1 (0x09/0x0A)` 后再使能。首版 bring-up 要准备好验证/修改该时序
   （epdiy 在 `epd_board_v7.c` / `tps65185.c` 里已有相关接口，具体寄存器以芯片手册为准）。
5. **VCOM**：epdiy 彩色示例对 Kaleido 用 `epd_set_vcom(1560)`；`lvgl_epaper_drivers`
   示例用 `1760`。不同屏个体差异大，**从 1560 mV 起步**逐级微调观察残影/对比度；
   VCOM 错误会导致残影加重甚至长期直流损伤。确认 v7 板是否支持软件写 VCOM
   （TPS651851 的 VCOM 由 PMIC 输出，通常需 I2C 写寄存器；`epd_set_vcom` 回调是否实现要核对）。
6. **波形（LUT）**：epdiy 彩色分支对 EC060KH5 借用了 `epdiy_ED097TC2` 波形（注释说
   ED047TC2 “灰阶更多但并不对”）。KH1 没有现成波形；优先向供应商索取官方波形文件，
   否则先用内置波形做灰度/CFA 功能验证，再评估残影与刷新率。
7. **按键**：需求含“物理按键翻页”。v7-kaleido-34 没有现成按键；方案：
   - 在底板空闲 GPIO/测试点焊 4–6 个轻触按键（上/下/确认/返回/电源），或
   - 做一块小按键板通过 Qwiic/I2C 扩展（如 PCA9555），或
   - 直接用 GPIO 矩阵。需要结合原理图列出可用引脚后再定。
8. **RTC / 休眠**：PCF8563T 的中断脚（`RTC_INT`）是否接到 ESP32-S3 可唤醒引脚
   （RTC GPIO / EXT0/1 或 deep sleep 定时器方案）；若无法硬件唤醒，可用内部 RTC
   定时器 + 定期同步 PCF8563 时间。
9. **SD 卡**：确认 SD 卡检测脚、供电是否有独立开关（便于休眠断电）；CrossMux 的
   `BoardConfig::sdmmc` 支持 4-bit 模式，需要按原理图填引脚。
10. **充电与电量**：TP4056 提供充电状态脚（CHRG/STDBY），是否接到 GPIO 用于电量显示；
    电量检测（ADC 分压）网络待核对。
11. **USB 串口/JTAG**：v7 板用原生 USB（GPIO19/20）；注意与 UART0（GPIO43/44）
    的占用冲突，参考 CrossMux Read Pico 环境已把 console 切到 USB-Serial-JTAG。
12. **面板尺寸/开模**：1448×1072 6" 300 DPI 可视区约 121×90 mm 左右（以数据手册为准），
    外壳/前框留边、CFA 可视区精确尺寸需拿到数据手册确认。
