#pragma once
#include <stdint.h>
#include <windows.h>

struct Glyph
{
    int width;
    int height;
    int pitch;
    int offset_x;
    int offset_y;
    uint8_t *bitmap;
};

struct FontState
{
    struct Glyph glyphs[128];
    int char_width;
    int line_height;
    int font_ascent;
};

extern struct FontState font_state;

void init_font_cache(HDC hdc, const char *font_name, int pixel_height);

// TODO: Google AI: Bonus Tip: Add a Cleanup Function
// void free_font_cache(void);
