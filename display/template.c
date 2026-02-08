/*
 * template.c - JSON Template Loader Implementation
 * Uses cJSON for parsing
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cJSON.h"
#include "template.h"

/* Helper function prototypes */
static int parse_canvas(template_t *tmpl, cJSON *canvas_json);
static int parse_elements(template_t *tmpl, cJSON *elements_array);
static int parse_animations(template_t *tmpl, cJSON *anims_array);
static int parse_color(const char *color_str);
static element_type_t parse_element_type(const char *type_str);
static shape_type_t parse_shape_type(const char *shape_str);
static animation_type_t parse_anim_type(const char *type_str);
static easing_type_t parse_easing_type(const char *easing_str);
static trigger_type_t parse_trigger_type(const char *trigger_str);

void template_init(template_t *tmpl)
{
    if (tmpl == NULL) {
        return;
    }

    memset(tmpl, 0, sizeof(template_t));
}

int template_load_json(template_t *tmpl, const char *json_str)
{
    if (tmpl == NULL || json_str == NULL) {
        return -1;
    }

    /* Parse JSON string */
    cJSON *root = cJSON_Parse(json_str);
    if (root == NULL) {
        const char *error_ptr = cJSON_GetErrorPtr();
        if (error_ptr != NULL) {
            printf("JSON parse error at: %s\n", error_ptr);
        }
        return -1;
    }

    /* Parse canvas object */
    cJSON *canvas_json = cJSON_GetObjectItem(root, "canvas");
    if (canvas_json != NULL) {
        if (parse_canvas(tmpl, canvas_json) != 0) {
            cJSON_Delete(root);
            return -1;
        }
    }

    /* Parse animations array */
    cJSON *anims_json = cJSON_GetObjectItem(root, "animations");
    if (anims_json != NULL) {
        parse_animations(tmpl, anims_json);
    }

    /* Parse template name */
    cJSON *name_json = cJSON_GetObjectItem(root, "name");
    if (name_json != NULL && cJSON_IsString(name_json)) {
        strncpy(tmpl->name, name_json->valuestring, sizeof(tmpl->name) - 1);
        tmpl->name[sizeof(tmpl->name) - 1] = '\0';
    }

    cJSON_Delete(root);
    return 0;
}

int template_load_file(template_t *tmpl, const char *filepath)
{
    if (tmpl == NULL || filepath == NULL) {
        return -1;
    }

    FILE *file = fopen(filepath, "r");
    if (file == NULL) {
        printf("Failed to open file: %s\n", filepath);
        return -1;
    }

    /* Get file size */
    fseek(file, 0, SEEK_END);
    long file_size = ftell(file);
    fseek(file, 0, SEEK_SET);

    if (file_size <= 0) {
        fclose(file);
        return -1;
    }

    /* Allocate buffer */
    char *buffer = (char *)malloc(file_size + 1);
    if (buffer == NULL) {
        fclose(file);
        return -1;
    }

    /* Read file */
    size_t read_size = fread(buffer, 1, file_size, file);
    fclose(file);

    if (read_size != (size_t)file_size) {
        free(buffer);
        return -1;
    }

    buffer[file_size] = '\0';

    /* Parse JSON */
    int result = template_load_json(tmpl, buffer);
    free(buffer);

    return result;
}

animation_t *template_get_animation(template_t *tmpl, uint8_t index)
{
    if (tmpl == NULL || index >= tmpl->anim_count) {
        return NULL;
    }
    return &tmpl->animations[index];
}

void template_clear(template_t *tmpl)
{
    if (tmpl == NULL) {
        return;
    }

    memset(tmpl, 0, sizeof(template_t));
}

/* ==================== Parsing Helpers ==================== */

