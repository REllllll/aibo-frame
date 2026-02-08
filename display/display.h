/*
 * display.h - OLED Display Driver Header
 * SSD1306 I2C 128x64 Display Driver
 */

#ifndef DISPLAY_H
#define DISPLAY_H

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"
#include "canvas.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Display Configuration */
#define LCD_H_RES       128
#define LCD_V_RES       64
#define LCD_FB_SIZE     (LCD_H_RES * LCD_V_RES / 8)

/* Pin Configuration */
#define LCD_PIN_SDA     21
#define LCD_PIN_SCL     22
#define LCD_I2C_ADDR    0x3C

/* Pixel operations */
#define PIXEL_SET       1
#define PIXEL_CLEAR     0
#define PIXEL_XOR       2

/**
 * @brief Initialize the OLED display
 *
 * @param config Optional configuration (NULL for default)
 * @return esp_err_t ESP_OK on success
 */
esp_err_t display_init(void *config);

/**
 * @brief Clear the display framebuffer
 */
void display_clear(void);

/**
 * @brief Flush framebuffer to display
 *
 * @return esp_err_t ESP_OK on success
 */
esp_err_t display_flush(void);

/**
 * @brief Get the framebuffer pointer
 *
 * @return uint8_t* Pointer to framebuffer (size: LCD_FB_SIZE bytes)
 */
uint8_t *display_get_framebuffer(void);

/**
 * @brief Draw a pixel to the framebuffer
 *
 * @param x X coordinate (0-127)
 * @param y Y coordinate (0-63)
 * @param color Pixel color: 0=off, 1=on
 * @return true if pixel was drawn, false if out of bounds
 */
bool display_draw_pixel(int x, int y, int color);

/**
 * @brief Get pixel value from framebuffer
 *
 * @param x X coordinate (0-127)
 * @param y Y coordinate (0-63)
 * @return int Pixel value: 0=off, 1=on, -1 if out of bounds
 */
int display_get_pixel(int x, int y);

/**
 * @brief Draw a filled rectangle to the framebuffer
 *
 * @param x X coordinate (0-127)
 * @param y Y coordinate (0-63)
 * @param w Width
 * @param h Height
 * @param color Pixel color: 0=off, 1=on
 */
void display_draw_rect_fill(int x, int y, int w, int h, int color);

/**
 * @brief Draw text to the framebuffer
 *
 * @param x X coordinate (0-127)
 * @param y Y coordinate (0-63)
 * @param text Text string to draw
 * @param align Alignment: ALIGN_LEFT, ALIGN_CENTER, ALIGN_RIGHT
 * @return int Width of drawn text in pixels
 */
int display_draw_text(int x, int y, const char *text, align_t align);

/**
 * @brief Render a canvas to the display framebuffer
 * Renders all visible elements in layer order
 *
 * @param canvas Canvas to render
 * @return esp_err_t ESP_OK on success
 */
esp_err_t display_render_canvas(canvas_t *canvas);

#ifdef __cplusplus
}
#endif

#endif /* DISPLAY_H */
