/*
 * template.h - JSON Template Loader Header
 * Provides canvas loading from JSON templates
 */

#ifndef TEMPLATE_H
#define TEMPLATE_H

#include <stdint.h>
#include <stdbool.h>
#include "canvas.h"
#include "animation.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Maximum number of animations per template */
#define TEMPLATE_MAX_ANIMATIONS 8

/* Template structure containing canvas and animations */
typedef struct {
    canvas_t canvas;
    animation_t animations[TEMPLATE_MAX_ANIMATIONS];
    uint8_t anim_count;
    char name[32];
} template_t;

/**
 * @brief Initialize template structure
 *
 * @param tmpl Pointer to template
 */
void template_init(template_t *tmpl);

/**
 * @brief Load canvas from JSON string
 *
 * @param tmpl Pointer to template to populate
 * @param json_str JSON string containing canvas definition
 * @return int 0 on success, -1 on error
 */
int template_load_json(template_t *tmpl, const char *json_str);

/**
 * @brief Load canvas from JSON file
 *
 * @param tmpl Pointer to template to populate
 * @param filepath Path to JSON file
 * @return int 0 on success, -1 on error
 */
int template_load_file(template_t *tmpl, const char *filepath);

/**
 * @brief Get animation from template by index
 *
 * @param tmpl Pointer to template
 * @param index Animation index
 * @return animation_t* Pointer to animation, NULL if not found
 */
animation_t *template_get_animation(template_t *tmpl, uint8_t index);

/**
 * @brief Clear template and free resources
 *
 * @param tmpl Pointer to template
 */
void template_clear(template_t *tmpl);

#ifdef __cplusplus
}
#endif

#endif /* TEMPLATE_H */
