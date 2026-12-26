#include "ui.h"
#include "frameBuffer.h"
#include "fonts.h"
#include "util.h"
#include "file_dialog.h"
#include "explorer.h"
#include "editor.h"
#include "main.h"

UIState ui = {
    .showExplorer = true,
    .explorerWidth = 240,
    .dirtyFlags = DirtyKind_All };

void draw_rect_outline(Rect r, uint32_t color, int thickness) {
    if (thickness <= 0 || r.w <= 0 || r.h <= 0) return;

    int x0 = max_int(0, r.x);
    int y0 = max_int(0, r.y);
    int x1 = min_int(frameBuffer.width, r.x + r.w);
    int y1 = min_int(frameBuffer.height, r.y + r.h);

    if (x0 >= x1 || y0 >= y1) return;

    int left_end   = min_int(x1, r.x + thickness);
    int right_start = max_int(x0, r.x + r.w - thickness);

    for (int y = y0; y < y1; y++) {
        uint32_t *row = frameBuffer.pixels + y * frameBuffer.width;
        if (y < r.y + thickness || y >= r.y + r.h - thickness) {
            for (int x = x0; x < x1; x++) {
                row[x] = color;
            }
        }
        else {
            for (int x = x0; x < left_end; x++) {
                row[x] = color;
            }
            for (int x = max_int(left_end, right_start); x < x1; x++) {
                row[x] = color;
            }
        }
    }
}

void draw_rect(Rect r, uint32_t color) {
    int x0 = max_int(0, r.x);
    int y0 = max_int(0, r.y);
    int x1 = min_int(frameBuffer.width, r.x + r.w);
    int y1 = min_int(frameBuffer.height, r.y + r.h);

    for (int y = y0; y < y1; y++) {
        uint32_t *row = frameBuffer.pixels + y * frameBuffer.width;
        for (int x = x0; x < x1; x++) {
            row[x] = color;
        }
    }
}

void draw_rect_clipped(Rect r, uint32_t color, Rect clip) {
    int x0 = max_int(max_int(0, clip.x), r.x);
    int y0 = max_int(max_int(0, clip.y), r.y);
    int x1 = min_int(min_int(frameBuffer.width, clip.x + clip.w), r.x + r.w);
    int y1 = min_int(min_int(frameBuffer.height, clip.y + clip.h), r.y + r.h);

    for (int y = y0; y < y1; y++) {
        uint32_t *row = frameBuffer.pixels + y * frameBuffer.width;
        for (int x = x0; x < x1; x++)
            row[x] = color;
    }
}


bool ui_button(Rect r, const char *label) {
    bool hovered = point_in_rect_aaa(r);
    uint32_t bg = hovered ? 0x004A4A4A : 0x003C3C3C;

    draw_rect(r, bg);
    draw_text(r.x + 8, r.y + (r.h - font_state.line_height) / 2, label, 0x00E0E0E0);

    return hovered && ui.mouse.mouseClicked;
}

bool ui_checkbox(Rect r, const char *label, bool *checked) {
    bool hovered = point_in_rect_aaa(r);
    if (hovered && ui.mouse.mouseClicked)
        *checked = !(*checked);

    // Draw 14x14 checkbox square
    int box_y = r.y + (r.h - 14) / 2;
    Rect box = { r.x + 4, box_y, 14, 14 };
    draw_rect(box, *checked ? 0x003794FF : 0x003C3C3C);

    draw_text(r.x + 24, r.y + (r.h - font_state.line_height) / 2, label, 0x00E0E0E0);
    return hovered && ui.mouse.mouseClicked;
}

// Add to ui.c
static inline uint32_t blend_pixel(uint32_t bg, uint32_t fg, uint8_t alpha64) {
    if (alpha64 == 0)  return bg;
    if (alpha64 >= 64) return fg;

    uint32_t inv = 64 - alpha64;

    uint32_t rb = (((bg & 0x00FF00FF) * inv) + ((fg & 0x00FF00FF) * alpha64)) >> 6;
    uint32_t g  = (((bg & 0x0000FF00) * inv) + ((fg & 0x0000FF00) * alpha64)) >> 6;

    return (rb & 0x00FF00FF) | (g & 0x0000FF00);
}