static int parse_canvas(template_t *tmpl, cJSON *canvas_json)
{
    /* Parse canvas dimensions */
    cJSON *width_json = cJSON_GetObjectItem(canvas_json, "width");
    cJSON *height_json = cJSON_GetObjectItem(canvas_json, "height");
    cJSON *bg_color_json = cJSON_GetObjectItem(canvas_json, "bg_color");

    uint16_t width = 128;
    uint16_t height = 64;
    uint32_t bg_color = 0;

    if (width_json != NULL && cJSON_IsNumber(width_json)) {
        width = (uint16_t)width_json->valueint;
    }
    if (height_json != NULL && cJSON_IsNumber(height_json)) {
        height = (uint16_t)height_json->valueint;
    }
    if (bg_color_json != NULL && cJSON_IsString(bg_color_json)) {
        bg_color = (uint32_t)parse_color(bg_color_json->valuestring);
    }

    /* Initialize canvas */
    canvas_init(&tmpl->canvas, width, height, bg_color);

    /* Parse elements array */
    cJSON *elements_json = cJSON_GetObjectItem(canvas_json, "elements");
    if (elements_json != NULL) {
        parse_elements(tmpl, elements_json);
    }

    return 0;
}

static int parse_elements(template_t *tmpl, cJSON *elements_array)
{
    if (!cJSON_IsArray(elements_array)) {
        return -1;
    }

    int element_count = cJSON_GetArraySize(elements_array);

    for (int i = 0; i < element_count && i < CANVAS_MAX_ELEMENTS; i++) {
        cJSON *elem_json = cJSON_GetArrayItem(elements_array, i);
        if (elem_json == NULL) {
            continue;
        }

        /* Parse common element properties */
        cJSON *type_json = cJSON_GetObjectItem(elem_json, "type");
        cJSON *x_json = cJSON_GetObjectItem(elem_json, "x");
        cJSON *y_json = cJSON_GetObjectItem(elem_json, "y");
        cJSON *w_json = cJSON_GetObjectItem(elem_json, "w");
        cJSON *h_json = cJSON_GetObjectItem(elem_json, "h");

        if (type_json == NULL || !cJSON_IsString(type_json)) {
            continue;
        }

        element_type_t elem_type = parse_element_type(type_json->valuestring);
        int16_t x = (x_json != NULL && cJSON_IsNumber(x_json)) ? x_json->valueint : 0;
        int16_t y = (y_json != NULL && cJSON_IsNumber(y_json)) ? y_json->valueint : 0;
        uint16_t w = (w_json != NULL && cJSON_IsNumber(w_json)) ? w_json->valueint : 0;
        uint16_t h = (h_json != NULL && cJSON_IsNumber(h_json)) ? h_json->valueint : 0;

        /* Parse type-specific properties */
        if (elem_type == ELEM_TEXT) {
            cJSON *text_json = cJSON_GetObjectItem(elem_json, "text");
            cJSON *color_json = cJSON_GetObjectItem(elem_json, "color");
            cJSON *align_json = cJSON_GetObjectItem(elem_json, "align");

            const char *text = (text_json != NULL && cJSON_IsString(text_json))
                                   ? text_json->valuestring
                                   : "";
            uint32_t color = (color_json != NULL && cJSON_IsString(color_json))
                                 ? (uint32_t)parse_color(color_json->valuestring)
                                 : 1; /* Default white */

            align_t align = ALIGN_LEFT;
            if (align_json != NULL && cJSON_IsString(align_json)) {
                if (strcmp(align_json->valuestring, "center") == 0) {
                    align = ALIGN_CENTER;
                } else if (strcmp(align_json->valuestring, "right") == 0) {
                    align = ALIGN_RIGHT;
                }
            }

            canvas_add_text(&tmpl->canvas, x, y, w, h, text, NULL, color, align);

        } else if (elem_type == ELEM_SHAPE) {
            cJSON *shape_type_json = cJSON_GetObjectItem(elem_json, "shape_type");
            cJSON *color_json = cJSON_GetObjectItem(elem_json, "color");

            shape_type_t shape_type = SHAPE_RECT;
            if (shape_type_json != NULL && cJSON_IsString(shape_type_json)) {
                shape_type = parse_shape_type(shape_type_json->valuestring);
            }

            uint32_t color = (color_json != NULL && cJSON_IsString(color_json))
                                 ? (uint32_t)parse_color(color_json->valuestring)
                                 : 1;

            canvas_add_shape(&tmpl->canvas, x, y, w, h, shape_type, color);
        }
    }

    return 0;
}

