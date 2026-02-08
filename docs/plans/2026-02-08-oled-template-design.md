# OLED 模板化显示框架设计文档

**日期**: 2026-02-08
**项目**: Aibo Frame - 桌游辅助框架
**硬件**: ESP32 + SSD1306 OLED (128x64, I2C)

---

## 1. 设计目标

实现一个类似视频编辑软件的模板化显示系统：
- 定义画布模板，运行时传入参数渲染内容
- 支持多种动画效果（过渡、数值动画、帧动画）
- 开发时使用 JSON 方便调试，可编译为 C 数组节省内存

---

## 2. 架构概览

```
┌─────────────────────────────────────┐
│  Template Layer (模板层)            │
│  - Canvas 定义（128x64 虚拟画布）    │
│  - Element 元素（文本/图标/图形/帧） │
│  - Animation 动画配置                │
├─────────────────────────────────────┤
│  Render Engine (渲染引擎)           │
│  - 布局计算（位置/对齐）             │
│  - 动画插值器（线性/缓入缓出/弹跳）   │
│  - 帧缓冲区合成                      │
├─────────────────────────────────────┤
│  Display Driver (显示驱动)          │
│  - SSD1306 I2C 输出                 │
│  - 脏矩形优化（仅更新变化区域）       │
└─────────────────────────────────────┘
```

### 核心设计原则
1. **坐标系统一**: 所有元素基于 128x64 坐标系
2. **双缓冲**: 前台显示 + 后台合成，避免闪烁
3. **时间轴动画**: 支持正播/倒播/循环

---

## 3. Canvas 与 Element 设计

### 3.1 Canvas 定义

```c
typedef struct {
    uint8_t width;          // 画布宽度（默认128）
    uint8_t height;         // 画布高度（默认64）
    uint8_t bg_color;       // 背景色（0=黑，1=白）
    uint8_t element_count;  // 元素数量
    canvas_element_t *elements;  // 元素数组
    animation_t *animations;     // 动画数组（可选）
} canvas_t;
```

### 3.2 Element 类型

```c
typedef enum {
    ELEM_TEXT,      // 文本：字体、内容、对齐
    ELEM_ICON,      // 图标：位图数据、大小
    ELEM_SHAPE,     // 图形：线、矩形、圆、进度条
    ELEM_SPRITE     // 精灵：多帧位图（动画帧序列）
} element_type_t;

typedef struct {
    element_type_t type;
    uint8_t x, y;           // 位置（支持负值表示相对定位）
    uint8_t w, h;           // 宽高
    uint8_t layer;          // 图层（0-15，数字大在上层）
    union {
        text_props_t text;
        icon_props_t icon;
        shape_props_t shape;
        sprite_props_t sprite;
    } props;
} canvas_element_t;
```

### 3.3 参数绑定机制

```c
// 模板定义时，文本内容用 %1, %2 标记参数位置
text_props_t title = {
    .font = FONT_16x16,
    .content = "玩家%1",    // %1 会被替换为实际参数
    .align = ALIGN_CENTER,
    .params = {PARAM_INT}   // 期望参数类型：整数
};

// 运行时传入参数渲染
param_t params[] = {PARAM_INT(1)};
canvas_render(&my_canvas, params, 1);
```

---

## 4. 动画系统设计

### 4.1 动画类型

```c
typedef enum {
    ANIM_FADE,          // 淡入淡出（透明度 0→1）
    ANIM_SLIDE,         // 滑动（从某方向移入）
    ANIM_TYPEWRITER,    // 打字机（逐字显示）
    ANIM_COUNT,         // 数字滚动（0→目标值）
    ANIM_BAR,           // 进度条填充
    ANIM_FRAME          // 帧动画（多帧切换）
} anim_type_t;
```

### 4.2 动画定义

```c
typedef struct {
    anim_type_t type;
    uint8_t target_element;  // 作用于哪个元素
    uint16_t duration_ms;    // 持续时间
    uint8_t easing;          // 缓动函数（线性/缓入/缓出/弹跳）
    union {
        fade_props_t fade;       // {start_alpha, end_alpha}
        slide_props_t slide;     // {from_x, from_y}
        count_props_t count;     // {start_val, end_val, suffix}
        frame_props_t frame;     // {frame_count, fps, loop}
    } props;
} animation_t;
```

### 4.3 触发机制

```c
typedef enum {
    TRIGGER_ON_LOAD,    // 画布加载时自动播放
    TRIGGER_ON_EVENT,   // 由事件触发（如RFID刷卡）
    TRIGGER_CHAIN       // 前一动画完成后触发
} trigger_type_t;
```

---

## 5. JSON 模板格式

### 5.1 示例模板

