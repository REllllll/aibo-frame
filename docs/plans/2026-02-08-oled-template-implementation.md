# OLED 模板化显示框架实现计划

> **For Claude:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task.

**Goal:** 创建 board_game_helper ESP-IDF 项目，实现完整的 OLED 模板化显示框架，支持 Canvas、Element、Animation 和 JSON 模板加载。

**Architecture:** 分层架构 - Template Layer（模板定义）→ Render Engine（渲染引擎）→ Display Driver（SSD1306 驱动）。使用双缓冲避免闪烁，脏矩形优化减少 I2C 传输。

**Tech Stack:** ESP-IDF 5.0+, C, cJSON, SSD1306 I2C, FreeRTOS

**参考文档:** `docs/plans/2026-02-08-oled-template-design.md`

---

## 前置准备

### Task 0: 创建 Git 工作区

**说明:** 使用 superpowers:using-git-worktrees 创建独立开发分支

**执行:**
```bash
# 在仓库根目录执行
# 使用 git worktree 创建 board_game_helper 分支
```

**完成后:** 确认工作区路径，后续所有操作在此目录进行

---

## Phase 1: 项目初始化与基础驱动

### Task 1: 创建 ESP-IDF 项目结构

**Files:**
- Create: `board_game_helper/CMakeLists.txt`
- Create: `board_game_helper/main/CMakeLists.txt`
- Create: `board_game_helper/sdkconfig.defaults`

**Step 1: 创建主 CMakeLists.txt**

```cmake
cmake_minimum_required(VERSION 3.16)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(board_game_helper)
```

**Step 2: 创建 main/CMakeLists.txt**

```cmake
idf_component_register(
    SRCS "main.c"
         "display/display.c"
         "display/canvas.c"
         "display/animation.c"
         "display/template.c"
         "display/element/text.c"
         "display/element/shape.c"
    INCLUDE_DIRS "."
                 "display"
    REQUIRES driver esp_lcd nvs_flash json
)
```

**Step 3: 创建 sdkconfig.defaults**

```
# I2C Configuration
CONFIG_I2C_MASTER_SDA_IO=21
CONFIG_I2C_MASTER_SCL_IO=22

# SSD1306 OLED
CONFIG_LCD_PANEL_SSD1306=y

# Enable cJSON
CONFIG_JSON=y
```

**Step 4: 验证项目结构**

Run:
```bash
cd board_game_helper
idf.py set-target esp32
```

Expected: 成功设置目标，生成 build/ 目录

**Step 5: Commit**

```bash
git add board_game_helper/
git commit -m "chore: initialize ESP-IDF project structure"
```

---

### Task 2: 移植基础 OLED 驱动

**Files:**
- Create: `board_game_helper/display/display.h`
- Create: `board_game_helper/display/display.c`
- Modify: `board_game_helper/main/main.c`

**Step 1: 创建 display.h 头文件**

```c
#ifndef DISPLAY_H
#define DISPLAY_H

#include "esp_err.h"
#include "driver/i2c_master.h"

/* OLED 配置 */
#define LCD_H_RES            128
#define LCD_V_RES            64
#define LCD_PIXEL_CLOCK_HZ   (400 * 1000)
#define LCD_PIN_SDA          21
#define LCD_PIN_SCL          22
#define LCD_PIN_RST          -1
#define LCD_I2C_ADDR         0x3C
#define LCD_CMD_BITS         8
#define FB_SIZE              (LCD_H_RES * LCD_V_RES / 8)

/**
 * @brief 初始化 OLED 显示
 * @param i2c_bus I2C 总线句柄（可为 NULL，内部创建）
 * @return ESP_OK on success
 */
esp_err_t display_init(i2c_master_bus_handle_t i2c_bus);

/**
 * @brief 清屏
 */
esp_err_t display_clear(void);

/**
 * @brief 刷新整个屏幕
 * @param bitmap 位图数据（128x64，1bit per pixel）
 */
esp_err_t display_flush(const uint8_t *bitmap);

/**
 * @brief 获取帧缓冲区（用于绘制）
 * @return 指向内部帧缓冲区的指针
 */
uint8_t* display_get_framebuffer(void);

#endif /* DISPLAY_H */
```

**Step 2: 创建 display.c 实现**

```c
#include "display.h"
#include <string.h>
#include "esp_log.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"

static const char *TAG = "display";

static esp_lcd_panel_handle_t s_panel = NULL;
static i2c_master_bus_handle_t s_i2c_bus = NULL;
static bool s_i2c_owner = false;

// 双缓冲：后台缓冲区用于绘制
static uint8_t s_framebuffer[FB_SIZE];

esp_err_t display_init(i2c_master_bus_handle_t i2c_bus)
{
    ESP_LOGI(TAG, "Initializing OLED display (128x64)");

    // I2C 总线初始化
    if (i2c_bus == NULL) {
        i2c_master_bus_config_t bus_cfg = {
            .clk_source = I2C_CLK_SRC_DEFAULT,
            .glitch_ignore_cnt = 7,
            .i2c_port = 0,
            .sda_io_num = LCD_PIN_SDA,
            .scl_io_num = LCD_PIN_SCL,
            .flags.enable_internal_pullup = true,
        };
        ESP_ERROR_CHECK(i2c_new_master_bus(&bus_cfg, &s_i2c_bus));
        s_i2c_owner = true;
    } else {
        s_i2c_bus = i2c_bus;
        s_i2c_owner = false;
    }

    // Panel IO 配置
    esp_lcd_panel_io_handle_t io_handle = NULL;
    esp_lcd_panel_io_i2c_config_t io_cfg = {
        .dev_addr = LCD_I2C_ADDR,
        .scl_speed_hz = LCD_PIXEL_CLOCK_HZ,
        .control_phase_bytes = 1,
        .lcd_cmd_bits = LCD_CMD_BITS,
        .lcd_param_bits = LCD_CMD_BITS,
        .dc_bit_offset = 6,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_i2c(s_i2c_bus, &io_cfg, &io_handle));

    // SSD1306 面板初始化
    esp_lcd_panel_dev_config_t panel_cfg = {
        .bits_per_pixel = 1,
        .reset_gpio_num = LCD_PIN_RST,
    };
    esp_lcd_panel_ssd1306_config_t ssd1306_cfg = {
        .height = LCD_V_RES,
    };
    panel_cfg.vendor_config = &ssd1306_cfg;
    ESP_ERROR_CHECK(esp_lcd_new_panel_ssd1306(io_handle, &panel_cfg, &s_panel));

    ESP_ERROR_CHECK(esp_lcd_panel_reset(s_panel));
    ESP_ERROR_CHECK(esp_lcd_panel_init(s_panel));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(s_panel, true));

    // 初始化帧缓冲区
    memset(s_framebuffer, 0x00, FB_SIZE);

    // 清屏
    display_clear();

    ESP_LOGI(TAG, "OLED display initialized successfully");
    return ESP_OK;
}

esp_err_t display_clear(void)
{
    memset(s_framebuffer, 0x00, FB_SIZE);
    return display_flush(s_framebuffer);
}

esp_err_t display_flush(const uint8_t *bitmap)
{
    if (s_panel == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    // SSD1306 使用页寻址，每页 8 行
    for (int page = 0; page < 8; page++) {
        ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(
            s_panel, 0, page * 8, LCD_H_RES, page * 8 + 8,
            &bitmap[page * LCD_H_RES]
        ));
    }
    return ESP_OK;
}

uint8_t* display_get_framebuffer(void)
{
    return s_framebuffer;
}
```

