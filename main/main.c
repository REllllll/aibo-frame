/*
 * main.c - Board Game Helper Complete Demo
 * Demonstrates display, canvas, animation, and template systems
 */

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#include "display/display.h"
#include "display/canvas.h"
#include "display/animation.h"
#include "display/template.h"

static const char *TAG = "main";

/* Example JSON template for turn info display */
static const char *turn_info_template = "{\n"
    "    \"name\": \"turn_info\",\n"
    "    \"width\": 128,\n"
    "    \"height\": 64,\n"
    "    \"bg_color\": 0,\n"
    "    \"elements\": [\n"
    "        {\"type\": \"shape\", \"x\": 0, \"y\": 0, \"w\": 128, \"h\": 20, \"shape_type\": \"rect_fill\", \"layer\": 0},\n"
    "        {\"type\": \"text\", \"x\": 64, \"y\": 4, \"content\": \"Turn %1\", \"align\": \"center\", \"layer\": 1},\n"
    "        {\"type\": \"text\", \"x\": 10, \"y\": 30, \"content\": \"Player HP: %2\", \"align\": \"left\", \"layer\": 1},\n"
    "        {\"type\": \"text\", \"x\": 10, \"y\": 45, \"content\": \"Enemy HP: %3\", \"align\": \"left\", \"layer\": 1},\n"
    "        {\"type\": \"shape\", \"x\": 80, \"y\": 30, \"w\": 40, \"h\": 6, \"shape_type\": \"rect\", \"layer\": 0},\n"
    "        {\"type\": \"shape\", \"x\": 80, \"y\": 45, \"w\": 40, \"h\": 6, \"shape_type\": \"rect\", \"layer\": 0}\n"
    "    ],\n"
    "    \"animations\": [\n"
    "        {\"type\": \"slide\", \"target\": 1, \"duration_ms\": 500, \"easing\": \"ease_out\", \"from_x\": -64, \"from_y\": 4},\n"
    "        {\"type\": \"slide\", \"target\": 2, \"duration_ms\": 600, \"easing\": \"ease_out\", \"from_x\": -128, \"from_y\": 30},\n"
    "        {\"type\": \"slide\", \"target\": 3, \"duration_ms\": 700, \"easing\": \"ease_out\", \"from_x\": -128, \"from_y\": 45}\n"
    "    ]\n"
    "}";

void app_main(void)
{
    esp_err_t ret;
    int16_t anim_id;
    uint32_t tick_count = 0;

    printf("Board Game Helper - Complete Demo\n");
    ESP_LOGI(TAG, "Starting complete demo...");

    /* 1. Initialize display */
    ESP_LOGI(TAG, "Initializing display...");
    ret = display_init(NULL);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Display initialization failed: %d", ret);
        return;
    }
    ESP_LOGI(TAG, "Display initialized successfully");

    /* Clear display */
    display_clear();
    display_flush();

    /* 2. Initialize animation manager */
    ESP_LOGI(TAG, "Initializing animation system...");
    anim_manager_t anim_manager;
    animation_init(&anim_manager);
    ESP_LOGI(TAG, "Animation system initialized");

    /* 3. Load template from JSON */
    ESP_LOGI(TAG, "Loading template...");
    template_t template;
    template_init(&template);

    ret = template_load_json(&template, turn_info_template);
    if (ret != 0) {
        ESP_LOGE(TAG, "Failed to load template");
        return;
    }
    ESP_LOGI(TAG, "Template '%s' loaded successfully", template.name);

    /* 4. Bind parameters to elements */
    ESP_LOGI(TAG, "Binding parameters...");

    /* Get text elements and bind parameters */
    element_t *turn_text = canvas_get_element(&template.canvas, 1);
    if (turn_text != NULL) {
        param_value_t turn_params[] = {
            PARAM_INT(5)  /* Turn number */
        };
        canvas_bind_params(turn_text, turn_params, 1);
        ESP_LOGI(TAG, "Bound turn number: 5");
    }

    element_t *player_hp_text = canvas_get_element(&template.canvas, 2);
    if (player_hp_text != NULL) {
        param_value_t hp_params[] = {
            PARAM_INT(85)  /* Player HP */
        };
        canvas_bind_params(player_hp_text, hp_params, 1);
        ESP_LOGI(TAG, "Bound player HP: 85");
    }

    element_t *enemy_hp_text = canvas_get_element(&template.canvas, 3);
    if (enemy_hp_text != NULL) {
        param_value_t enemy_params[] = {
            PARAM_INT(60)  /* Enemy HP */
        };
        canvas_bind_params(enemy_hp_text, enemy_params, 1);
        ESP_LOGI(TAG, "Bound enemy HP: 60");
    }

    /* 5. Initial render of canvas */
    ESP_LOGI(TAG, "Rendering canvas...");
    ret = display_render_canvas(&template.canvas);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Canvas rendering failed: %d", ret);
        return;
    }
    display_flush();
    ESP_LOGI(TAG, "Canvas rendered");

    /* 6. Play animations */
    ESP_LOGI(TAG, "Starting animations...");
    for (uint8_t i = 0; i < template.anim_count; i++) {
        anim_id = animation_play(&anim_manager, &template.animations[i]);
        if (anim_id >= 0) {
            ESP_LOGI(TAG, "Animation %d started (ID: %d)", i, anim_id);
        } else {
            ESP_LOGW(TAG, "Failed to start animation %d", i);
        }
    }

    /* 7. Main loop - update animations and render */
    ESP_LOGI(TAG, "Entering main loop");

    while (1) {
        /* Get current time in milliseconds */
        uint32_t current_time_ms = pdTICKS_TO_MS(xTaskGetTickCount());

        /* Update all animations */
        animation_update(&anim_manager, current_time_ms);

        /* Re-render canvas if animations are active */
        bool any_active = false;
        for (uint8_t i = 0; i < anim_manager.count; i++) {
            if (anim_manager.animations[i].state == ANIM_STATE_PLAYING) {
                any_active = true;
                break;
            }
        }

        if (any_active || tick_count == 0) {
            display_clear();
            ret = display_render_canvas(&template.canvas);
            if (ret == ESP_OK) {
                display_flush();
            }
        }

        /* Log status every 5 seconds */
        if (tick_count % 50 == 0) {
            ESP_LOGI(TAG, "Running... tick=%lu, active_anims=%d",
                     tick_count, any_active ? 1 : 0);
        }

        tick_count++;
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
