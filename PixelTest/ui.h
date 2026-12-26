// ui.h
#pragma once
#include <windows.h>
#include <stdint.h>
#include <stdbool.h>

#define HEADER_HEIGHT 34
#define FOOTER_HEIGHT 24
#define SCROLLBAR_SIZE 12

typedef enum DirtyKind {
    DirtyKind_None = 0,
    // TODO: DirtyKind_Cursor needs to ONLY redraw the cursor (make sure you update the corresponding dirty rects as well later on)
    DirtyKind_Cursor = 1 << 0, // Cursor moved or blinked (repaint old & new cursor lines only)
    DirtyKind_Line = 1 << 1, // Single line edited (typing/backspace on 1 line)
    DirtyKind_Editor = 1 << 2, // Scroll, multi-line edit, or file open (gutter + text + scrollbars)
    DirtyKind_Status = 1 << 3, // Cursor pos or line count changed
    DirtyKind_Header = 1 << 4, // Button hover/click or explorer toggle
    DirtyKind_Footer = 1 << 5, // Button hover/click or explorer toggle
    DirtyKind_Explorer = 1 << 6, // Explorer scroll or folder change
    DirtyKind_Focus = 1 << 7,
    DirtyKind_All = 0xFFFFFFFF // Window resize, theme switch, or initial startup
} DirtyKind;

typedef struct Rect {
    int x, y, w, h;
} Rect;

typedef struct HeaderIsland {
    Rect area;
    Rect buttonSettings;
    Rect checkboxToggleExplorer;
    Rect buttonOpenFolder;
} HeaderIsland;

typedef struct ExplorerIsland {
    Rect area;
    Rect listRect;
    Rect verticalScroll;

    size_t listHeight;
    size_t contentHeight;
} ExplorerIsland;

typedef struct EditorIsland {
    Rect area;
    Rect gutter;
    /// @brief TODO: What is the difference between 'gutter' and 'gutterCLIP' it seems they're equalish. Maybe difference is I see two differences I think idk it doesn't matter right now
    Rect gutterCLIP;
    Rect text;
    Rect verticalScroll;
    Rect horizontalScroll;

    int x;
    size_t contentHeight;
    size_t contentWidth;
} EditorIsland;

typedef struct FooterIsland {
    Rect area;
} FooterIsland;

typedef struct EditorLayout {
    HeaderIsland header;
    EditorIsland editor;
    ExplorerIsland explorer;
    FooterIsland footer;
    
    int app_content_y;
    int app_content_h;
    
    Rect app_area;
} EditorLayout;

typedef enum FocusContextKind {
    FocusContextKind_Header,
    FocusContextKind_Footer,
    FocusContextKind_Explorer,
    FocusContextKind_Editor
} FocusContextKind;

typedef struct Focus {
    FocusContextKind focusContextKind;
    /// @brief any meaning the 'FocusContextKind' decides upon.
    int focusTarget;
} Focus;

typedef struct CursorIcons {
    HCURSOR cursorArrow;
    HCURSOR cursorIbeam;
    HCURSOR cursorSizewe;
} CursorIcons;

// Track if the user is actively dragging something (scrollbar, splitter, text selection)
typedef enum DragMode {
    DragMode_None = 0,
    DragMode_Text,
    DragMode_Splitter,
    DragMode_Scrollbar
} DragMode;

typedef enum DragId {
    DragId_Explorer_VerticalScroll = 1,
    DragId_Editor_VerticalScroll = 2,
    DragId_Editor_HorizontalScroll = 3,
    DragId_Editor_Text = 4,
} DragId;

typedef struct UICursor {
    int mouseX;
    int mouseY;
    bool mouseDown;
    // True for 1 frame on WM_LBUTTONDOWN
    bool mouseClicked;
    DWORD lastClickTime;
    int lastClickX;
    int lastClickY;
    int clickCount;
    int detailRank;
    // this determines the cursor icon
    DragMode currentDragMode;
    // ID of widget currently being dragged (0 = none)
    DragId dragId;
    // Mouse Y offset inside the thumb when drag started
    int dragOffset;
    CursorIcons cursorIcons;
} UICursor;

typedef struct UIState {
    HWND hwnd;
    bool showExplorer;
    int explorerWidth;
    UICursor mouse;
    DirtyKind dirtyFlags;
    Rect dirtyRect;
    EditorLayout layout;
    Focus focus;
} UIState;

extern UIState ui;

typedef struct ScrollbarThumbInfo {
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

void ui_vscrollbar(int id, Rect track, int app_content_h, int viewport_h, int scrollTop);
void ui_hscrollbar(int id, Rect track, int content_w, int viewport_w, int *scrollLeft);

/// @brief Returns true if scrollTop changed. Consider passing 'hwnd' as 'NULL' if unavailable.
bool vscrollbar_handle_mouse(int id, UINT msg, Rect track, int app_content_h, int viewport_h, int *scrollTop, uint32_t dirty_flag, Rect dirty_region, HWND hwnd);
/// @brief Returns true if scrollTop changed. Consider passing 'hwnd' as 'NULL' if unavailable.
bool hscrollbar_handle_mouse(int id, UINT msg, Rect track, int content_w, int viewport_w, int *scrollLeft, uint32_t dirty_flag, Rect dirty_region, HWND hwnd);

void headerLayout(void);
void headerRender(void);
void headerRender_explicitlyFocused(void);
void setHeaderAsFocusContext(void);
void headerLButtonDown(HWND hwnd);
void headerMouseMove();

void footerLayout(void);
void footerRender(void);
void footerRender_explicitlyFocused(void);
void setFooterAsFocusContext(void);
void footerLButtonDown(HWND hwnd);

void uiInit(void);
