#include "fonts.h"

struct FontState font_state = {
    .char_width = 10,
    .line_height = 22,
    .font_ascent = 16
};

void init_font_cache(HDC hdc, const char *font_name, int pixel_height)
{
    HFONT font = CreateFontA(
        -pixel_height, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
        ANTIALIASED_QUALITY, FIXED_PITCH | FF_MODERN, font_name);
    HFONT old_font = (HFONT)SelectObject(hdc, font);

    TEXTMETRICA tm;
    GetTextMetricsA(hdc, &tm);
    font_state.char_width = tm.tmAveCharWidth;
    font_state.line_height = tm.tmHeight + tm.tmExternalLeading + 4;
    font_state.font_ascent = tm.tmAscent;

    MAT2 identity = {{0, 1}, {0, 0}, {0, 0}, {0, 1}};

    for (int ch = 32; ch <= 126; ch++)
    {
        GLYPHMETRICS gm;
        DWORD buf_size = GetGlyphOutlineA(hdc, ch, GGO_GRAY8_BITMAP, &gm, 0, NULL, &identity);
        if (buf_size != 0 && buf_size != GDI_ERROR)
        {
            uint8_t *buf = (uint8_t *)VirtualAlloc(0, buf_size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
            GetGlyphOutlineA(hdc, ch, GGO_GRAY8_BITMAP, &gm, buf_size, buf, &identity);
    
            font_state.glyphs[ch].width = gm.gmBlackBoxX;
            font_state.glyphs[ch].height = gm.gmBlackBoxY;
            font_state.glyphs[ch].pitch = (gm.gmBlackBoxX + 3) & ~3;
            font_state.glyphs[ch].offset_x = gm.gmptGlyphOrigin.x;
            font_state.glyphs[ch].offset_y = font_state.font_ascent - gm.gmptGlyphOrigin.y;
            font_state.glyphs[ch].bitmap = buf;
        }
    }

    SelectObject(hdc, old_font);
    DeleteObject(font);
}

// TODO: Google AI: Bonus Tip: Add a Cleanup Function
//void free_font_cache(void)
//{
//    for (int ch = 32; ch <= 126; ch++)
//    {
//        if (font_cache[ch].bitmap)
//        {
//            VirtualFree(font_cache[ch].bitmap, 0, MEM_RELEASE);
//            font_cache[ch].bitmap = NULL;
//        }
//    }
//}