**Step 3: 创建 main.c 测试基础驱动**

```c
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "display.h"

static const char *TAG = "main";

void app_main(void)
{
    ESP_LOGI(TAG, "Board Game Helper starting...");

    // 初始化显示
    ESP_ERROR_CHECK(display_init(NULL));

    // 测试：绘制一个像素点
    uint8_t *fb = display_get_framebuffer();
    fb[0] = 0xFF;  // 第一行全亮
    fb[128] = 0xFF; // 第二行全亮
    display_flush(fb);

    ESP_LOGI(TAG, "Display test pattern shown");

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
```

**Step 4: 编译测试**

Run:
```bash
cd board_game_helper
idf.py build
```

Expected: 编译成功，无错误

**Step 5: Commit**

```bash
git add board_game_helper/display/
git add board_game_helper/main/main.c
git commit -m "feat: add basic OLED driver with framebuffer"
```

---

## Phase 2: Canvas 与 Element 核心

### Task 3: 定义 Canvas 和 Element 数据结构

**Files:**
- Create: `board_game_helper/display/canvas.h`
- Create: `board_game_helper/display/canvas.c`

**Step 1: 创建 canvas.h**

```c
#ifndef CANVAS_H
#define CANVAS_H

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

#define CANVAS_MAX_ELEMENTS  16
#define CANVAS_MAX_ANIMATIONS 8

/* 对齐方式 */
typedef enum {
    ALIGN_LEFT = 0,
    ALIGN_CENTER,
    ALIGN_RIGHT
} align_t;

/* 元素类型 */
typedef enum {
    ELEM_TEXT = 0,
    ELEM_SHAPE,
    ELEM_ICON,
    ELEM_SPRITE
} element_type_t;

/* 图形类型 */
typedef enum {
    SHAPE_RECT = 0,
    SHAPE_RECT_FILL,
    SHAPE_LINE,
    SHAPE_CIRCLE,
    SHAPE_CIRCLE_FILL
} shape_type_t;

/* 参数类型 */
typedef enum {
    PARAM_TYPE_NONE = 0,
    PARAM_TYPE_INT,
    PARAM_TYPE_STRING
} param_type_t;

/* 参数值 */
typedef struct {
    param_type_t type;
    union {
        int32_t int_val;
        const char *str_val;
    };
} param_t;

/* 参数快捷宏 */
#define PARAM_INT(v) ((param_t){.type = PARAM_TYPE_INT, .int_val = (v)})
#define PARAM_STR(s) ((param_t){.type = PARAM_TYPE_STRING, .str_val = (s)})

/* 文本元素属性 */
typedef struct {
    const char *content;        // 内容，可包含 %1 %2 占位符
    const uint8_t *font;        // 字模数据指针
    uint8_t font_width;         // 字体宽度
    uint8_t font_height;        // 字体高度
    align_t align;              // 对齐方式
} text_props_t;

/* 图形元素属性 */
typedef struct {
    shape_type_t shape_type;
    uint8_t color;              // 0=黑，1=白
} shape_props_t;

/* 图标元素属性 */
typedef struct {
    const uint8_t *bitmap;      // 位图数据
    uint8_t width;
    uint8_t height;
} icon_props_t;

/* 精灵元素属性（帧动画） */
typedef struct {
    const uint8_t **frames;     // 帧数组
    uint8_t frame_count;        // 总帧数
    uint8_t width;
    uint8_t height;
} sprite_props_t;

/* 元素定义 */
typedef struct {
    uint8_t id;                 // 元素 ID
    element_type_t type;        // 类型
    int16_t x, y;               // 位置（支持负值表示相对定位）
    uint8_t w, h;               // 宽高
    uint8_t layer;              // 图层（0-15，数字大在上层）
    bool visible;               // 是否可见
    uint8_t opacity;            // 透明度（0-255）

    union {
        text_props_t text;
        shape_props_t shape;
        icon_props_t icon;
        sprite_props_t sprite;
    } props;

    // 运行时状态
    char rendered_text[64];     // 渲染后的文本（占位符替换后）
} element_t;

/* 画布定义 */
typedef struct {
    uint8_t width;              // 画布宽度
    uint8_t height;             // 画布高度
    uint8_t bg_color;           // 背景色
    uint8_t element_count;      // 元素数量
    element_t elements[CANVAS_MAX_ELEMENTS];  // 元素数组
    uint8_t anim_count;         // 动画数量
    struct animation_s *animations;  // 动画数组（前向声明）
} canvas_t;

/**
 * @brief 初始化画布
 */
esp_err_t canvas_init(canvas_t *canvas, uint8_t width, uint8_t height);

/**
 * @brief 添加文本元素
 */
element_t* canvas_add_text(canvas_t *canvas, int16_t x, int16_t y,
                           const char *content, const uint8_t *font);

/**
 * @brief 添加图形元素
 */
element_t* canvas_add_shape(canvas_t *canvas, int16_t x, int16_t y,
                            uint8_t w, uint8_t h, shape_type_t type);

/**
 * @brief 替换元素文本中的占位符
 */
esp_err_t canvas_bind_params(canvas_t *canvas, const param_t *params,
                              uint8_t param_count);

/**
 * @brief 获取元素指针
 */
element_t* canvas_get_element(canvas_t *canvas, uint8_t id);

#endif /* CANVAS_H */
```

