/*
 * display.c - OLED Display Driver Implementation
 * SSD1306 I2C 128x64 Display Driver using esp_lcd
 */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "display.h"
#include "font/font_8x16.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_err.h"
#include "driver/i2c_master.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"

static const char *TAG = "display";

/* OLED Configuration */
#define LCD_PIXEL_CLOCK_HZ   (400 * 1000)
#define LCD_PIN_RST          (-1)
#define LCD_CMD_BITS         8

/* Static framebuffer - double buffering */
static uint8_t s_framebuffer[LCD_FB_SIZE];

/* Display handles */
static i2c_master_bus_handle_t s_i2c_bus = NULL;
static esp_lcd_panel_io_handle_t s_io_handle = NULL;
static esp_lcd_panel_handle_t s_panel = NULL;
static bool s_initialized = false;

esp_err_t display_init(void *config)
{
    (void)config; /* Unused for now */

    if (s_initialized) {
        ESP_LOGW(TAG, "Display already initialized");
        return ESP_OK;
    }

    ESP_LOGI(TAG, "Initializing OLED display (SDA=%d, SCL=%d)", LCD_PIN_SDA, LCD_PIN_SCL);

    /* I2C bus initialization */
    i2c_master_bus_config_t bus_cfg = {
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .i2c_port = 0,
        .sda_io_num = LCD_PIN_SDA,
        .scl_io_num = LCD_PIN_SCL,
        .flags.enable_internal_pullup = true,
    };
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_cfg, &s_i2c_bus));

    /* Panel IO configuration */
    esp_lcd_panel_io_i2c_config_t io_cfg = {
        .dev_addr = LCD_I2C_ADDR,
        .scl_speed_hz = LCD_PIXEL_CLOCK_HZ,
        .control_phase_bytes = 1,
        .lcd_cmd_bits = LCD_CMD_BITS,
        .lcd_param_bits = LCD_CMD_BITS,
        .dc_bit_offset = 6,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_i2c(s_i2c_bus, &io_cfg, &s_io_handle));

    /* SSD1306 panel initialization */
    esp_lcd_panel_dev_config_t panel_cfg = {
        .bits_per_pixel = 1,
        .reset_gpio_num = LCD_PIN_RST,
    };
    esp_lcd_panel_ssd1306_config_t ssd1306_cfg = {
        .height = LCD_V_RES,
    };
    panel_cfg.vendor_config = &ssd1306_cfg;
    ESP_ERROR_CHECK(esp_lcd_new_panel_ssd1306(s_io_handle, &panel_cfg, &s_panel));

    /* Reset and initialize panel */
    ESP_ERROR_CHECK(esp_lcd_panel_reset(s_panel));
    ESP_ERROR_CHECK(esp_lcd_panel_init(s_panel));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(s_panel, true));

    /* Clear framebuffer */
    memset(s_framebuffer, 0x00, sizeof(s_framebuffer));

    /* Clear display */
    for (int page = 0; page < 8; page++) {
        ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(s_panel, 0, page * 8, LCD_H_RES, page * 8 + 8,
                                                   &s_framebuffer[page * LCD_H_RES]));
    }

    s_initialized = true;
    ESP_LOGI(TAG, "OLED display initialized successfully");

    return ESP_OK;
}

void display_clear(void)
{
    memset(s_framebuffer, 0x00, sizeof(s_framebuffer));
}

esp_err_t display_flush(void)
{
    if (!s_initialized) {
        ESP_LOGE(TAG, "Display not initialized");
        return ESP_ERR_INVALID_STATE;
    }

    /* SSD1306 uses page addressing: 8 pages of 8 pixels each */
    for (int page = 0; page < 8; page++) {
        ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(s_panel, 0, page * 8, LCD_H_RES, page * 8 + 8,
                                                   &s_framebuffer[page * LCD_H_RES]));
    }

    return ESP_OK;
}

uint8_t *display_get_framebuffer(void)
{
    return s_framebuffer;
}

bool display_draw_pixel(int x, int y, int color)
{
    /* Bounds checking */
    if (x < 0 || x >= LCD_H_RES || y < 0 || y >= LCD_V_RES) {
        return false;
    }

    /* Calculate page and bit position */
    int page = y / 8;
    int bit = y % 8;
    int index = page * LCD_H_RES + x;

    if (color) {
        /* Set pixel */
        s_framebuffer[index] |= (1 << bit);
    } else {
        /* Clear pixel */
        s_framebuffer[index] &= ~(1 << bit);
    }

    return true;
}

int display_get_pixel(int x, int y)
{
    /* Bounds checking */
    if (x < 0 || x >= LCD_H_RES || y < 0 || y >= LCD_V_RES) {
        return -1;
    }

    /* Calculate page and bit position */
    int page = y / 8;
    int bit = y % 8;
    int index = page * LCD_H_RES + x;

    return (s_framebuffer[index] >> bit) & 0x01;
}

