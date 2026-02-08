# 编译和刷写指南

## 硬件准备

- ESP32 开发板（如 ESP32-DevKitC）
- SSD1306 OLED 显示屏（128x64，I2C 接口）
- 杜邦线若干

## 引脚连接

| OLED Pin | ESP32 Pin |
|----------|-----------|
| VCC      | 3.3V      |
| GND      | GND       |
| SDA      | GPIO 21   |
| SCL      | GPIO 22   |

## 软件准备

### 1. 安装 ESP-IDF

```bash
# 创建 ESP 目录
mkdir -p ~/esp
cd ~/esp

# 克隆 ESP-IDF v5.2
git clone -b v5.2 --recursive https://github.com/espressif/esp-idf.git

# 安装工具链
cd ~/esp/esp-idf
./install.sh esp32

# 设置环境变量（每次新终端都需要运行）
. ~/esp/esp-idf/export.sh
```

### 2. 编译项目

```bash
# 进入项目目录
cd ~/Desktop/projects/aibo-frame-dev/board_game_helper

# 设置目标芯片为 ESP32
idf.py set-target esp32

# 编译项目（首次编译较慢，约 5-10 分钟）
idf.py build
```

编译成功后，会显示：
```
Project build complete. To flash, run this command:
.../esptool.py --chip esp32 -p PORT -b 460800 --before=default_reset --after=hard_reset write_flash --flash_mode dio --flash_freq 40m --flash_size 2MB 0x1000 bootloader/bootloader.bin 0x10000 board_game_helper.bin 0x8000 partition_table/partition-table.bin
```

### 3. 刷写固件

连接 ESP32 到电脑，找到串口：

```bash
# macOS
ls /dev/cu.*

# Linux
ls /dev/ttyUSB*
```

刷写并监控：

```bash
# 替换 PORT 为实际串口，如 /dev/cu.usbserial-0001 或 /dev/ttyUSB0
idf.py -p PORT flash monitor

# 例如：
idf.py -p /dev/cu.usbserial-0001 flash monitor

# 只刷写不监控
idf.py -p PORT flash

# 只监控（不刷写）
idf.py -p PORT monitor
```

退出监控：`Ctrl + ]`

## 预期输出

刷写成功后，串口监控会显示：

```
I (0) cpu_start: Starting scheduler on APP CPU.
I (main) main: Starting complete demo...
I (main) main: Initializing display...
I (display) display: Initializing OLED display (SDA=21, SCL=22)
I (display) display: OLED display initialized successfully
I (main) main: Display initialized successfully
I (main) main: Initializing animation system...
I (main) main: Loading template...
I (main) main: Template 'turn_info' loaded successfully
I (main) main: Binding parameters...
I (main) main: Bound turn number: 5
I (main) main: Bound player HP: 85
I (main) main: Bound enemy HP: 60
I (main) main: Rendering canvas...
I (main) main: Canvas rendered
I (main) main: Starting animations...
I (main) main: Animation 0 started (ID: 1)
I (main) main: Animation 1 started (ID: 2)
I (main) main: Animation 2 started (ID: 3)
I (main) main: Entering main loop
```

OLED 屏幕会显示：
- 顶部：黑色背景条 + "Turn 5" 文字
- 中部："Player HP: 85" 和血条框
- 底部："Enemy HP: 60" 和血条框

## 常见问题

### 1. 找不到 idf.py

```bash
# 确保已运行 export.sh
. ~/esp/esp-idf/export.sh
```

### 2. 刷写失败/连接超时

- 检查 USB 线是否支持数据传输
- 按住 BOOT 键再按 RESET 键进入下载模式
- 检查串口权限（Linux）：`sudo chmod 666 /dev/ttyUSB0`

### 3. OLED 不显示

- 检查 I2C 接线（SDA=GPIO21, SCL=GPIO22）
- 检查 OLED 地址（默认 0x3C）
- 运行 `idf.py menuconfig` 检查 I2C 配置

### 4. 编译错误

```bash
# 清理重新编译
idf.py fullclean
idf.py build
```

## 后续开发

修改代码后，只需重新编译刷写：

```bash
idf.py build flash monitor
```

## 参考

- [ESP-IDF 官方文档](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/)
- [SSD1306 数据手册](https://cdn-shop.adafruit.com/datasheets/SSD1306.pdf)