**Step 2: 创建 canvas.c 基础实现**

```c
#include "canvas.h"
#include <string.h>
#include <stdio.h>
#include "esp_log.h"

static const char *TAG = "canvas";

esp_err_t canvas_init(canvas_t *canvas, uint8_t width, uint8_t height)
{
    if (canvas == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    memset(canvas, 0, sizeof(canvas_t));
    canvas->width = width;
    canvas->height = height;
    canvas->bg_color = 0;
    canvas->element_count = 0;
    canvas->anim_count = 0;
    canvas->animations = NULL;

    return ESP_OK;
}

element_t* canvas_add_text(canvas_t *canvas, int16_t x, int16_t y,
                           const char *content, const uint8_t *font)
{
    if (canvas == NULL || content == NULL || canvas->element_count >= CANVAS_MAX_ELEMENTS) {
        return NULL;
    }

    element_t *elem = &canvas->elements[canvas->element_count];
    elem->id = canvas->element_count;
    elem->type = ELEM_TEXT;
    elem->x = x;
    elem->y = y;
    elem->w = 0;  // 根据文本计算
    elem->h = 16; // 默认字体高度
    elem->layer = 0;
    elem->visible = true;
    elem->opacity = 255;

    elem->props.text.content = content;
    elem->props.text.font = font;
    elem->props.text.font_width = 8;
    elem->props.text.font_height = 16;
    elem->props.text.align = ALIGN_LEFT;

    memset(elem->rendered_text, 0, sizeof(elem->rendered_text));
    strncpy(elem->rendered_text, content, sizeof(elem->rendered_text) - 1);

    canvas->element_count++;
    return elem;
}

element_t* canvas_add_shape(canvas_t *canvas, int16_t x, int16_t y,
                            uint8_t w, uint8_t h, shape_type_t type)
{
    if (canvas == NULL || canvas->element_count >= CANVAS_MAX_ELEMENTS) {
        return NULL;
    }

    element_t *elem = &canvas->elements[canvas->element_count];
    elem->id = canvas->element_count;
    elem->type = ELEM_SHAPE;
    elem->x = x;
    elem->y = y;
    elem->w = w;
    elem->h = h;
    elem->layer = 0;
    elem->visible = true;
    elem->opacity = 255;

    elem->props.shape.shape_type = type;
    elem->props.shape.color = 1;

    canvas->element_count++;
    return elem;
}

/**
 * @brief 替换字符串中的 %n 占位符
 */
static void replace_placeholders(const char *input, char *output, size_t out_len,
                                  const param_t *params, uint8_t param_count)
{
    size_t out_pos = 0;
    const char *p = input;

    while (*p && out_pos < out_len - 1) {
        if (*p == '%' && *(p + 1) >= '1' && *(p + 1) <= '9') {
            int idx = *(p + 1) - '1';  // %1 -> index 0
            if (idx < param_count) {
                const param_t *param = &params[idx];
                char buf[32];
                int len = 0;

                if (param->type == PARAM_TYPE_INT) {
                    len = snprintf(buf, sizeof(buf), "%d", param->int_val);
                } else if (param->type == PARAM_TYPE_STRING && param->str_val) {
                    len = snprintf(buf, sizeof(buf), "%s", param->str_val);
                }

                if (len > 0 && out_pos + len < out_len - 1) {
                    memcpy(output + out_pos, buf, len);
                    out_pos += len;
                }
                p += 2;
                continue;
            }
        }
        output[out_pos++] = *p++;
    }
    output[out_pos] = '\0';
}

esp_err_t canvas_bind_params(canvas_t *canvas, const param_t *params,
                              uint8_t param_count)
{
    if (canvas == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    for (int i = 0; i < canvas->element_count; i++) {
        element_t *elem = &canvas->elements[i];
        if (elem->type == ELEM_TEXT && elem->props.text.content) {
            replace_placeholders(elem->props.text.content,
                                  elem->rendered_text,
                                  sizeof(elem->rendered_text),
                                  params, param_count);
            ESP_LOGD(TAG, "Element %d text: '%s' -> '%s'",
                     elem->id, elem->props.text.content, elem->rendered_text);
        }
    }

    return ESP_OK;
}

element_t* canvas_get_element(canvas_t *canvas, uint8_t id)
{
    if (canvas == NULL || id >= canvas->element_count) {
        return NULL;
    }
    return &canvas->elements[id];
}
```

**Step 3: Commit**

```bash
git add board_game_helper/display/canvas.h
git add board_game_helper/display/canvas.c
git commit -m "feat: add canvas and element data structures"
```

---

### Task 4: 实现基础渲染引擎

**Files:**
- Modify: `board_game_helper/display/display.h`
- Modify: `board_game_helper/display/display.c`
- Create: `board_game_helper/display/font/font_8x16.h`

**Step 1: 添加渲染 API 到 display.h**

在 display.h 末尾添加：

```c
#include "canvas.h"

/**
 * @brief 渲染画布到帧缓冲区
 * @param canvas 画布
 * @return ESP_OK on success
 */
esp_err_t display_render_canvas(canvas_t *canvas);

/**
 * @brief 在指定位置绘制像素
 */
void display_draw_pixel(int16_t x, int16_t y, uint8_t color);

/**
 * @brief 绘制填充矩形
 */
void display_draw_rect_fill(int16_t x, int16_t y, uint8_t w, uint8_t h, uint8_t color);

/**
 * @brief 绘制文本（使用内置字体）
 */
void display_draw_text(int16_t x, int16_t y, const char *text, align_t align);
```

**Step 2: 创建基础字体数据 font_8x16.h**

