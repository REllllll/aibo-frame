/*
 * main.c - Board Game Helper Main Application
 * Test program for OLED display driver
 */

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#include "display/display.h"

static const char *TAG = "main";

void app_main(void)
{
    printf("Board Game Helper - OLED Display Test\n");
    ESP_LOGI(TAG, "Starting display test...");

    /* Initialize display */
    esp_err_t ret = display_init(NULL);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Display initialization failed: %d", ret);
        return;
    }

    /* Clear display */
    display_clear();

    /* Test: Draw a border rectangle */
    ESP_LOGI(TAG, "Drawing test pattern...");

    /* Draw top and bottom borders */
    for (int x = 0; x < LCD_H_RES; x++) {
        display_draw_pixel(x, 0, 1);
        display_draw_pixel(x, LCD_V_RES - 1, 1);
    }

    /* Draw left and right borders */
    for (int y = 0; y < LCD_V_RES; y++) {
        display_draw_pixel(0, y, 1);
        display_draw_pixel(LCD_H_RES - 1, y, 1);
    }

    /* Draw some test pixels */
    display_draw_pixel(10, 10, 1);
    display_draw_pixel(11, 10, 1);
    display_draw_pixel(10, 11, 1);
    display_draw_pixel(11, 11, 1);

    display_draw_pixel(LCD_H_RES - 11, LCD_V_RES - 11, 1);
    display_draw_pixel(LCD_H_RES - 12, LCD_V_RES - 11, 1);
    display_draw_pixel(LCD_H_RES - 11, LCD_V_RES - 12, 1);
    display_draw_pixel(LCD_H_RES - 12, LCD_V_RES - 12, 1);

    /* Draw a diagonal line */
    for (int i = 20; i < 45; i++) {
        display_draw_pixel(i, i, 1);
    }

    /* Flush to display */
    display_flush();
    ESP_LOGI(TAG, "Test pattern drawn");

    /* Main loop */
    int counter = 0;
    ESP_LOGI(TAG, "Entering main loop");

    while (1) {
        ESP_LOGI(TAG, "Counter: %d", counter++);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