void draw_text(int x, int y, const char *str, uint32_t color) {
    int pen_x = x;

    for (const char *p = str; *p; p++) {
        unsigned char ch = (unsigned char)*p;
        if (ch < 32 || ch > 126)
            continue;

        struct Glyph *g = &font_state.glyphs[ch];
        if (g->bitmap) {
            int dst_x0 = pen_x + g->offset_x;
            int dst_y0 = y + g->offset_y;

            for (int row = 0; row < g->height; row++) {
                int py = dst_y0 + row;
                if (py < 0 || py >= frameBuffer.height)
                    continue;

                uint8_t  *src_row = g->bitmap + row * g->pitch;
                uint32_t *dst_row = frameBuffer.pixels + py * frameBuffer.width;

                for (int col = 0; col < g->width; col++) {
                    int px = dst_x0 + col;
                    if (px < 0 || px >= frameBuffer.width)
                        continue;

                    uint8_t alpha = src_row[col]; // 0..64 from GGO_GRAY8_BITMAP
                    if (alpha > 0)
                        dst_row[px] = blend_pixel(dst_row[px], color, alpha);
                }
            }
        }

        pen_x += font_state.char_width;
    }
}

void draw_char_clipped(int x, int y, char c, uint32_t color, Rect clip) {
    unsigned char ch = (unsigned char)c;
    if (ch < 32 || ch > 126)
        return;

    struct Glyph *g = &font_state.glyphs[ch];
    if (!g->bitmap)
        return;

    int dst_x0 = x + g->offset_x;
    int dst_y0 = y + g->offset_y;

    // Intersect clip rect with framebuffer bounds
    int clip_x0 = max_int(0, clip.x);
    int clip_y0 = max_int(0, clip.y);
    int clip_x1 = min_int(frameBuffer.width,  clip.x + clip.w);
    int clip_y1 = min_int(frameBuffer.height, clip.y + clip.h);

    // Clamp glyph destination rect to the clip box
    int start_x = max_int(dst_x0, clip_x0);
    int start_y = max_int(dst_y0, clip_y0);
    int end_x   = min_int(dst_x0 + g->width,  clip_x1);
    int end_y   = min_int(dst_y0 + g->height, clip_y1);

    // Completely outside the clip rect
    if (start_x >= end_x || start_y >= end_y)
        return;

    for (int py = start_y; py < end_y; py++) {
        uint8_t  *src_row = g->bitmap + (py - dst_y0) * g->pitch;
        uint32_t *dst_row = frameBuffer.pixels + py * frameBuffer.width;

        for (int px = start_x; px < end_x; px++) {
            uint8_t alpha = src_row[px - dst_x0];
            if (alpha > 0)
                dst_row[px] = blend_pixel(dst_row[px], color, alpha);
        }
    }
}

void draw_text_clipped(int x, int y, const char *str, uint32_t color, Rect clip) {
    int pen_x = x;
    int clip_x1 = clip.x + clip.w;

    for (const char *p = str; *p; p++) {
        if (pen_x >= clip_x1)
            break; // Stop early once past the right edge of clip

        draw_char_clipped(pen_x, y, *p, color, clip);
        pen_x += font_state.char_width;
    }
}

BOOL scrollbarIdDoesCapture(int id) {
    switch (id) {
        case DragId_Explorer_VerticalScroll:
            return false;
        case DragId_Editor_VerticalScroll:
            return true;
        case DragId_Editor_HorizontalScroll:
            return true;
        default:
            return false;
    }
}

void ui_vscrollbar(int id, Rect track, int app_content_h, int viewport_h, int scrollTop) {
    draw_rect(track, 0x002B2B2B);

    ScrollbarThumbInfo info = calc_vscrollbar_thumb(track, app_content_h, viewport_h, scrollTop);
    if (!info.valid)
        return;

    bool hovered_thumb = point_in_rect_aaa(info.thumb);
    uint32_t thumb_color = (ui.mouse.dragId == id) ? 0x006E6E6E :
                           (hovered_thumb)      ? 0x005A5A5A : 0x00424242;

    draw_rect(info.thumb, thumb_color);
}

