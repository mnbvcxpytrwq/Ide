// ui.h
#pragma once
#include <windows.h>
#include <stdint.h>
#include <stdbool.h>

#define TOOLBAR_HEIGHT 34
#define STATUS_HEIGHT 24
#define SCROLLBAR_SIZE 12

typedef enum {
    DIRTY_NONE      = 0,
    // TODO: DIRTY_CURSOR needs to ONLY redraw the cursor (make sure you update the corresponding dirty rects as well later on)
    DIRTY_CURSOR    = 1 << 0, // Cursor moved or blinked (repaint old & new cursor lines only)
    DIRTY_LINE      = 1 << 1, // Single line edited (typing/backspace on 1 line)
    DIRTY_EDITOR    = 1 << 2, // Scroll, multi-line edit, or file open (gutter + text + scrollbars)
    DIRTY_STATUS    = 1 << 3, // Cursor pos or line count changed
    DIRTY_TOOLBAR   = 1 << 4, // Button hover/click or explorer toggle
    DIRTY_EXPLORER  = 1 << 5, // Explorer scroll or folder change
    DIRTY_FOCUS  = 1 << 6,
    DIRTY_ALL       = 0xFFFFFFFF // Window resize, theme switch, or initial startup
} DirtyFlags;

typedef struct {
    int x, y, w, h;
} Rect;

typedef struct {
    Rect toolbar;
    Rect btn_settings;
    Rect chk_explorer;
    Rect btn_open_folder;
    Rect btn_action2;
    
    int content_y;
    int content_h;
    int editor_x;
    
    Rect explorer_list;
    Rect explorer_vscroll;
    
    Rect gutter;
    Rect editor_view;
    Rect editor_vscroll;
    Rect editor_hscroll;
    Rect status_bar;
    
    Rect app_area;
    Rect editor_area;
    Rect explorer_area;

    size_t exp_list_h;
    size_t exp_content_h;

    size_t ed_content_h;
    size_t ed_content_w;
} EditorLayout;

typedef enum {
    FOCUS_HEADER,
    FOCUS_EXPLORER,
    FOCUS_EDITOR
} FocusContext_;

typedef struct {
    FocusContext_ focusContext;
    /// @brief any meaning the 'FocusContext_' decides upon.
    int focusTarget;
} Focus;

typedef struct {
    HWND hwnd;
    bool show_explorer;
    int explorer_width;
    int mouse_x, mouse_y;
    bool mouse_down;
    bool mouse_clicked; // True for 1 frame on WM_LBUTTONDOWN
    int active_id;     // ID of widget currently being dragged (0 = none)
    int drag_offset;   // Mouse Y offset inside the thumb when drag started
    DirtyFlags dirtyFlags;
    Rect dirtyRect;
    EditorLayout layout;
    Focus focus;
} UIState;

extern UIState ui;

typedef enum {
    DRAG_EXPLORER_VSCROLL = 1,
    DRAG_EDITOR_VSCROLL = 2,
    DRAG_EDITOR_HSCROLL = 3,
} DRAG_IDS;

typedef struct {
    bool valid;
    int max_scroll;
    int scrollable_track;
    Rect thumb;
} ScrollbarThumbInfo;

void draw_rect(Rect r, uint32_t color);
void draw_rect_clipped(Rect r, uint32_t color, Rect clip);
void draw_rect_outline(Rect r, uint32_t color, int thickness);
void draw_text(int x, int y, const char *str, uint32_t color);
void draw_text_clipped(int x, int y, const char *str, uint32_t color, Rect clip);
void draw_char_clipped(int x, int y, char c, uint32_t color, Rect clip);
bool ui_button(Rect r, const char *label);
bool ui_checkbox(Rect r, const char *label, bool *checked);

void ui_vscrollbar(int id, Rect track, int content_h, int viewport_h, int scroll_top);
void ui_hscrollbar(int id, Rect track, int content_w, int viewport_w, int *scroll_left);

void dirty_so_draw_toolbar(void);

/// @brief Returns true if scroll_top changed. Consider passing 'hwnd' as 'NULL' if unavailable.
bool vscrollbar_handle_mouse(int id, UINT msg, int mx, int my, Rect track, int content_h, int viewport_h, int *scroll_top, uint32_t dirty_flag, Rect dirty_region, HWND hwnd);
/// @brief Returns true if scroll_top changed. Consider passing 'hwnd' as 'NULL' if unavailable.
bool hscrollbar_handle_mouse(int id, UINT msg, int mx, int my, Rect track, int content_w, int viewport_w, int *scroll_left, uint32_t dirty_flag, Rect dirty_region, HWND hwnd);

void renderHeaderFocused(void);
void headerLButtonDown(HWND hwnd);
void setHeaderAsFocusContext(void);

void headerMouseMove();

void headerRender(void);
void headerLayout(void);