```c
#ifndef FONT_8X16_H
#define FONT_8X16_H

#include <stdint.h>

/* ASCII 32-127, 每个字符 16 字节（8x16） */
extern const uint8_t font_8x16[96][16];

/* 常用汉字字模（可选，先放几个示例） */
extern const uint8_t font_chinese_16x16[][32];

#endif /* FONT_8X16_H */
```

**Step 3: 实现渲染函数到 display.c**

在 display.c 末尾添加：

```c
#include "canvas.h"
#include "font/font_8x16.h"
#include <string.h>

// 绘制像素
void display_draw_pixel(int16_t x, int16_t y, uint8_t color)
{
    if (x < 0 || x >= LCD_H_RES || y < 0 || y >= LCD_V_RES) {
        return;
    }

    uint16_t idx = x + (y / 8) * LCD_H_RES;
    uint8_t bit = y % 8;

    if (color) {
        s_framebuffer[idx] |= (1 << bit);
    } else {
        s_framebuffer[idx] &= ~(1 << bit);
    }
}

// 绘制填充矩形
void display_draw_rect_fill(int16_t x, int16_t y, uint8_t w, uint8_t h, uint8_t color)
{
    for (int16_t dy = 0; dy < h; dy++) {
        for (int16_t dx = 0; dx < w; dx++) {
            display_draw_pixel(x + dx, y + dy, color);
        }
    }
}

// 绘制字符（8x16）
static void draw_char(int16_t x, int16_t y, char c)
{
    if (c < 32 || c > 127) return;

    const uint8_t *char_data = font_8x16[c - 32];

    for (uint8_t row = 0; row < 16; row++) {
        uint8_t row_data = char_data[row];
        for (uint8_t col = 0; col < 8; col++) {
            if (row_data & (0x80 >> col)) {
                display_draw_pixel(x + col, y + row, 1);
            }
        }
    }
}

// 绘制文本
void display_draw_text(int16_t x, int16_t y, const char *text, align_t align)
{
    if (text == NULL) return;

    int16_t len = strlen(text);
    int16_t width = len * 8;  // 8 pixels per char

    // 根据对齐调整起始位置
    int16_t start_x = x;
    if (align == ALIGN_CENTER) {
        start_x = x - width / 2;
    } else if (align == ALIGN_RIGHT) {
        start_x = x - width;
    }

    for (int16_t i = 0; i < len; i++) {
        draw_char(start_x + i * 8, y, text[i]);
    }
}

// 渲染画布
esp_err_t display_render_canvas(canvas_t *canvas)
{
    if (canvas == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    // 清屏（填充背景色）
    uint8_t bg = canvas->bg_color ? 0xFF : 0x00;
    memset(s_framebuffer, bg, FB_SIZE);

    // 按图层排序绘制（简单实现：按 layer 字段排序后绘制）
    // TODO: 如果元素较多，需要预排序
    for (uint8_t layer = 0; layer < 16; layer++) {
        for (uint8_t i = 0; i < canvas->element_count; i++) {
            element_t *elem = &canvas->elements[i];
            if (!elem->visible || elem->layer != layer) continue;

            switch (elem->type) {
                case ELEM_TEXT: {
                    const char *text = elem->rendered_text[0] ?
                                       elem->rendered_text :
                                       elem->props.text.content;
                    if (text) {
                        display_draw_text(elem->x, elem->y, text,
                                          elem->props.text.align);
                    }
                    break;
                }

                case ELEM_SHAPE: {
                    uint8_t color = elem->props.shape.color;
                    switch (elem->props.shape.shape_type) {
                        case SHAPE_RECT_FILL:
                            display_draw_rect_fill(elem->x, elem->y,
                                                    elem->w, elem->h, color);
                            break;
                        case SHAPE_RECT:
                            // TODO: 空心矩形
                            break;
                        default:
                            break;
                    }
                    break;
                }

                case ELEM_ICON:
                case ELEM_SPRITE:
                    // TODO: 实现图标和精灵渲染
                    break;
            }
        }
    }

    // 刷新到屏幕
    return display_flush(s_framebuffer);
}
```

**Step 4: 创建字体数据文件 font_8x16.c**

创建 `board_game_helper/display/font/font_8x16.c`，包含 ASCII 32-127 的 8x16 字模数据。

由于字模数据较长，这里只列出结构：

```c
#include "font_8x16.h"

const uint8_t font_8x16[96][16] = {
    // Space (0x20)
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
    // ! (0x21)
    {0x00, 0x00, 0x00, 0x18, 0x18, 0x18, 0x18, 0x18,
     0x18, 0x00, 0x00, 0x18, 0x18, 0x00, 0x00, 0x00},
    // ... 更多字符
};
```

**注意**: 完整字模数据可以从现有项目复制或使用字模生成工具。

**Step 5: 更新 main/CMakeLists.txt**

添加字体源文件：

```cmake
idf_component_register(
    SRCS "main.c"
         "display/display.c"
         "display/canvas.c"
         "display/animation.c"
         "display/template.c"
         "display/element/text.c"
         "display/element/shape.c"
         "display/font/font_8x16.c"
    INCLUDE_DIRS "."
                 "display"
    REQUIRES driver esp_lcd nvs_flash json
)
```

**Step 6: 测试渲染**

修改 main.c 测试画布渲染：

```c
#include "canvas.h"

void app_main(void)
{
    ESP_LOGI(TAG, "Board Game Helper starting...");

    ESP_ERROR_CHECK(display_init(NULL));

    // 创建画布
    canvas_t canvas;
    canvas_init(&canvas, 128, 64);

    // 添加背景条
    canvas_add_shape(&canvas, 0, 20, 128, 20, SHAPE_RECT_FILL);

    // 添加文本
    element_t *text = canvas_add_text(&canvas, 64, 24, "Turn %1", NULL);
    text->props.text.align = ALIGN_CENTER;

    // 绑定参数并渲染
    param_t params[] = {PARAM_INT(5)};
    canvas_bind_params(&canvas, params, 1);
    display_render_canvas(&canvas);

    ESP_LOGI(TAG, "Canvas rendered");

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
```

**Step 7: 编译测试**