void ui_hscrollbar(int id, Rect track, int content_w, int viewport_w, int *scrollLeft) {
    draw_rect(track, 0x002B2B2B);

    ScrollbarThumbInfo info = calc_hscrollbar_thumb(track, content_w, viewport_w, scrollLeft);
    if (!info.valid)
        return;

    bool hovered_thumb = point_in_rect_aaa(info.thumb);
    uint32_t thumb_color = (ui.mouse.dragId == id) ? 0x006E6E6E :
                           (hovered_thumb)      ? 0x005A5A5A : 0x00424242;

    draw_rect(info.thumb, thumb_color);
}

bool vscrollbar_handle_mouse(int id, UINT msg, Rect track, int app_content_h, int viewport_h, int *scrollTop, uint32_t dirty_flag, Rect dirty_region, HWND hwnd) {
    ScrollbarThumbInfo info = calc_vscrollbar_thumb(track, app_content_h, viewport_h, *scrollTop);
    if (!info.valid)
        return false;

    if (msg == WM_LBUTTONDOWN && point_in_rect(ui.mouse.mouseX, ui.mouse.mouseY, track)) {
        if (scrollbarIdDoesCapture(id)) {
            SetCapture(hwnd);
        }

        ui.mouse.dragId = id;
        ui.mouse.currentDragMode = DragMode_Scrollbar;
        ui.mouse.dragOffset = point_in_rect(ui.mouse.mouseX, ui.mouse.mouseY, info.thumb) ? (ui.mouse.mouseY - info.thumb.y) : (info.thumb.h / 2);

        if (info.scrollable_track > 0) {
            int new_thumb_y = clamp_int(ui.mouse.mouseY - ui.mouse.dragOffset, track.y, track.y + info.scrollable_track);
            *scrollTop = (int)(((long long)(new_thumb_y - track.y) * info.max_scroll) / info.scrollable_track);
        }
        mark_dirty(dirty_flag, dirty_region);
        return true;
    }

    if (msg == WM_MOUSEMOVE && ui.mouse.dragId == id && info.scrollable_track > 0) {
        int new_thumb_y = clamp_int(ui.mouse.mouseY - ui.mouse.dragOffset, track.y, track.y + info.scrollable_track);
        int new_scroll  = (int)(((long long)(new_thumb_y - track.y) * info.max_scroll) / info.scrollable_track);
        if (new_scroll != *scrollTop) {
            *scrollTop = new_scroll;
            mark_dirty(dirty_flag, dirty_region);
            return true;
        }
    }

    if (msg == WM_LBUTTONUP && ui.mouse.dragId == id) {
        if (scrollbarIdDoesCapture(id)) {
            ReleaseCapture();
        }
        
        ui.mouse.dragId = 0;
        ui.mouse.currentDragMode = DragMode_None;
        mark_dirty(dirty_flag, dirty_region);
        return true;
    }

    return false;
}

bool hscrollbar_handle_mouse(int id, UINT msg, Rect track, int content_w, int viewport_w, int *scrollLeft, uint32_t dirty_flag, Rect dirty_region, HWND hwnd) {
    ScrollbarThumbInfo info = calc_hscrollbar_thumb(track, content_w, viewport_w, scrollLeft);
    if (!info.valid)
        return false;

    if (msg == WM_LBUTTONDOWN && point_in_rect(ui.mouse.mouseX, ui.mouse.mouseY, track)) {
        if (scrollbarIdDoesCapture(id)) {
            SetCapture(hwnd);
        }

        ui.mouse.dragId = id;
        ui.mouse.currentDragMode = DragMode_Scrollbar;
        ui.mouse.dragOffset = point_in_rect(ui.mouse.mouseX, ui.mouse.mouseY, info.thumb) ? (ui.mouse.mouseX - info.thumb.x) : (info.thumb.w / 2);

        if (info.scrollable_track > 0) {
            int new_thumb_x = clamp_int(ui.mouse.mouseX - ui.mouse.dragOffset, track.x, track.x + info.scrollable_track);
            *scrollLeft = (int)(((long long)(new_thumb_x - track.x) * info.max_scroll) / info.scrollable_track);
        }
        mark_dirty(dirty_flag, dirty_region);
        return true;
    }

    if (msg == WM_MOUSEMOVE && ui.mouse.dragId == id && info.scrollable_track > 0) {
        int new_thumb_x = clamp_int(ui.mouse.mouseX - ui.mouse.dragOffset, track.x, track.x + info.scrollable_track);
        int new_scroll  = (int)(((long long)(new_thumb_x - track.x) * info.max_scroll) / info.scrollable_track);
        if (new_scroll != *scrollLeft) {
            *scrollLeft = new_scroll;
            mark_dirty(dirty_flag, dirty_region);
            return true;
        }
    }

    if (msg == WM_LBUTTONUP && ui.mouse.dragId == id) {
        if (scrollbarIdDoesCapture(id)) {
            ReleaseCapture();
        }

        ui.mouse.dragId = 0;
        ui.mouse.currentDragMode = DragMode_None;
        mark_dirty(dirty_flag, dirty_region);
    }

    return false;
}

