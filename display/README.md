# Display Module

Display module for ESP32-based OLED display applications. Provides a complete graphics stack including low-level display driver, canvas-based UI system, animation framework, and JSON template loading.

## Overview

This module provides a layered architecture for display management:

- **Display Driver** (`display.c/h`): Low-level SSD1306 I2C OLED driver (128x64 pixels)
- **Canvas System** (`canvas.c/h`): High-level UI element management with layers
- **Animation System** (`animation.c/h`): Smooth animations with easing functions
- **Template Loader** (`template.c/h`): JSON-based canvas and animation definitions
- **Font Data** (`font/font_8x16.c/h`): 8x16 ASCII bitmap font (characters 32-127)

## Hardware Requirements

- **Display**: SSD1306-based OLED display
- **Resolution**: 128x64 pixels (monochrome)
- **Interface**: I2C
- **Default Pins**: SDA=GPIO21, SCL=GPIO22
- **I2C Address**: 0x3C

## File Structure

```
display/
├── display.c/h          # OLED driver - framebuffer management, pixel operations
├── canvas.c/h           # Canvas system - UI elements, layers, text/shape rendering
├── animation.c/h        # Animation system - easing, transitions, effects
├── template.c/h         # JSON template loader - declarative UI definitions
├── font/
│   ├── font_8x16.c/h    # 8x16 ASCII font data (96 characters)
└── README.md            # This file
```

## API Reference

### Display Driver

```c
// Initialize display
esp_err_t display_init(void *config);

// Clear framebuffer
void display_clear(void);

// Flush framebuffer to display
esp_err_t display_flush(void);

// Draw pixel
bool display_draw_pixel(int x, int y, int color);

// Draw filled rectangle
void display_draw_rect_fill(int x, int y, int w, int h, int color);

// Draw text
int display_draw_text(int x, int y, const char *text, align_t align);

// Render canvas to framebuffer
esp_err_t display_render_canvas(canvas_t *canvas);
```

### Canvas System

```c
// Initialize canvas
void canvas_init(canvas_t *canvas, uint16_t width, uint16_t height, uint32_t bg_color);

// Add text element (returns element ID)
int16_t canvas_add_text(canvas_t *canvas, int16_t x, int16_t y, uint16_t w, uint16_t h,
                        const char *text, const char *font, uint32_t color, align_t align);

// Add shape element
int16_t canvas_add_shape(canvas_t *canvas, int16_t x, int16_t y, uint16_t w, uint16_t h,
                         shape_type_t shape_type, uint32_t color);

// Get element by ID
element_t *canvas_get_element(canvas_t *canvas, uint16_t id);

// Bind parameters to text element
int8_t canvas_bind_params(element_t *element, const param_value_t *params, uint8_t param_count);
```

### Animation System

```c
// Initialize animation manager
void animation_init(anim_manager_t *manager);

// Play animation (returns animation instance ID)
int16_t animation_play(anim_manager_t *manager, const animation_t *anim);

// Stop animation
void animation_stop(anim_manager_t *manager, uint16_t anim_id);

// Update all animations (call in main loop)
void animation_update(anim_manager_t *manager, uint32_t current_time_ms);

// Calculate easing value
float easing_calc(easing_type_t easing, float progress);
```

### Template Loader

```c
// Initialize template
void template_init(template_t *tmpl);

// Load from JSON string
int template_load_json(template_t *tmpl, const char *json_str);

// Load from JSON file
int template_load_file(template_t *tmpl, const char *filepath);

// Get animation from template
animation_t *template_get_animation(template_t *tmpl, uint8_t index);

// Clear template
void template_clear(template_t *tmpl);
```

## Usage Examples

### Basic Display Usage

```c
#include "display/display.h"

void app_main(void)
{
    // Initialize display
    ESP_ERROR_CHECK(display_init(NULL));

    // Clear and draw text
    display_clear();
    display_draw_text(10, 10, "Hello World!", ALIGN_LEFT);
    display_flush();
}
```

### Canvas with Elements

```c
#include "display/canvas.h"
#include "display/display.h"

void show_ui(void)
{
    canvas_t canvas;
    canvas_init(&canvas, 128, 64, 0);  // Black background

    // Add title text
    canvas_add_text(&canvas, 0, 0, 128, 16,
                    "Score: %1", "8x16", 1, ALIGN_CENTER);

    // Add score value with parameter binding
    element_t *score_elem = canvas_get_element(&canvas, 0);
    param_value_t params[] = { PARAM_INT(100) };
    canvas_bind_params(score_elem, params, 1);

    // Add filled rectangle
    canvas_add_shape(&canvas, 10, 30, 108, 20,
                     SHAPE_RECT_FILL, 1);

    // Render to display
    display_clear();
    display_render_canvas(&canvas);
    display_flush();
}
```

### Animation Example

```c
#include "display/animation.h"

anim_manager_t anim_mgr;

void setup_animation(void)
{
    animation_init(&anim_mgr);

    // Create fade-in animation
    animation_t fade = {
        .type = ANIM_FADE,
        .target_element = 0,
        .duration_ms = 500,
        .easing = EASING_EASE_IN_OUT,
        .trigger = TRIGGER_ON_LOAD,
        .params.fade = {
            .start_opacity = 0,
            .end_opacity = 255
        }
    };

    animation_play(&anim_mgr, &fade);
}

void main_loop(void)
{
    uint32_t current_time = esp_timer_get_time() / 1000;
    animation_update(&anim_mgr, current_time);
}
```

### JSON Template Example

```c
#include "display/template.h"

void load_template(void)
{
    template_t tmpl;
    template_init(&tmpl);

    const char *json = "{\n"
        "  \"canvas\": {\n"
        "    \"width\": 128,\n"
        "    \"height\": 64,\n"
        "    \"elements\": [\n"
        "      {\n"
        "        \"type\": \"text\",\n"
        "        \"x\": 10, \"y\": 10,\n"
        "        \"text\": \"Hello\"\n"
        "      }\n"
        "    ]\n"
        "  }\n"
        "}";

    if (template_load_json(&tmpl, json) == 0) {
        display_clear();
        display_render_canvas(&tmpl.canvas);
        display_flush();
    }

    template_clear(&tmpl);
}
```

## Font Information

The 8x16 font includes all ASCII characters from 32 (space) to 127 (DEL):

- **Size**: 8 pixels wide x 16 pixels high
- **Characters**: Space, symbols `!"#$%&'()*+,-./`, digits `0-9`,
  symbols `:;<=>?@`, uppercase `A-Z`, symbols `[\]^_\``, lowercase `a-z`, symbols `{|}~`
- **Storage**: 16 bytes per character (1 byte per row)
- **Format**: MSB = leftmost pixel

## Configuration

Display pins and settings can be modified in `display.h`:

```c
#define LCD_H_RES       128
#define LCD_V_RES       64
#define LCD_PIN_SDA     21
#define LCD_PIN_SCL     22
#define LCD_I2C_ADDR    0x3C
```

## Dependencies

- ESP-IDF framework
- `esp_err.h` for error handling
- `stdint.h`, `stdbool.h` for standard types