Run:
```bash
idf.py build
```

Expected: 编译成功

**Step 8: Commit**

```bash
git add board_game_helper/display/font/
git add board_game_helper/display/display.c
git add board_game_helper/display/display.h
git add board_game_helper/main/main.c
git commit -m "feat: add basic rendering engine with text and shape support"
```

---

## Phase 3: 动画系统

### Task 5: 实现动画核心

**Files:**
- Create: `board_game_helper/display/animation.h`
- Create: `board_game_helper/display/animation.c`

**Step 1: 创建 animation.h**

```c
#ifndef ANIMATION_H
#define ANIMATION_H

#include <stdint.h>
#include <stdbool.h>
#include "canvas.h"

/* 动画类型 */
typedef enum {
    ANIM_FADE = 0,      // 淡入淡出
    ANIM_SLIDE,         // 滑动
    ANIM_TYPEWRITER,    // 打字机
    ANIM_COUNT,         // 数字滚动
    ANIM_BAR,           // 进度条
    ANIM_FRAME          // 帧动画
} anim_type_t;

/* 缓动函数类型 */
typedef enum {
    EASING_LINEAR = 0,
    EASING_EASE_IN,
    EASING_EASE_OUT,
    EASING_EASE_IN_OUT,
    EASING_BOUNCE
} easing_t;

/* 触发方式 */
typedef enum {
    TRIGGER_ON_LOAD = 0,    // 加载时自动播放
    TRIGGER_ON_EVENT,       // 事件触发
    TRIGGER_CHAIN           // 链式触发（前一动画完成）
} trigger_t;

/* 动画定义 */
typedef struct animation_s {
    uint8_t id;                 // 动画 ID
    anim_type_t type;           // 类型
    uint8_t target_element;     // 目标元素 ID
    uint16_t duration_ms;       // 持续时间
    easing_t easing;            // 缓动函数
    trigger_t trigger;          // 触发方式
    int8_t chain_prev;          // 链式触发的前一个动画 ID（-1 表示无）

    // 类型特定参数
    union {
        struct { int16_t from_x, from_y; } slide;  // 滑动起始位置
        struct { uint8_t start_alpha, end_alpha; } fade;
        struct { int32_t start_val, end_val; } count;
        struct { uint8_t fps; bool loop; } frame;
    } params;
} animation_t;

/* 动画运行时状态 */
typedef struct {
    animation_t *anim;      // 指向动画定义
    uint32_t start_tick;    // 开始时间戳
    bool is_playing;        // 是否播放中
    bool is_reverse;        // 是否倒放
    void *state;            // 类型特定状态
} anim_runtime_t;

/**
 * @brief 初始化动画系统
 */
esp_err_t animation_init(void);

/**
 * @brief 向画布添加动画
 */
esp_err_t canvas_add_animation(canvas_t *canvas, animation_t *anim);

/**
 * @brief 播放动画
 */
esp_err_t animation_play(canvas_t *canvas, uint8_t anim_id, uint32_t tick_ms);

/**
 * @brief 停止动画
 */
esp_err_t animation_stop(canvas_t *canvas, uint8_t anim_id);

/**
 * @brief 更新所有动画状态（在主循环中调用）
 */
esp_err_t animation_update(canvas_t *canvas, uint32_t tick_ms);

/**
 * @brief 计算缓动值
 * @param t 输入 0.0-1.0
 * @param easing 缓动类型
 * @return 输出 0.0-1.0
 */
float easing_calc(float t, easing_t easing);

#endif /* ANIMATION_H */
```

**Step 2: 创建 animation.c 实现**

