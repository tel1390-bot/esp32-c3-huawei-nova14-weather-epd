# 墨水屏天气站 · ESP32-C3 SuperMini + 华为 Nova14 墨水屏手机壳

把 [lmarzen/esp32-weather-epd](https://github.com/lmarzen/esp32-weather-epd) 那套「低功耗电子墨水天气站」的思路和界面，搬到你手上的两块硬件上：

- **屏幕**：华为 Nova14 墨水屏手机壳里的 3.98 寸四色电子纸（**768×552**，黑/白/红/黄，驱动 IC **JD79665**，SPI）
- **主控**：ESP32-C3 SuperMini（4MB Flash，无 PSRAM，单核 RISC-V）

> 现成固件：[Releases](https://github.com/tel1390-bot/esp32-c3-huawei-nova14-weather-epd/releases)｜问题反馈：[Issues](https://github.com/tel1390-bot/esp32-c3-huawei-nova14-weather-epd/issues)

![效果示意图](preview.png)

> 上图是 `tools/preview.py` 按固件里同一套坐标参数渲染的效果稿，实际屏幕颜色会更"哑光"一些（四色电子纸的红色偏砖红、黄色偏土黄）。

---

## 和原项目的对应关系

| 项目 | 原版 esp32-weather-epd | 本项目 |
|---|---|---|
| 屏幕 | 7.5" 800×480 黑白（GxEPD2） | 3.98" 768×552 **四色**（JD79665 裸驱） |
| 主控 | ESP32（FireBeetle 2 ESP32-E，可带 PSRAM） | ESP32-C3 SuperMini（**无 PSRAM**，106KB 帧缓存放内部 RAM） |
| 天气数据 | OpenWeatherMap One Call 3.0（要订阅/绑卡） | **Open-Meteo**（免费、免 Key、覆盖全国）+ 空气质量 |
| 文字 | 英文 GFX 字库（LittleFS 存放） | **内置中文点阵字库**（1bpp，编译进 flash，不占文件系统） |
| 局部刷新 | 支持 | 四色屏不支持，每次全屏刷新（约 14s） |
| 布局 | 800×480 横屏 | 768×552 重新排版（当前天气 + 5 日预报 + 24 小时温湿度曲线） |
| 低功耗 | 深睡 + 定时唤醒 | 相同（默认 30 分钟一刷） |

界面元素基本对齐原版：左上当前温度/天气/体感/湿度/气压/风，右上 5 日预报，下方 24 小时温度曲线 + 降水概率柱，页脚日出日落/空气质量/更新时间。

---

## 硬件与接线

### 屏幕从哪来

华为 Nova14 系列的墨水屏手机壳（原价 299 元左右，二手十几块就能买到）背面就是一块 3.98" 四色电子纸。拆掉外壳、取下屏幕（或连原 PCB 一起用），得到一条 **8pin FPC 排线**：

```
GND  VCC(3.3V)  SCK  MOSI  DC  CS  RST  BUSY
```

> ⚠️ **排线顺序各批次不一致，务必先用万用表确认 GND / VCC**（GND 与外壳地、VCC 与板上 3.3V 电容相通）。接反 VCC/GND 会直接烧屏，这一步不要凭猜。

### 接线表（默认引脚，可在 `src/board.h` 改）

| 屏幕 | ESP32-C3 SuperMini |
|---|---|
| VCC (3.3V) | 3V3 |
| GND | G |
| SCK / CLK | GPIO4 |
| MOSI / SDA / DIN | GPIO6 |
| DC | GPIO1 |
| CS | GPIO7 |
| RST | GPIO2 |
| BUSY | GPIO10 |

这套引脚与 InkSight 的 C3 方案一致，照着现成的接线图/PCB 走就行。

### 其他

- **电池**：3.7V 锂电池 → 3.3V LDO（如 ME6211）供板子，或直接买带电池管理的 C3 小板。屏幕刷新瞬间电流会冲到 30–40mA，LDO 要留余量。
- **电量检测**：`GPIO0` 接 100k/100k 分压（`BAT_DIVIDER=2.0`）。
- **按键**：板载 BOOT（GPIO9）长按 3 秒开机 = 清空 WiFi 重新配网。
- 不需要 BME280：室内温湿度这版没做（C3 引脚/内存都紧张，且四色屏刷新慢，室内数据意义不大）。想加可以挂 I²C 到 GPIO5/GPIO20，再在 `ui.cpp` 加一行。

---

## 快速开始

### 0. 已经给你编好了（推荐先试这个）

`firmware/` 里是完整可烧录的整片镜像（含 bootloader + 分区表 + 应用，4MB，烧到 `0x0` 即可）。也可以用 `tools/build.ps1` 自己重新编译生成：

| 文件 | 用途 | 体积 |
|---|---|---|
| `firmware/panel_test.bin` | **先烧这个**：面板自检（色块+网格+文字），验证接线 | 4MB 镜像（应用 446KB） |
| `firmware/weather_epd.bin` | 正式天气固件 | 4MB 镜像（应用 1.26MB，RAM 全局 144KB/320KB） |

> 仓库里不放这两个 4MB 二进制（体积太大），请到 GitHub **Releases** 页面下载，或用 `tools/build.ps1` 本地一键生成。

烧录（任选一种）：

```bash
# A) esptool（python -m esptool 也可）
esptool.py --chip esp32c3 --port COM5 --baud 921600 write_flash 0x0 firmware/panel_test.bin

# B) arduino-cli 直接烧（不用先编译）
arduino-cli upload -p COM5 --fqbn esp32:esp32:esp32c3:CDCOnBoot=cdc,PartitionScheme=huge_app --input-dir .acli_out_pt

# C) flash_download_tool / 乐鑫官方工具：地址填 0x0，选 bin 文件
```

> 连不上串口就先按 BOOT 键再插线（C3 SuperMini 的 USB 是原生 USB-JTAG，一般插上就能识别成 COM 口）。

### 1. 装环境

两条路线，任选：

- **PlatformIO（本仓库自带 `platformio.ini`）**：`pip install platformio` 或 VSCode 插件
- **arduino-cli（本机验证用的就是这条）**：装好 `esp32:esp32` 核心（3.x 版本）+ `ArduinoJson` 库

```bash
# arduino-cli 路线需要的一次性准备
arduino-cli lib install "ArduinoJson"
```

`build_sketch/weather_epd/` 是给 arduino-cli 用的壳，里面的 `src` 是指向项目 `src/` 的目录联接（junction），所以两边共用同一份源码，不用维护两份。

### 2. 先烧「面板自检」固件

```bash
pio run -e panel_test -t upload          # PlatformIO
# 或
powershell tools/build.ps1 -PanelTest    # arduino-cli：编译 + 生成 firmware/panel_test.bin
```

屏幕上应出现：**顶部四条色块（黑/红/黄/白）+ 40px 网格 + 文字**。
- 色块正常 → 接线和驱动都对，可以进下一步；
- 全白/全黑/花屏 → 看下面的「排障」一节。

### 3. 改配置（两种方式，推荐用手机网页改）

**方式 A：配网页改（不用重新编译）**

第一次开机 WiFi 连不上（或者烧的固件里还是占位 WiFi）时，板子会开热点 `WeatherEPD-XXXX`。
手机连上这个热点，浏览器打开 `http://192.168.4.1`，页面上可以填：

| 字段 | 说明 |
|---|---|
| WiFi 名称 / 密码 | 家里 2.4G 网络（C3 不支持 5G） |
| 城市名 | 屏上显示的名字，**字库里已内置全国省会和主要城市**（镇江、丹阳、南京、常州、无锡…） |
| 副标题 | 城市名旁边的小字，可留空 |
| 纬度 / 经度 | Open-Meteo 用这个坐标取天气，不确定填到小数点后 2 位就够 |
| 刷新周期 | 5–1440 分钟，改完立刻生效 |

保存后自动重启，所有设置存进 NVS（掉电不丢）。页面底部还有「清空配网与设置」。
配网页面还会**检查字库缺字**：如果填的城市名里有没做字模的汉字，会直接提示你去补字，不会让你烧完才发现屏上是空白。

> **「先看版面效果」按钮**：表单里改完城市名，不保存也能先点一下——板子会用示例天气数据画一版 768×552 的真版面，直接回一张 BMP 在浏览器里打开（212KB，手机上等一两秒）。看得就是屏上的排布：城市名放不放得下、字号会不会挤到电量图标、5 日列宽度、曲线高度。页眉会写「版面预览」，避免误当成真实天气。

> 长按 BOOT 键 3 秒开机 = 清空 WiFi 重新配网（城市/坐标保留）；配网页里的「清空」会把 WiFi 和设置一起清掉。

**网页预览（所见即所得）**

配网页「预览」那一栏的图，是板子现场渲染出来的：`/preview.bmp` 会用示例天气按当前填的城市名画一整版，
转成 768×552 的 BMP 直出给浏览器。字号、排版、四色和屏上完全一致，所以改完城市名点一下「刷新预览」，
就能提前看到名字会不会顶到边、会不会自动降到小字号（超过 210px 会自动换 `cjk22`）。

- 预览里的**天气数值是示例数据**（配网时板子还没连上家 WiFi），它的作用只是校验版式；
- 真实天气要保存重启、联网刷新后才会出现在屏上；

> 为什么不是 2bpp：BMP 标准只认 1/4/8/16/24/32 位，2bpp 浏览器不认。固件每发一行就把 2bpp 帧缓存展开成 4bpp（每字节 2 像素），整幅 210KB 左右。
> `tools/selftest_bmp.py` 用同一套偏移和调色板在 PC 上生成测试图，再用 PIL 读回逐像素比对 —— 头里的偏移、调色板顺序、位序只要错一个字节，这个自检就会报出来。


**方式 B：改 `src/config.h` 重新编译**（适合当"出厂默认值"，或者懒得连热点）

```c
#define WIFI_SSID     "你家WiFi"
#define WIFI_PASSWORD "密码"
#define DEFAULT_LATITUDE  32.1877      // 镇江
#define DEFAULT_LONGITUDE 119.4250
#define DEFAULT_CITY      "镇江"
#define DEFAULT_SUBTITLE  "江苏"
#define DEFAULT_SLEEP_MINUTES 30
```

> `config.h` 里的值只是**出厂默认值**，只要配网页保存过一次，就以 NVS 里的为准。

### 4. 编译烧录

```bash
pio run -e weather -t upload             # PlatformIO
powershell tools/build.ps1               # arduino-cli → firmware/weather_epd.bin
```

实测（arduino-cli + esp32 core 3.3.12，huge_app 分区，含全国城市字库 + 配网页）：

```
Sketch uses 1317051 bytes (41%) of program storage space. Maximum is 3145728 bytes.
Global variables use 144624 bytes (44%) of dynamic memory, leaving 183056 bytes for local variables.
```


也就是说 106KB 帧缓存 + 64KB 字库压完，还留 183KB 堆给 WiFi + TLS，**C3 无 PSRAM 也够用**（这是本项目最担心的点，已通过实测编译 + 内存统计排除）。

串口会打印 WiFi 连接、JSON 解析、面板刷新耗时，方便排查（`pio device monitor` 或 `arduino-cli monitor -p COM5`）。

### 5. 首次开机会怎样

1. 连 WiFi（15s 超时）→ 失败则开热点 `WeatherEPD-XXXX`，手机连上后浏览器打开 `192.168.4.1`，一次填完 WiFi + 城市 + 坐标 + 刷新周期，保存重启；
2. NTP 对时（阿里/腾讯）；
3. 拉 Open-Meteo 天气 + 空气质量；
4. 画屏 → 刷新（约 14s）→ 面板深睡 → C3 深睡（默认 30 分钟，配网页可改）。

---

## 固件结构

```
src/
├── main.cpp          启动流程：读 NVS 配置 → WiFi → NTP → 取天气 → 画 → 刷 → 深睡/配网；
│                     还带配网页（/、/save、/reset）和预览图端点（/preview.bmp，4bpp BMP）
├── board.h           引脚、屏参、电池分压比
├── config.h          出厂默认值：WiFi / 经纬度 / 城市 / 刷新周期
├── settings.h/.cpp   运行期配置：NVS 读写 + 字库缺字检查
├── preview.h/.cpp   配网页的版面预览：示例数据画版 → 4bpp BMP 逐行输出
├── canvas.h/.cpp     768×552 2bpp 四色画布（点/线/矩形/圆/文字/位图）
├── fonts.h          字体声明
├── fonts_data.cpp   tools/gen_fonts.py 生成的 1bpp 点阵（≈140KB，放 flash）
├── epd_jd79665.*    JD79665 初始化/写屏/刷新/深睡（移植自 InkSight，MIT）
├── weather.*        Open-Meteo 请求、WMO 代码→中文、风力/风向/AQI
├── icons.cpp        四色天气图标（程序绘制，无图片资源）
└── ui.cpp           版面：页眉/左栏/5 日预报/24 小时曲线/页脚/错误页
tools/
├── gen_fonts.py     生成中文与拉丁点阵字库（支持 --extra 临时加字）
├── check_chars.py   检查界面里用到的字是否都有字模
├── check_bmp.py     离线校验 /preview 输出格式（把 preview.png 转成同样的 4bpp BMP）
├── preview.py       渲染效果示意图（preview.png）
├── selftest_bmp.py  校验预览图 BMP 头/调色板/位序（PIL 读回逐像素比对）
└── build.ps1        一键编译（arduino-cli 路线），产物写到 firmware/
build_sketch/
└── weather_epd/     arduino-cli 用的 sketch 壳，src 是指向项目 src/ 的目录联接
firmware/
├── panel_test.bin   面板自检固件（整片镜像，烧 0x0）
└── weather_epd.bin  天气固件（整片镜像，烧 0x0）
```

### 想加字 / 换城市

字库默认含 **全国 34 个省级行政区 + 100 多个主要城市名 + 界面用语**，约 700 个汉字 × 3 个字号（16/22/28px）+ 拉丁 5 个字号，一共约 140KB flash。

你要的地名不在里面时，两种加法：

```bash
# 临时加几个字（最省事，不用改脚本）
python tools/gen_fonts.py --extra "句容茅山"
python tools/check_chars.py

# 永久加：把字写进 tools/gen_fonts.py 的 CJK_CHARSET 再跑一次
python tools/gen_fonts.py
```

> 配网页保存城市名时会用 `font_cjk28` 校验缺字，缺字会直接提示——所以先补字库再加城市名，否则屏上是空白。

---

## 功耗估算

| 阶段 | 电流 | 时长 |
|---|---|---|
| WiFi 连接 + 取数 | ~90mA（峰值 250mA） | 5–8s |
| 面板刷新 | ~25mA | 14s |
| C3 深睡 | ~15–30µA | 30min |

一次刷新约 0.35mAh，30 分钟一刷 ≈ 17mAh/天 → **2000mAh 电池可跑 3 个月以上**。把配网页里的刷新周期改成 60 分钟基本就是半年。

> 四色屏刷新一次要 14 秒，且不能局刷，所以不建议做"每分钟更新时钟"，这块屏的正确用法就是低频刷新。

---

## 排障

| 现象 | 先查什么 |
|---|---|
| 全白，串口有 `BUSY 超时` | BUSY 线没接/接错，或 VCC 没到 3.3V |
| 屏幕全黑后不动 | RST 没接，或 SPI 模式不是 MODE0 |
| 花屏/斜条纹 | SCK 与 MOSI 接反，或排线接触不良（FPC 座没压紧） |
| 颜色反了（黑变白） | 面板批次不同，把 `canvas.h` 的 `BLACK/WHITE` 两个枚举值对调 |
| 刷新很慢（>60s） | 正常四色屏 14–20s；若 60s+ 检查 `0x3F`/VCO M 电压寄存器是否被改 |
| 中文位置有方框/空白 | 该字没有字模，跑 `python tools/check_chars.py` 补字 |
| 内存不足/启动就重启 | 帧缓存 106KB 在静态区，C3 只剩约 150KB 堆；把 `SHOW_HOURLY` 关掉试试，或换 S3 |
| 天气一直失败 | 串口看 HTTP 码：`-2` 是 TLS/网络，`4xx` 是参数；公司网/校园网可能拦 HTTPS |

---

## 许可与致谢

- 本项目代码：MIT。
- 天气/排版思路来自 [lmarzen/esp32-weather-epd](https://github.com/lmarzen/esp32-weather-epd)（GPL-3.0）——**本项目没有直接拷贝它的源码，只沿用了功能与界面思路**；如果你要再分发时把它的代码合进来，注意 GPL 传染。
- JD79665 初始化序列与刷新流程来自 [krstc/InkSight_adapt_HUAWEI_eink](https://github.com/krstc/InkSight_adapt_HUAWEI_eink)（MIT），文件头已保留出处。
- 天气数据：[Open-Meteo](https://open-meteo.com/)（CC BY 4.0）。