void display_draw_rect_fill(int x, int y, int w, int h, int color)
{
    /* Clip to display bounds */
    int x_start = x;
    int y_start = y;
    int x_end = x + w;
    int y_end = y + h;

    if (x_start < 0) x_start = 0;
    if (y_start < 0) y_start = 0;
    if (x_end > LCD_H_RES) x_end = LCD_H_RES;
    if (y_end > LCD_V_RES) y_end = LCD_V_RES;

    /* Draw filled rectangle */
    for (int py = y_start; py < y_end; py++) {
        for (int px = x_start; px < x_end; px++) {
            display_draw_pixel(px, py, color);
        }
    }
}

/*
 * Draw a single character at the specified position
 * Returns the width of the drawn character
 */
static int draw_char(int x, int y, char c, int color)
{
    /* Check if character is in valid range (ASCII 32-127) */
    if (c < FONT_FIRST_CHAR || c > FONT_LAST_CHAR) {
        return FONT_WIDTH;
    }

    const uint8_t *char_data = font_8x16[c - FONT_FIRST_CHAR];

    /* Draw character pixel by pixel */
    for (int row = 0; row < FONT_HEIGHT; row++) {
        uint8_t row_data = char_data[row];
        for (int col = 0; col < FONT_WIDTH; col++) {
            /* Check if pixel is set (MSB is leftmost) */
            if (row_data & (0x80 >> col)) {
                display_draw_pixel(x + col, y + row, color);
            }
        }
    }

    return FONT_WIDTH;
}

int display_draw_text(int x, int y, const char *text, align_t align)
{
    if (text == NULL) {
        return 0;
    }

    /* Calculate text width */
    int text_width = 0;
    const char *p = text;
    while (*p) {
        text_width += FONT_WIDTH;
        p++;
    }

    /* Calculate starting X position based on alignment */
    int start_x = x;
    switch (align) {
        case ALIGN_CENTER:
            start_x = x - (text_width / 2);
            break;
        case ALIGN_RIGHT:
            start_x = x - text_width;
            break;
        case ALIGN_LEFT:
        default:
            start_x = x;
            break;
    }

    /* Draw each character */
    int current_x = start_x;
    p = text;
    while (*p) {
        draw_char(current_x, y, *p, 1);
        current_x += FONT_WIDTH;
        p++;
    }

    return text_width;
}

/*
 * Comparison function for qsort - sort elements by layer
 */
static int compare_elements_by_layer(const void *a, const void *b)
{
    const element_t *elem_a = *(const element_t **)a;
    const element_t *elem_b = *(const element_t **)b;

    if (elem_a->layer < elem_b->layer) return -1;
    if (elem_a->layer > elem_b->layer) return 1;
    return 0;
}

esp_err_t display_render_canvas(canvas_t *canvas)
{
    if (canvas == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    /* Clear framebuffer with background color */
    uint8_t bg_fill = (canvas->bg_color) ? 0xFF : 0x00;
    memset(s_framebuffer, bg_fill, sizeof(s_framebuffer));

    /* Collect visible elements */
    element_t *visible_elements[CANVAS_MAX_ELEMENTS];
    uint8_t visible_count = 0;

    for (uint8_t i = 0; i < canvas->element_count; i++) {
        element_t *elem = &canvas->elements[i];
        if (elem->visible && elem->opacity > 0) {
            visible_elements[visible_count++] = elem;
        }
    }

    /* Sort elements by layer (stable sort not required) */
    if (visible_count > 1) {
        qsort(visible_elements, visible_count, sizeof(element_t *), compare_elements_by_layer);
    }

    /* Render elements in layer order */
    for (uint8_t i = 0; i < visible_count; i++) {
        element_t *elem = visible_elements[i];

        switch (elem->type) {
            case ELEM_TEXT: {
                /* Draw text element */
                if (elem->props.text.text != NULL) {
                    int text_x = elem->x;
                    int text_y = elem->y;

                    /* Handle alignment within element bounds */
                    if (elem->props.text.align == ALIGN_CENTER) {
                        text_x = elem->x + (elem->w / 2);
                    } else if (elem->props.text.align == ALIGN_RIGHT) {
                        text_x = elem->x + elem->w;
                    }

                    display_draw_text(text_x, text_y, elem->props.text.text, elem->props.text.align);
                }
                break;
            }

            case ELEM_SHAPE: {
                /* Draw shape element */
                uint32_t color = elem->props.shape.color ? 1 : 0;

                switch (elem->props.shape.type) {
                    case SHAPE_RECT_FILL:
                        display_draw_rect_fill(elem->x, elem->y, elem->w, elem->h, color);
                        break;

                    case SHAPE_RECT:
                        /* Draw rectangle outline (simplified - just fill for now) */
                        display_draw_rect_fill(elem->x, elem->y, elem->w, elem->h, color);
                        break;

                    case SHAPE_LINE:
                    case SHAPE_CIRCLE:
                        /* Not implemented yet */
                        break;

                    default:
                        break;
                }
                break;
            }

            case ELEM_ICON:
            case ELEM_SPRITE:
                /* Not implemented yet */
                break;

            default:
                break;
        }
    }

    return ESP_OK;
}