```c
#include "animation.h"
#include <math.h>
#include "esp_log.h"

static const char *TAG = "animation";

// 最大同时运行的动画数
#define MAX_RUNTIME_ANIMS 8

static anim_runtime_t s_runtime_pool[MAX_RUNTIME_ANIMS];

esp_err_t animation_init(void)
{
    memset(s_runtime_pool, 0, sizeof(s_runtime_pool));
    return ESP_OK;
}

float easing_calc(float t, easing_t easing)
{
    switch (easing) {
        case EASING_LINEAR:
            return t;

        case EASING_EASE_IN:
            return t * t;

        case EASING_EASE_OUT:
            return 1 - (1 - t) * (1 - t);

        case EASING_EASE_IN_OUT:
            if (t < 0.5f) {
                return 2 * t * t;
            } else {
                return 1 - powf(-2 * t + 2, 2) / 2;
            }

        case EASING_BOUNCE:
            // 简化版弹跳效果
            if (t < 0.5f) {
                return 2 * t * t;
            } else {
                float nt = 2 * t - 1;
                return 1 - powf(1 - nt, 2) * 0.5f;
            }

        default:
            return t;
    }
}

static anim_runtime_t* alloc_runtime(void)
{
    for (int i = 0; i < MAX_RUNTIME_ANIMS; i++) {
        if (!s_runtime_pool[i].is_playing) {
            return &s_runtime_pool[i];
        }
    }
    return NULL;
}

static void free_runtime(anim_runtime_t *rt)
{
    if (rt) {
        rt->is_playing = false;
        if (rt->state) {
            free(rt->state);
            rt->state = NULL;
        }
    }
}

esp_err_t animation_play(canvas_t *canvas, uint8_t anim_id, uint32_t tick_ms)
{
    if (canvas == NULL || anim_id >= canvas->anim_count) {
        return ESP_ERR_INVALID_ARG;
    }

    animation_t *anim = &canvas->animations[anim_id];
    anim_runtime_t *rt = alloc_runtime();

    if (rt == NULL) {
        ESP_LOGW(TAG, "No free animation runtime slot");
        return ESP_ERR_NO_MEM;
    }

    rt->anim = anim;
    rt->start_tick = tick_ms;
    rt->is_playing = true;
    rt->is_reverse = false;
    rt->state = NULL;

    // 初始化类型特定状态
    element_t *elem = canvas_get_element(canvas, anim->target_element);
    if (elem) {
        switch (anim->type) {
            case ANIM_SLIDE:
                // 保存原始位置在 state 中
                // TODO: 分配 state 结构
                break;

            case ANIM_TYPEWRITER:
                // 保存原始文本
                break;

            default:
                break;
        }
    }

    ESP_LOGI(TAG, "Animation %d started (type=%d, duration=%dms)",
             anim_id, anim->type, anim->duration_ms);

    return ESP_OK;
}

esp_err_t animation_stop(canvas_t *canvas, uint8_t anim_id)
{
    for (int i = 0; i < MAX_RUNTIME_ANIMS; i++) {
        if (s_runtime_pool[i].is_playing &&
            s_runtime_pool[i].anim &&
            s_runtime_pool[i].anim->id == anim_id) {
            free_runtime(&s_runtime_pool[i]);
            ESP_LOGI(TAG, "Animation %d stopped", anim_id);
            return ESP_OK;
        }
    }
    return ESP_ERR_NOT_FOUND;
}

esp_err_t animation_update(canvas_t *canvas, uint32_t tick_ms)
{
    if (canvas == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    for (int i = 0; i < MAX_RUNTIME_ANIMS; i++) {
        anim_runtime_t *rt = &s_runtime_pool[i];
        if (!rt->is_playing || rt->anim == NULL) continue;

        animation_t *anim = rt->anim;
        element_t *elem = canvas_get_element(canvas, anim->target_element);

        if (elem == NULL) {
            free_runtime(rt);
            continue;
        }

        // 计算进度
        uint32_t elapsed = tick_ms - rt->start_tick;
        float progress = (float)elapsed / anim->duration_ms;

        if (progress >= 1.0f) {
            progress = 1.0f;
            rt->is_playing = false;

            // 触发链式动画
            for (uint8_t j = 0; j < canvas->anim_count; j++) {
                if (canvas->animations[j].chain_prev == anim->id) {
                    animation_play(canvas, j, tick_ms);
                }
            }
        }

        // 应用缓动
        float eased = easing_calc(progress, anim->easing);

        // 根据动画类型更新元素
        switch (anim->type) {
            case ANIM_FADE:
                elem->opacity = (uint8_t)(eased * 255);
                break;

            case ANIM_SLIDE: {
                float cur_x = anim->params.slide.from_x +
                              (elem->x - anim->params.slide.from_x) * eased;
                float cur_y = anim->params.slide.from_y +
                              (elem->y - anim->params.slide.from_y) * eased;
                // 使用临时位置渲染（需要修改渲染逻辑支持）
                break;
            }

            case ANIM_COUNT: {
                int32_t val = anim->params.count.start_val +
                              (int32_t)((anim->params.count.end_val -
                                         anim->params.count.start_val) * eased);
                // 更新元素绑定的数值参数
                break;
            }

            default:
                break;
        }
    }

    return ESP_OK;
}

esp_err_t canvas_add_animation(canvas_t *canvas, animation_t *anim)
{
    if (canvas == NULL || anim == NULL || canvas->anim_count >= CANVAS_MAX_ANIMATIONS) {
        return ESP_ERR_INVALID_ARG;
    }

    if (canvas->animations == NULL) {
        canvas->animations = calloc(CANVAS_MAX_ANIMATIONS, sizeof(animation_t));
        if (canvas->animations == NULL) {
            return ESP_ERR_NO_MEM;
        }
    }

    anim->id = canvas->anim_count;
    memcpy(&canvas->animations[canvas->anim_count], anim, sizeof(animation_t));
    canvas->anim_count++;

    return ESP_OK;
}
```

**Step 3: Commit**

```bash
git add board_game_helper/display/animation.h
git add board_game_helper/display/animation.c
git commit -m "feat: add animation system with easing functions"
```

---

## Phase 4: JSON 模板加载

### Task 6: 实现 JSON 模板解析

**Files:**
- Create: `board_game_helper/display/template.h`
- Create: `board_game_helper/display/template.c`

**Step 1: 创建 template.h**

```c
#ifndef TEMPLATE_H
#define TEMPLATE_H

#include "canvas.h"
#include "animation.h"

/**
 * @brief 从 JSON 字符串加载画布模板
 * @param json_str JSON 字符串
 * @param out_canvas 输出画布（需预先分配内存）
 * @return ESP_OK on success
 */
esp_err_t template_load_json(const char *json_str, canvas_t *out_canvas);

/**
 * @brief 从文件加载模板
 * @param path 文件路径（SPIFFS 或 FAT 文件系统）
 * @param out_canvas 输出画布
 * @return ESP_OK on success
 */
esp_err_t template_load_file(const char *path, canvas_t *out_canvas);

#endif /* TEMPLATE_H */
```

**Step 2: 创建 template.c**

