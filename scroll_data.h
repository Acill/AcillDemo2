#ifndef SCROLL_DATA_H
#define SCROLL_DATA_H

#include <exec/types.h>

#define FONT_W 16
#define FONT_H 16
#define FONT_CHARS 64

extern const char scroll_text[];
extern const UWORD scroll_text_len;
extern const UWORD font_16x16[FONT_CHARS * FONT_H];

#endif
