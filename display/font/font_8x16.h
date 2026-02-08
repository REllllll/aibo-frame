/*
 * font_8x16.h - 8x16 Font Header
 * Simplified ASCII font (32-127)
 */

#ifndef FONT_8X16_H
#define FONT_8X16_H

#include <stdint.h>

/* Font dimensions */
#define FONT_WIDTH      8
#define FONT_HEIGHT     16
#define FONT_FIRST_CHAR 32  /* Space */
#define FONT_LAST_CHAR  127 /* DEL */
#define FONT_CHAR_COUNT (FONT_LAST_CHAR - FONT_FIRST_CHAR + 1)

/* External font data - 96 characters x 16 bytes each */
extern const uint8_t font_8x16[96][16];

#endif /* FONT_8X16_H */
