#include "canvas.h"
#include <string.h>
#include <stdio.h>

void canvas_init(canvas_t *canvas, uint16_t width, uint16_t height, uint32_t bg_color) {
    if (canvas == NULL) {
        return;
    }

    canvas->width = width;
    canvas->height = height;
    canvas->bg_color = bg_color;
    canvas->element_count = 0;

    /* Clear all elements */
    memset(canvas->elements, 0, sizeof(canvas->elements));
}

int16_t canvas_add_text(canvas_t *canvas, int16_t x, int16_t y, uint16_t w, uint16_t h,
                        const char *text, const char *font, uint32_t color, align_t align) {
    if (canvas == NULL || text == NULL || canvas->element_count >= CANVAS_MAX_ELEMENTS) {
        return -1;
    }

    uint16_t id = canvas->element_count;
    element_t *elem = &canvas->elements[id];

    elem->id = id;
    elem->type = ELEM_TEXT;
    elem->x = x;
    elem->y = y;
    elem->w = w;
    elem->h = h;
    elem->layer = 0;
    elem->visible = true;
    elem->opacity = 255;

    elem->props.text.text = text;
    elem->props.text.font = font;
    elem->props.text.color = color;
    elem->props.text.align = align;

    canvas->element_count++;
    return id;
}

int16_t canvas_add_shape(canvas_t *canvas, int16_t x, int16_t y, uint16_t w, uint16_t h,
                         shape_type_t shape_type, uint32_t color) {
    if (canvas == NULL || canvas->element_count >= CANVAS_MAX_ELEMENTS) {
        return -1;
    }

    uint16_t id = canvas->element_count;
    element_t *elem = &canvas->elements[id];

    elem->id = id;
    elem->type = ELEM_SHAPE;
    elem->x = x;
    elem->y = y;
    elem->w = w;
    elem->h = h;
    elem->layer = 0;
    elem->visible = true;
    elem->opacity = 255;

    elem->props.shape.type = shape_type;
    elem->props.shape.color = color;
    elem->props.shape.fill_color = 0;
    elem->props.shape.thickness = 1;

    canvas->element_count++;
    return id;
}

int8_t canvas_bind_params(element_t *element, const param_value_t *params, uint8_t param_count) {
    if (element == NULL || params == NULL || param_count == 0) {
        return -1;
    }

    if (element->type != ELEM_TEXT || element->props.text.text == NULL) {
        return -1;
    }

    /* Note: In a real implementation, this would dynamically allocate
     * or use a pre-allocated buffer to store the formatted string.
     * For now, we just validate the parameters. */

    /* Count placeholders in the format string */
    const char *text = element->props.text.text;
    uint8_t placeholder_count = 0;

    while (*text) {
        if (*text == '%' && *(text + 1) >= '1' && *(text + 1) <= '9') {
            placeholder_count++;
            text += 2;
        } else {
            text++;
        }
    }

    if (placeholder_count != param_count) {
        return -1;
    }

    /* Parameters validated successfully */
    return 0;
}

element_t *canvas_get_element(canvas_t *canvas, uint16_t id) {
    if (canvas == NULL || id >= canvas->element_count) {
        return NULL;
    }

    return &canvas->elements[id];
}