```c
#include "template.h"
#include <string.h>
#include "cJSON.h"
#include "esp_log.h"

static const char *TAG = "template";

static shape_type_t parse_shape_type(const char *str)
{
    if (strcmp(str, "rect") == 0) return SHAPE_RECT;
    if (strcmp(str, "rect_fill") == 0) return SHAPE_RECT_FILL;
    if (strcmp(str, "line") == 0) return SHAPE_LINE;
    if (strcmp(str, "circle") == 0) return SHAPE_CIRCLE;
    if (strcmp(str, "circle_fill") == 0) return SHAPE_CIRCLE_FILL;
    return SHAPE_RECT_FILL;
}

static align_t parse_align(const char *str)
{
    if (strcmp(str, "center") == 0) return ALIGN_CENTER;
    if (strcmp(str, "right") == 0) return ALIGN_RIGHT;
    return ALIGN_LEFT;
}

static anim_type_t parse_anim_type(const char *str)
{
    if (strcmp(str, "fade") == 0) return ANIM_FADE;
    if (strcmp(str, "slide") == 0) return ANIM_SLIDE;
    if (strcmp(str, "typewriter") == 0) return ANIM_TYPEWRITER;
    if (strcmp(str, "count") == 0) return ANIM_COUNT;
    if (strcmp(str, "bar") == 0) return ANIM_BAR;
    if (strcmp(str, "frame") == 0) return ANIM_FRAME;
    return ANIM_FADE;
}

static easing_t parse_easing(const char *str)
{
    if (strcmp(str, "ease_in") == 0) return EASING_EASE_IN;
    if (strcmp(str, "ease_out") == 0) return EASING_EASE_OUT;
    if (strcmp(str, "ease_in_out") == 0) return EASING_EASE_IN_OUT;
    if (strcmp(str, "bounce") == 0) return EASING_BOUNCE;
    return EASING_LINEAR;
}

esp_err_t template_load_json(const char *json_str, canvas_t *out_canvas)
{
    if (json_str == NULL || out_canvas == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    cJSON *root = cJSON_Parse(json_str);
    if (root == NULL) {
        ESP_LOGE(TAG, "JSON parse error");
        return ESP_ERR_INVALID_ARG;
    }

    // 初始化画布
    uint8_t width = 128;
    uint8_t height = 64;

    cJSON *j_width = cJSON_GetObjectItem(root, "width");
    cJSON *j_height = cJSON_GetObjectItem(root, "height");
    if (j_width) width = j_width->valueint;
    if (j_height) height = j_height->valueint;

    canvas_init(out_canvas, width, height);

    cJSON *j_bg = cJSON_GetObjectItem(root, "bg_color");
    if (j_bg) out_canvas->bg_color = j_bg->valueint;

    // 解析元素
    cJSON *elements = cJSON_GetObjectItem(root, "elements");
    if (elements && cJSON_IsArray(elements)) {
        int elem_count = cJSON_GetArraySize(elements);
        for (int i = 0; i < elem_count && i < CANVAS_MAX_ELEMENTS; i++) {
            cJSON *elem = cJSON_GetArrayItem(elements, i);
            if (!elem) continue;

            cJSON *j_type = cJSON_GetObjectItem(elem, "type");
            cJSON *j_x = cJSON_GetObjectItem(elem, "x");
            cJSON *j_y = cJSON_GetObjectItem(elem, "y");

            if (!j_type || !j_x || !j_y) continue;

            const char *type_str = j_type->valuestring;
            int16_t x = j_x->valueint;
            int16_t y = j_y->valueint;

            if (strcmp(type_str, "text") == 0) {
                cJSON *j_content = cJSON_GetObjectItem(elem, "content");
                cJSON *j_align = cJSON_GetObjectItem(elem, "align");

                const char *content = j_content ? j_content->valuestring : "";
                element_t *e = canvas_add_text(out_canvas, x, y, content, NULL);

                if (e && j_align) {
                    e->props.text.align = parse_align(j_align->valuestring);
                }

                cJSON *j_layer = cJSON_GetObjectItem(elem, "layer");
                if (e && j_layer) e->layer = j_layer->valueint;

            } else if (strcmp(type_str, "shape") == 0) {
                cJSON *j_w = cJSON_GetObjectItem(elem, "w");
                cJSON *j_h = cJSON_GetObjectItem(elem, "h");
                cJSON *j_shape = cJSON_GetObjectItem(elem, "shape_type");

                uint8_t w = j_w ? j_w->valueint : 10;
                uint8_t h = j_h ? j_h->valueint : 10;
                shape_type_t shape = j_shape ? parse_shape_type(j_shape->valuestring)
                                              : SHAPE_RECT_FILL;

                element_t *e = canvas_add_shape(out_canvas, x, y, w, h, shape);

                cJSON *j_layer = cJSON_GetObjectItem(elem, "layer");
                if (e && j_layer) e->layer = j_layer->valueint;
            }
        }
    }

    // 解析动画
    cJSON *animations = cJSON_GetObjectItem(root, "animations");
    if (animations && cJSON_IsArray(animations)) {
        int anim_count = cJSON_GetArraySize(animations);
        out_canvas->animations = calloc(anim_count, sizeof(animation_t));

        for (int i = 0; i < anim_count && i < CANVAS_MAX_ANIMATIONS; i++) {
            cJSON *anim = cJSON_GetArrayItem(animations, i);
            if (!anim) continue;

            animation_t a = {0};
            a.id = i;

            cJSON *j_type = cJSON_GetObjectItem(anim, "type");
            cJSON *j_target = cJSON_GetObjectItem(anim, "target");
            cJSON *j_duration = cJSON_GetObjectItem(anim, "duration_ms");
            cJSON *j_easing = cJSON_GetObjectItem(anim, "easing");

            if (j_type) a.type = parse_anim_type(j_type->valuestring);
            if (j_target) a.target_element = j_target->valueint;
            if (j_duration) a.duration_ms = j_duration->valueint;
            if (j_easing) a.easing = parse_easing(j_easing->valuestring);

            // 解析类型特定参数
            if (a.type == ANIM_SLIDE) {
                cJSON *j_from_x = cJSON_GetObjectItem(anim, "from_x");
                cJSON *j_from_y = cJSON_GetObjectItem(anim, "from_y");
                if (j_from_x) a.params.slide.from_x = j_from_x->valueint;
                if (j_from_y) a.params.slide.from_y = j_from_y->valueint;
            }

            // 解析触发方式
            cJSON *j_trigger = cJSON_GetObjectItem(anim, "trigger");
            if (j_trigger) {
                const char *trig = j_trigger->valuestring;
                if (strncmp(trig, "after:", 6) == 0) {
                    a.trigger = TRIGGER_CHAIN;
                    a.chain_prev = atoi(trig + 6);
                }
            }

            memcpy(&out_canvas->animations[i], &a, sizeof(animation_t));
            out_canvas->anim_count++;
        }
    }

    cJSON_Delete(root);

    ESP_LOGI(TAG, "Template loaded: %d elements, %d animations",
             out_canvas->element_count, out_canvas->anim_count);

    return ESP_OK;
}

esp_err_t template_load_file(const char *path, canvas_t *out_canvas)
{
    // TODO: 实现文件系统读取
    return ESP_ERR_NOT_SUPPORTED;
}
```

**Step 3: Commit**

```bash
git add board_game_helper/display/template.h
git add board_game_helper/display/template.c
git commit -m "feat: add JSON template loading with cJSON"
```

---

## Phase 5: 集成测试

### Task 7: 创建完整示例

**Files:**
- Modify: `board_game_helper/main/main.c`

**Step 1: 更新 main.c 为完整示例**

