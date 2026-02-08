#ifndef CANVAS_H
#define CANVAS_H

#include <stdint.h>
#include <stdbool.h>

/* Maximum number of elements per canvas */
#define CANVAS_MAX_ELEMENTS 16

/* Element types */
typedef enum {
    ELEM_TEXT,
    ELEM_SHAPE,
    ELEM_ICON,
    ELEM_SPRITE
} element_type_t;

/* Alignment options */
typedef enum {
    ALIGN_LEFT,
    ALIGN_CENTER,
    ALIGN_RIGHT
} align_t;

/* Shape types */
typedef enum {
    SHAPE_RECT,
    SHAPE_RECT_FILL,
    SHAPE_LINE,
    SHAPE_CIRCLE
} shape_type_t;

/* Parameter macros for canvas_bind_params */
#define PARAM_INT(val) ((param_value_t){.type = PARAM_TYPE_INT, .value.i = (val)})
#define PARAM_STR(str) ((param_value_t){.type = PARAM_TYPE_STRING, .value.s = (str)})

/* Parameter types */
typedef enum {
    PARAM_TYPE_INT,
    PARAM_TYPE_STRING
} param_type_t;

/* Parameter value union */
typedef struct {
    param_type_t type;
    union {
        int32_t i;
        const char *s;
    } value;
} param_value_t;

/* Element properties union */
typedef union {
    struct {
        const char *text;
        const char *font;
        uint32_t color;
        align_t align;
    } text;
    struct {
        shape_type_t type;
        uint32_t color;
        uint32_t fill_color;
        uint16_t thickness;
    } shape;
    struct {
        const char *name;
        uint32_t color;
    } icon;
    struct {
        const char *sprite_id;
        uint16_t frame;
    } sprite;
} element_props_t;

/* Element structure */
typedef struct {
    uint16_t id;
    element_type_t type;
    int16_t x;
    int16_t y;
    uint16_t w;
    uint16_t h;
    uint8_t layer;
    bool visible;
    uint8_t opacity;
    element_props_t props;
} element_t;

/* Canvas structure */
typedef struct {
    uint16_t width;
    uint16_t height;
    uint32_t bg_color;
    uint8_t element_count;
    element_t elements[CANVAS_MAX_ELEMENTS];
} canvas_t;

/* Function declarations */

/**
 * Initialize a canvas with given dimensions and background color
 */
void canvas_init(canvas_t *canvas, uint16_t width, uint16_t height, uint32_t bg_color);

/**
 * Add a text element to the canvas
 * Returns element ID on success, -1 on failure
 */
int16_t canvas_add_text(canvas_t *canvas, int16_t x, int16_t y, uint16_t w, uint16_t h,
                        const char *text, const char *font, uint32_t color, align_t align);

/**
 * Add a shape element to the canvas
 * Returns element ID on success, -1 on failure
 */
int16_t canvas_add_shape(canvas_t *canvas, int16_t x, int16_t y, uint16_t w, uint16_t h,
                         shape_type_t shape_type, uint32_t color);

/**
 * Bind parameters to a text element, replacing %1, %2, etc. placeholders
 * Returns 0 on success, -1 on failure
 */
int8_t canvas_bind_params(element_t *element, const param_value_t *params, uint8_t param_count);

/**
 * Get element pointer by ID
 * Returns NULL if element not found
 */
element_t *canvas_get_element(canvas_t *canvas, uint16_t id);

#endif /* CANVAS_H */
