/*
 * display.c - OLED Display Driver Implementation
 * SSD1306 I2C 128x64 Display Driver using esp_lcd
 */

#include <stdio.h>
#include <string.h>
#include "display.h"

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
