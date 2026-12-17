#ifndef NEON_FONT_H
#define NEON_FONT_H

#include "types.h"

#define FONT_W 8
#define FONT_H 16

/* Returns pointer to 16-byte glyph bitmap for ASCII 0x20..0x7E */
const uint8_t* font_get_glyph(char c);

#endif