static int parse_animations(template_t *tmpl, cJSON *anims_array)
{
    if (!cJSON_IsArray(anims_array)) {
        return -1;
    }

    int anim_count = cJSON_GetArraySize(anims_array);
    tmpl->anim_count = 0;

    for (int i = 0; i < anim_count && i < TEMPLATE_MAX_ANIMATIONS; i++) {
        cJSON *anim_json = cJSON_GetArrayItem(anims_array, i);
        if (anim_json == NULL) {
            continue;
        }

        animation_t *anim = &tmpl->animations[tmpl->anim_count];
        memset(anim, 0, sizeof(animation_t));

        /* Parse animation properties */
        cJSON *type_json = cJSON_GetObjectItem(anim_json, "type");
        cJSON *target_json = cJSON_GetObjectItem(anim_json, "target");
        cJSON *duration_json = cJSON_GetObjectItem(anim_json, "duration_ms");
        cJSON *easing_json = cJSON_GetObjectItem(anim_json, "easing");
        cJSON *trigger_json = cJSON_GetObjectItem(anim_json, "trigger");

        if (type_json != NULL && cJSON_IsString(type_json)) {
            anim->type = parse_anim_type(type_json->valuestring);
        }

        if (target_json != NULL && cJSON_IsNumber(target_json)) {
            anim->target_element = (uint16_t)target_json->valueint;
        }

        if (duration_json != NULL && cJSON_IsNumber(duration_json)) {
            anim->duration_ms = (uint32_t)duration_json->valueint;
        } else {
            anim->duration_ms = 500; /* Default 500ms */
        }

        if (easing_json != NULL && cJSON_IsString(easing_json)) {
            anim->easing = parse_easing_type(easing_json->valuestring);
        } else {
            anim->easing = EASING_LINEAR;
        }

        if (trigger_json != NULL && cJSON_IsString(trigger_json)) {
            anim->trigger = parse_trigger_type(trigger_json->valuestring);
        } else {
            anim->trigger = TRIGGER_ON_LOAD;
        }

        /* Parse animation-specific parameters */
        cJSON *params_json = cJSON_GetObjectItem(anim_json, "params");
        if (params_json != NULL) {
            switch (anim->type) {
                case ANIM_FADE: {
                    cJSON *start_op = cJSON_GetObjectItem(params_json, "start_opacity");
                    cJSON *end_op = cJSON_GetObjectItem(params_json, "end_opacity");
                    if (start_op != NULL && cJSON_IsNumber(start_op)) {
                        anim->params.fade.start_opacity = (uint8_t)start_op->valueint;
                    }
                    if (end_op != NULL && cJSON_IsNumber(end_op)) {
                        anim->params.fade.end_opacity = (uint8_t)end_op->valueint;
                    }
                    break;
                }
                case ANIM_SLIDE: {
                    cJSON *dir_json = cJSON_GetObjectItem(params_json, "direction");
                    cJSON *dist_json = cJSON_GetObjectItem(params_json, "distance");
                    if (dir_json != NULL && cJSON_IsString(dir_json)) {
                        if (strcmp(dir_json->valuestring, "left") == 0) {
                            anim->params.slide.direction = SLIDE_LEFT;
                        } else if (strcmp(dir_json->valuestring, "right") == 0) {
                            anim->params.slide.direction = SLIDE_RIGHT;
                        } else if (strcmp(dir_json->valuestring, "up") == 0) {
                            anim->params.slide.direction = SLIDE_UP;
                        } else if (strcmp(dir_json->valuestring, "down") == 0) {
                            anim->params.slide.direction = SLIDE_DOWN;
                        }
                    }
                    if (dist_json != NULL && cJSON_IsNumber(dist_json)) {
                        anim->params.slide.distance = (int16_t)dist_json->valueint;
                    }
                    break;
                }
                case ANIM_COUNT: {
                    cJSON *start_val = cJSON_GetObjectItem(params_json, "start_value");
                    cJSON *end_val = cJSON_GetObjectItem(params_json, "end_value");
                    if (start_val != NULL && cJSON_IsNumber(start_val)) {
                        anim->params.count.start_value = start_val->valueint;
                    }
                    if (end_val != NULL && cJSON_IsNumber(end_val)) {
                        anim->params.count.end_value = end_val->valueint;
                    }
                    break;
                }
                default:
                    break;
            }
        }

        anim->state = ANIM_STATE_IDLE;
        tmpl->anim_count++;
    }

    return 0;
}