void headerLButtonDown(HWND hwnd) {
    if (point_in_rect_aaa(ui.layout.header.checkboxToggleExplorer)) {
        ui.showExplorer = !ui.showExplorer;
        layout(); // Recalculates text & sets DirtyKind_All
    }
    else if (point_in_rect_aaa(ui.layout.header.buttonOpenFolder)) {
        char folder_path[MAX_PATH];
        if (open_folder_dialog(hwnd, folder_path, sizeof(folder_path))) {
            SetWindowTextA(hwnd, folder_path);
            explorer_open_folder(folder_path);
            mark_dirty(DirtyKind_Explorer, ui.layout.explorer.area);
        }
    }
}

void setHeaderAsFocusContext(void) {
    if (ui.focus.focusContextKind == FocusContextKind_Header)
        return;
    
    ui.focus.focusContextKind = FocusContextKind_Header;
    ui.focus.focusTarget = 0;
    mark_dirty(DirtyKind_Focus, ui.layout.app_area);
}

void footerLButtonDown(HWND hwnd) {
    
}

void setFooterAsFocusContext(void) {
    if (ui.focus.focusContextKind == FocusContextKind_Footer)
        return;
    
    ui.focus.focusContextKind = FocusContextKind_Footer;
    ui.focus.focusTarget = 0;
    mark_dirty(DirtyKind_Focus, ui.layout.app_area);
}

void headerMouseMove() {

}

void headerLayout(void) {
    ui.layout.header.area = (Rect){0, 0, frameBuffer.width, HEADER_HEIGHT};
    ui.layout.header.buttonSettings = (Rect){6, 5, 76, 24};
    ui.layout.header.checkboxToggleExplorer = (Rect){98, 5, 130, 24};
    ui.layout.header.buttonOpenFolder = (Rect){242, 5, 86, 24};
}

void headerRender(void) {
    draw_rect(ui.layout.header.area, 0x00252526);
    ui_button(ui.layout.header.buttonSettings, "Settings");
    draw_rect((Rect){90, 6, 1, 22}, 0x00555555); // Divider
    ui_checkbox(ui.layout.header.checkboxToggleExplorer, "ShowExplorer", &ui.showExplorer);
    draw_rect((Rect){234, 6, 1, 22}, 0x00555555); // Divider
    ui_button(ui.layout.header.buttonOpenFolder, "OpFoOrWo");
}

void headerRender_explicitlyFocused(void) {
    draw_rect_outline(ui.layout.header.area, 0x00D946EF, 2);
}

void footerLayout(void) {
    ui.layout.footer.area = (Rect){0, frameBuffer.height - FOOTER_HEIGHT, frameBuffer.width, FOOTER_HEIGHT};
}

void footerRender(void) {
    draw_rect(ui.layout.footer.area, 0x00181818);
    char status_text[128];
    snprintf(status_text, sizeof(status_text), "(%d, %d) | (%d) | (0) | (0)",
            editor.cursor.line + 1, editor.cursor.column + 1, editor.linesCount);
    draw_text(ui.layout.footer.area.x + 8, ui.layout.footer.area.y + 3, status_text, 0x00CCCCCC);
}

void footerRender_explicitlyFocused(void) {
    draw_rect_outline(ui.layout.footer.area, 0x00D946EF, 2);
}

void uiInit(void) {
    ui.mouse.cursorIcons.cursorArrow  = LoadCursorA(NULL, IDC_ARROW);
    ui.mouse.cursorIcons.cursorIbeam  = LoadCursorA(NULL, IDC_IBEAM);
    ui.mouse.cursorIcons.cursorSizewe = LoadCursorA(NULL, IDC_SIZEWE);
}