```c
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "display.h"
#include "canvas.h"
#include "animation.h"
#include "template.h"

static const char *TAG = "main";

// 示例 JSON 模板
static const char *turn_info_template = "{\n"
    "    \"name\": \"turn_info\",\n"
    "    \"width\": 128,\n"
    "    \"height\": 64,\n"
    "    \"bg_color\": 0,\n"
    "    \"elements\": [\n"
    "        {\n"
    "            \"type\": \"shape\",\n"
    "            \"x\": 0, \"y\": 0,\n"
    "            \"w\": 128, \"h\": 20,\n"
    "            \"shape_type\": \"rect_fill\",\n"
    "            \"layer\": 0\n"
    "        },\n"
    "        {\n"
    "            \"type\": \"text\",\n"
    "            \"x\": 64, \"y\": 4,\n"
    "            \"content\": \"Turn %1\",\n"
    "            \"align\": \"center\",\n"
    "            \"layer\": 1\n"
    "        },\n"
    "        {\n"
    "            \"type\": \"text\",\n"
    "            \"x\": 64, \"y\": 40,\n"
    "            \"content\": \"HP: %2/%3\",\n"
    "            \"align\": \"center\",\n"
    "            \"layer\": 1\n"
    "        }\n"
    "    ],\n"
    "    \"animations\": [\n"
    "        {\n"
    "            \"type\": \"slide\",\n"
    "            \"target\": 1,\n"
    "            \"duration_ms\": 500,\n"
    "            \"easing\": \"ease_out\",\n"
    "            \"from_x\": -64, \"from_y\": 4\n"
    "        }\n"
    "    ]\n"
    "}";

void app_main(void)
{
    ESP_LOGI(TAG, "Board Game Helper - OLED Template Demo");

    // 初始化显示
    ESP_ERROR_CHECK(display_init(NULL));
    ESP_ERROR_CHECK(animation_init());

    // 从 JSON 加载模板
    canvas_t canvas;
    ESP_ERROR_CHECK(template_load_json(turn_info_template, &canvas));

    ESP_LOGI(TAG, "Template loaded with %d elements", canvas.element_count);

    // 模拟不同回合的数据
    int turn = 1;
    int hp = 100;
    int max_hp = 100;

    while (1) {
        ESP_LOGI(TAG, "Rendering turn %d, HP %d/%d", turn, hp, max_hp);

        // 绑定参数
        param_t params[] = {
            PARAM_INT(turn),
            PARAM_INT(hp),
            PARAM_INT(max_hp)
        };
        canvas_bind_params(&canvas, params, 3);

        // 渲染画布
        ESP_ERROR_CHECK(display_render_canvas(&canvas));

        // 播放动画
        if (canvas.anim_count > 0) {
            animation_play(&canvas, 0, xTaskGetTickCount() * portTICK_PERIOD_MS);
        }

        // 动画更新循环（1秒）
        uint32_t start = xTaskGetTickCount();
        while (xTaskGetTickCount() - start < pdMS_TO_TICKS(1000)) {
            uint32_t tick = xTaskGetTickCount() * portTICK_PERIOD_MS;
            animation_update(&canvas, tick);
            display_render_canvas(&canvas);
            vTaskDelay(pdMS_TO_TICKS(16));  // ~60fps
        }

        // 更新数据
        turn++;
        hp = (hp > 10) ? hp - 15 : 100;

        if (turn > 5) {
            turn = 1;
            hp = 100;
        }
    }
}
```

**Step 2: 编译测试**

Run:
```bash
idf.py build
```

Expected: 编译成功，无警告

**Step 3: Commit**

```bash
git add board_game_helper/main/main.c
git commit -m "feat: add complete demo with JSON template and animation"
```

---

## Phase 6: 完善与优化

### Task 8: 添加完整 ASCII 字体

**Files:**
- Modify: `board_game_helper/display/font/font_8x16.c`

**Step 1: 使用字模工具生成完整 ASCII 字模**

可以从开源项目复制或使用字模生成工具生成 96 个 ASCII 字符（32-127）的 8x16 字模。

**Step 2: Commit**

```bash
git add board_game_helper/display/font/font_8x16.c
git commit -m "feat: add complete 8x16 ASCII font"
```

---

### Task 9: 代码清理与文档

**Files:**
- Create: `board_game_helper/display/README.md`
- Modify: 添加函数注释

**Step 1: 创建 display 模块 README**

```markdown
# OLED Display Template Framework

## 概述
模板化 OLED 显示框架，支持 Canvas、Element、Animation。

## 使用示例

```c
// 1. 初始化
display_init(NULL);
animation_init();

// 2. 加载模板
canvas_t canvas;
template_load_json(json_str, &canvas);

// 3. 绑定参数并渲染
param_t params[] = {PARAM_INT(5), PARAM_STR("Player")};
canvas_bind_params(&canvas, params, 2);
display_render_canvas(&canvas);

// 4. 播放动画
animation_play(&canvas, 0, tick_ms);
```

## API 文档
见各头文件注释。
```

**Step 2: Commit**

```bash
git add board_game_helper/display/README.md
git commit -m "docs: add display module documentation"
```

---

## 完成总结

实现完成后，项目结构：

```
board_game_helper/
├── CMakeLists.txt
├── sdkconfig.defaults
├── main/
│   ├── CMakeLists.txt
│   └── main.c              # 示例程序
└── display/
    ├── README.md
    ├── display.h/.c        # 核心驱动和渲染
    ├── canvas.h/.c         # Canvas 和 Element
    ├── animation.h/.c      # 动画系统
    ├── template.h/.c       # JSON 模板加载
    ├── element/
    │   ├── text.c          # 文本渲染（如需要扩展）
    │   └── shape.c         # 图形渲染（如需要扩展）
    └── font/
        ├── font_8x16.h/.c  # 8x16 ASCII 字体
```

---

## 后续扩展建议

1. **更多元素类型**: 图标、精灵帧动画
2. **更多动画类型**: 旋转、缩放（需要更复杂的渲染）
3. **字体系统**: 支持多种字体大小
4. **文件系统**: 从 SPIFFS 加载模板
5. **工具脚本**: Python 脚本将 JSON 转为 C 数组

---

*计划完成，准备执行*