static int parse_color(const char *color_str)
{
    if (color_str == NULL) {
        return 0;
    }

    /* Handle hex color format #RRGGBB or #RGB */
    if (color_str[0] == '#') {
        return (int)strtol(color_str + 1, NULL, 16);
    }

    /* Handle named colors */
    if (strcmp(color_str, "black") == 0) {
        return 0;
    } else if (strcmp(color_str, "white") == 0) {
        return 0xFFFFFF;
    }

    /* Default: parse as integer */
    return atoi(color_str);
}

static element_type_t parse_element_type(const char *type_str)
{
    if (type_str == NULL) {
        return ELEM_TEXT;
    }

    if (strcmp(type_str, "text") == 0) {
        return ELEM_TEXT;
    } else if (strcmp(type_str, "shape") == 0) {
        return ELEM_SHAPE;
    } else if (strcmp(type_str, "icon") == 0) {
        return ELEM_ICON;
    } else if (strcmp(type_str, "sprite") == 0) {
        return ELEM_SPRITE;
    }

    return ELEM_TEXT;
}

static shape_type_t parse_shape_type(const char *shape_str)
{
    if (shape_str == NULL) {
        return SHAPE_RECT;
    }

    if (strcmp(shape_str, "rect") == 0) {
        return SHAPE_RECT;
    } else if (strcmp(shape_str, "rect_fill") == 0) {
        return SHAPE_RECT_FILL;
    } else if (strcmp(shape_str, "line") == 0) {
        return SHAPE_LINE;
    } else if (strcmp(shape_str, "circle") == 0) {
        return SHAPE_CIRCLE;
    }

    return SHAPE_RECT;
}

static animation_type_t parse_anim_type(const char *type_str)
{
    if (type_str == NULL) {
        return ANIM_FADE;
    }

    if (strcmp(type_str, "fade") == 0) {
        return ANIM_FADE;
    } else if (strcmp(type_str, "slide") == 0) {
        return ANIM_SLIDE;
    } else if (strcmp(type_str, "typewriter") == 0) {
        return ANIM_TYPEWRITER;
    } else if (strcmp(type_str, "count") == 0) {
        return ANIM_COUNT;
    } else if (strcmp(type_str, "bar") == 0) {
        return ANIM_BAR;
    } else if (strcmp(type_str, "frame") == 0) {
        return ANIM_FRAME;
    }

    return ANIM_FADE;
}

static easing_type_t parse_easing_type(const char *easing_str)
{
    if (easing_str == NULL) {
        return EASING_LINEAR;
    }

    if (strcmp(easing_str, "linear") == 0) {
        return EASING_LINEAR;
    } else if (strcmp(easing_str, "ease_in") == 0) {
        return EASING_EASE_IN;
    } else if (strcmp(easing_str, "ease_out") == 0) {
        return EASING_EASE_OUT;
    } else if (strcmp(easing_str, "ease_in_out") == 0) {
        return EASING_EASE_IN_OUT;
    } else if (strcmp(easing_str, "bounce") == 0) {
        return EASING_BOUNCE;
    }

    return EASING_LINEAR;
}

static trigger_type_t parse_trigger_type(const char *trigger_str)
{
    if (trigger_str == NULL) {
        return TRIGGER_ON_LOAD;
    }

    if (strcmp(trigger_str, "on_load") == 0) {
        return TRIGGER_ON_LOAD;
    } else if (strcmp(trigger_str, "on_event") == 0) {
        return TRIGGER_ON_EVENT;
    } else if (strcmp(trigger_str, "chain") == 0) {
        return TRIGGER_CHAIN;
    }

    return TRIGGER_ON_LOAD;
}