```json
{
    "name": "turn_info",
    "width": 128,
    "height": 64,
    "bg_color": 0,
    "elements": [
        {
            "id": 0,
            "type": "text",
            "x": 64, "y": 10,
            "font": "font_8x16",
            "content": "回合 %1",
            "align": "center",
            "layer": 1
        },
        {
            "id": 1,
            "type": "shape",
            "x": 10, "y": 30,
            "w": 108, "h": 8,
            "shape_type": "rect_fill",
            "layer": 0
        },
        {
            "id": 2,
            "type": "text",
            "x": 64, "y": 50,
            "font": "font_8x16",
            "content": "HP: %2/%3",
            "align": "center",
            "layer": 1
        }
    ],
    "animations": [
        {
            "type": "slide",
            "target": 0,
            "duration_ms": 300,
            "easing": "ease_out",
            "from_x": -64, "from_y": 10
        },
        {
            "type": "count",
            "target": 2,
            "duration_ms": 500,
            "trigger": "after:0",
            "easing": "linear"
        }
    ]
}
```

### 5.2 加载流程

```
JSON 文件 → cJSON 解析 → canvas_t 结构体 → 注册到模板库
```

### 5.3 编译时转换

使用 Python 脚本 `tools/json_to_c.py` 将 JSON 模板转为 C 数组，嵌入固件节省 RAM。

---

## 6. API 设计

### 6.1 核心 API

```c
// ========== 初始化 ==========
esp_err_t display_init(i2c_master_bus_handle_t i2c_bus);
esp_err_t template_manager_init(template_manager_t *mgr, uint8_t max_templates);

// ========== 模板操作 ==========
esp_err_t template_load_json(template_manager_t *mgr,
                              const char *name,
                              const char *json_str);
canvas_t* template_get(template_manager_t *mgr, const char *name);

// ========== 渲染 ==========
esp_err_t canvas_render(canvas_t *canvas, param_t *params, uint8_t param_count);
esp_err_t canvas_render_anim_start(canvas_t *canvas, uint8_t anim_index);
esp_err_t canvas_render_anim_stop(canvas_t *canvas, uint8_t anim_index);

// ========== 动画更新 ==========
esp_err_t display_update(uint32_t tick_ms);  // 在主循环中调用

// ========== 工具函数 ==========
esp_err_t canvas_set_text(canvas_t *canvas, uint8_t elem_id, const char *text);
esp_err_t canvas_set_position(canvas_t *canvas, uint8_t elem_id, int8_t x, int8_t y);
```

### 6.2 使用示例

```c
// 加载模板
template_load_json(mgr, "turn_info", turn_info_json);
canvas_t *canvas = template_get(mgr, "turn_info");

// 渲染（带参数）
param_t params[] = {
    PARAM_INT(3),           // %1 = 回合数
    PARAM_INT(85),          // %2 = 当前HP
    PARAM_INT(100)          // %3 = 最大HP
};
canvas_render(canvas, params, 3);
canvas_render_anim_start(canvas, 0);  // 播放第一个动画

// 主循环
while (1) {
    display_update(xTaskGetTickCount() * portTICK_PERIOD_MS);
    vTaskDelay(pdMS_TO_TICKS(16));  // ~60fps
}
```

---

## 7. 渲染流程

```
canvas_render(canvas, params)
    ├── layout_calc()       // 计算元素最终位置/大小
    ├── anim_update()       // 更新动画状态（基于系统tick）
    ├── element_draw()      // 按图层顺序绘制到帧缓冲
    │   ├── text: 字模查找 → 位图绘制
    │   ├── icon: 直接位图blit
    │   ├── shape: 几何绘制（线/矩形/圆）
    │   └── sprite: 选取当前帧 → 位图blit
    └── display_flush()     // 脏矩形检测 → I2C发送
```

---

## 8. 文件结构

```
display/
├── display.h/.c           # 核心 API 和渲染引擎
├── canvas.h/.c            # Canvas 和 Element 定义
├── animation.h/.c         # 动画系统和插值器
├── element/
│   ├── text.c             # 文本渲染（字模查找）
│   ├── icon.c             # 位图图标
│   ├── shape.c            # 几何图形（线/矩形/圆）
│   └── sprite.c           # 帧动画精灵
├── template.c             # JSON 解析和模板管理
└── font/                  # 字模数据
```

---

## 9. 实现优先级

| 优先级 | 模块 | 说明 |
|--------|------|------|
| P0 | display_init, canvas_render | 基础显示功能 |
| P0 | ELEM_TEXT | 文本显示（最常用）|
| P1 | ANIM_FADE, ANIM_SLIDE | 基础过渡动画 |
| P1 | template_load_json | JSON 模板加载 |
| P2 | ELEM_SHAPE | 进度条等图形 |
| P2 | ANIM_COUNT, ANIM_TYPEWRITER | 数值/文本动画 |
| P3 | ELEM_ICON, ELEM_SPRITE | 图标和帧动画 |
| P3 | ANIM_FRAME | 帧序列动画 |

---

## 10. 技术约束

- **内存**: ESP32 RAM 有限，使用脏矩形减少显存占用
- **刷新率**: OLED I2C 带宽限制，目标 30fps 稳定
- **字模**: 预生成字模数组，避免运行时字体渲染开销

---

*设计完成，待进入实现阶段*
