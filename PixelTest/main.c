// Note to self: most recent cmd build arguments were 'gcc main.c -o app.exe -lgdi32 -luser32 -lcomdlg32'
// Note to self: most recent cmd run arguments were '.\app.exe'

#include <windows.h>
#include <windowsx.h>
#include <stdint.h>
#include <dwmapi.h> // Link with -ldwmapi in tasks.json
#include "editor.h"
#include "fonts.h"
#include "frameBuffer.h"
#include "util.h"
#include "explorer.h"
#include "ui.h"
#include "settings.h"
#include "file_dialog.h"
#include "math.h"

BOOL dark = TRUE;

static int running = 1;

void update_layout(void)
{
    const int toolbar_h = 34;
    const int status_h  = 24;
    const int sb_size   = 12;

    ui.layout.toolbar         = (Rect){0, 0, fb.width, toolbar_h};
    ui.layout.btn_settings    = (Rect){6, 5, 76, 24};
    ui.layout.chk_explorer    = (Rect){98, 5, 130, 24};
    ui.layout.btn_open_folder = (Rect){242, 5, 86, 24};
    ui.layout.btn_action2     = (Rect){336, 5, 86, 24};

    int content_y = toolbar_h;
    int content_h = fb.height - toolbar_h - status_h;
    int editor_x  = 0;

    if (ui.show_explorer)
    {
        ui.layout.explorer_list    = (Rect){0, content_y, ui.explorer_width - sb_size, content_h};
        ui.layout.explorer_vscroll = (Rect){ui.explorer_width - sb_size, content_y, sb_size, content_h - sb_size};
        editor_x = ui.explorer_width;
    }

    int gutter_w = get_gutter_width();
    ui.layout.gutter         = (Rect){editor_x, content_y, gutter_w, content_h - sb_size};
    ui.layout.editor_view    = (Rect){editor_x + gutter_w, content_y, fb.width - (editor_x + gutter_w) - sb_size, content_h - sb_size};
    ui.layout.editor_vscroll = (Rect){fb.width - sb_size, content_y, sb_size, content_h - sb_size};
    ui.layout.editor_hscroll = (Rect){editor_x, content_y + content_h - sb_size, fb.width - editor_x - sb_size, sb_size};
    ui.layout.status_bar     = (Rect){0, fb.height - status_h, fb.width, status_h};

    // Update virtual line buffer only when editor_view height changes
    if (ui.layout.editor_view.h > 0 && ui.layout.editor_view.h != editor.lastSeenEditorViewH)
    {
        editor.lastSeenEditorViewH = ui.layout.editor_view.h;
        editor.virtualCount = (ui.layout.editor_view.h + font_state.line_height - 1) / font_state.line_height;
        free(editor.cachedLines);
        editor.cachedLines = calloc(editor.virtualCount, sizeof(CachedLine));
    }

    ui.layout.editor_area = (Rect){
        ui.layout.gutter.x,
        ui.layout.gutter.y,
        fb.width - ui.layout.gutter.x,
        ui.layout.gutter.h + ui.layout.editor_hscroll.h
    };

    ui.layout.ed_content_h = editor.line_ends_count * font_state.line_height;
    ui.layout.ed_content_w = editor.max_line_length * font_state.char_width;

    ui.layout.explorer_area = (Rect){
        0,
        ui.layout.explorer_list.y,
        ui.explorer_width,
        ui.layout.explorer_list.h
    };

    ui.layout.exp_list_h = ui.layout.explorer_vscroll.h - (font_state.line_height + 4);
    ui.layout.exp_content_h = explorer.count * font_state.line_height;

    if (ui.layout.editor_view.h != editor.lastSeenEditorViewH) {
        editor.lastSeenEditorViewH = ui.layout.editor_view.h;
        free_cached_lines();
        //editor.virtualCount = ((ui.layout.editor_view.h + font_state.line_height - 1) / font_state.line_height) + 1;
        editor.virtualCount = ceil((double)ui.layout.editor_view.h / font_state.line_height);
        editor.cachedLines = calloc(editor.virtualCount, sizeof(CachedLine));
    }
    if (ui.layout.editor_view.w != editor.lastSeenEditorViewW) {
        editor.lastSeenEditorViewW = ui.layout.editor_view.w;
        editor.visible_cols = (ui.layout.editor_view.w / font_state.char_width) + 2;
    }

    mark_dirty(DIRTY_ALL, (Rect){0, 0, fb.width, fb.height});
}

/// 1. Missing Status Bar Redraw (DIRTY_STATUS)
/// - In WindowProc, clicking in the editor calls mark_dirty(DIRTY_STATUS, ui.layout.status_bar);, yet render_frame never checks dirty & (DIRTY_ALL | DIRTY_STATUS) or calls a dirty_so_draw_status_bar() function.
/// - Because ui.dirtyFlags is wiped to DIRTY_NONE at the top of render_frame, DIRTY_STATUS is discarded without ever drawing the status bar.
/// 
/// 2. Missing Cursor Redraw Flag (DIRTY_CURSOR)
/// - If DIRTY_CURSOR is a separate flag from DIRTY_EDITOR (as seen in your commented-out ui.dirtyFlags |= (DIRTY_CURSOR | DIRTY_STATUS) in WindowProc), render_frame currently ignores DIRTY_CURSOR unless DIRTY_EDITOR or DIRTY_ALL is also set.
///
/// 
/// 3. ui.mouse_clicked Is Only Cleared When Something Is Dirty
/// - Because render_frame() returns early if ui.dirtyFlags == DIRTY_NONE, a click on a non-interactive area that doesn't call mark_dirty(...) leaves ui.mouse_clicked == true lingering until the next dirty frame.
/// - If dirty_so_draw_toolbar() or dirty_so_draw_explorer() checks ui.mouse_clicked for button hit-testing, a stale click could fire later when the mouse moves over a button and triggers a redraw. Clear ui.mouse_clicked = false; unconditionally at the end of the frame in WinMain (after render_frame()), or ensure every click path clears it.
///
/// 4. Toolbar Button Hit-Testing Coupled to Rendering
/// - If dirty_so_draw_toolbar() handles click actions based on ui.mouse_clicked (implied by your comment // Must happen AFTER buttons are checked!), clicking a toolbar button will only trigger its action if something already marked DIRTY_TOOLBAR or DIRTY_ALL on WM_LBUTTONDOWN.
///
void render_frame(void)
{
    if (!fb.pixels || ui.dirtyFlags == DIRTY_NONE)
        return;

    uint32_t dirty = ui.dirtyFlags;
    ui.dirtyFlags = DIRTY_NONE; // Reset immediately

    if (dirty & (DIRTY_ALL | DIRTY_TOOLBAR)) // mark_dirty(DIRTY_TOOLBAR, layout.toolbar);
        dirty_so_draw_toolbar();

    if (ui.show_explorer && (dirty & (DIRTY_ALL | DIRTY_EXPLORER)))
        dirty_so_draw_explorer();

    if (dirty & (DIRTY_ALL | DIRTY_EDITOR | DIRTY_CURSOR))
        dirty_so_draw_editor();

    ui.mouse_clicked = false; // Must happen AFTER buttons are checked!

    if (dirty & (DIRTY_FOCUS))
    {
        switch (ui.focus.focusContext)
        {
            case FOCUS_HEADER:
                renderHeaderFocused();
                break;
            case FOCUS_EXPLORER:
                renderExplorerFocused();
                break;
            case FOCUS_EDITOR:
                renderEditorFocused();
                break;
        }
    }
}

/// present_dirty_rect has a classic GDI StretchDIBits Y-origin bug for top-down DIBs.
///
/// When biHeight is negative (a top-down DIB), GDI treats YSrc as top-down (distance from the top edge of the DIB), not bottom-up. Passing src_y = fb.height - (y + h) flips the vertical source slice upside-down relative to the window—blitting the bottom of the framebuffer when you invalidate the top (such as the toolbar or top lines), and vice versa.
///
/// What to Change
///
/// Pass y directly as YSrc instead of fb.height - (y + h):
/// ```c
/// // Top-down DIB (negative biHeight) uses top-down YSrc in StretchDIBits
/// StretchDIBits(
///     hdc,
///     x, y, w, h,
///     x, y, w, h,
///     fb.pixels, &fb.bitmap_info,
///     DIB_RGB_COLORS, SRCCOPY
/// );
/// ```
///
/// (Note: When y == 0 and h == fb.height—such as during a full-window WM_PAINT—fb.height - (0 + fb.height) happened to equal 0, which masked the bug on full redraws while breaking every partial dirty-rect blit!)
///
//void present_dirty_rect(HDC hdc, Rect r)
//{
//    if (!fb.pixels || r.w <= 0 || r.h <= 0)
//        return;
//
//    // Clamp to framebuffer bounds
//    int x = max_int(0, r.x);
//    int y = max_int(0, r.y);
//    int w = min_int(fb.width - x, r.w - (x - r.x));
//    int h = min_int(fb.height - y, r.h - (y - r.y));
//    if (w <= 0 || h <= 0)
//        return;
//
//    //// Top-down DIB (negative biHeight) still expects bottom-up YSrc in StretchDIBits
//    //int src_y = fb.height - (y + h);
//    int src_y = y;
//
//    /*
//    Google AI: Use int src_y = fb.height - (y + h); with positive h (or src_y = y with negative -h).
//    */
//
//    StretchDIBits(
//        hdc,
//        x, y, w, h,
//        x, src_y, w, h,
//        fb.pixels, &fb.bitmap_info,
//        DIB_RGB_COLORS, SRCCOPY
//    );
//}

void present_dirty_rect(HDC hdc, Rect r)
{
    if (!fb.pixels || r.w <= 0 || r.h <= 0)
        return;

    int x = max_int(0, r.x);
    int y = max_int(0, r.y);
    int w = min_int(fb.width - x, r.w - (x - r.x));
    int h = min_int(fb.height - y, r.h - (y - r.y));
    if (w <= 0 || h <= 0)
        return;

    // Ensure BITMAPINFOHEADER matches current framebuffer dimensions
    int dib_height = abs(fb.bitmap_info.bmiHeader.biHeight);
    int src_y = dib_height - (y + h);


    /*
    Google AI:

    ...

    2. Switch to SetDIBitsToDevice (Faster & Cleaner for 1:1 Pixel Blits)

    Since you are blitting 1:1 pixels with zero stretching (nDestWidth == nSrcWidth and nDestHeight == nSrcHeight),
    SetDIBitsToDevice avoids StretchDIBits's scaling pipeline and sub-rect top-down quirks...

    ...
    */

    SetDIBitsToDevice(
        hdc,
        x, y,               // Dest top-left
        w, h,               // Width & height
        x, src_y,           // Source lower-left in DIB space
        0,                  // First scan line in array
        dib_height,         // Total scan lines in DIB
        fb.pixels,
        &fb.bitmap_info,
        DIB_RGB_COLORS
    );
}

LRESULT WindowProc_CLOSE_DESTROY()
{
    running = 0;
    PostQuitMessage(0);
    return 0;
}

LRESULT WindowProc_SIZE(LPARAM lParam)
{
    resize_framebuffer(LOWORD(lParam), HIWORD(lParam));
    update_layout();
    return 0;
}

LRESULT WindowProc_KEYDOWN(WPARAM wParam)
{
    bool ctrl  = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    bool shift = (GetKeyState(VK_SHIFT)   & 0x8000) != 0;

    switch (ui.focus.focusContext)
    {
        case FOCUS_EDITOR:
            return editorKeyDown(wParam, ctrl);
        case FOCUS_EXPLORER:
            break;
        case FOCUS_HEADER:
            break;
    }

    return 0;
}

LRESULT WindowProc_MOUSEWHEEL(WPARAM wParam)
{
    int wheel_delta = GET_WHEEL_DELTA_WPARAM(wParam);
    int scroll_step = (wheel_delta / WHEEL_DELTA) * (font_state.line_height * 3);
    int viewport_h  = fb.height - 70; // Subtract toolbar (34) + status bar (24) + bottom scrollbar (12)

    if (ui.show_explorer && ui.mouse_x < ui.explorer_width)
    {
        explorer.scroll_top -= scroll_step;

        int explorer_list_h = viewport_h - (font_state.line_height + 4); // Subtract "+Folder" header
        int max_scroll = (explorer.count * font_state.line_height) - explorer_list_h + font_state.line_height;
        if (max_scroll < 0) max_scroll = 0;
        if (explorer.scroll_top < 0) explorer.scroll_top = 0;
        if (explorer.scroll_top > max_scroll) explorer.scroll_top = max_scroll;

        mark_dirty(DIRTY_EXPLORER, ui.layout.explorer_area);
    }
    else
    {
        editor.scroll_top -= scroll_step;

        int max_scroll = (editor.line_ends_count * font_state.line_height) - viewport_h + font_state.line_height;
        if (max_scroll < 0) max_scroll = 0;
        if (editor.scroll_top < 0) editor.scroll_top = 0;
        if (editor.scroll_top > max_scroll) editor.scroll_top = max_scroll;

        //ui.dirtyFlags |= DIRTY_EDITOR;
        mark_dirty(DIRTY_EDITOR, ui.layout.editor_area);
    }

    scroll_determine_scrolled_into_view();
    return 0;
}

LRESULT WindowProc_CHAR(WPARAM wParam)
{
    switch (ui.focus.focusContext) {
        case FOCUS_EDITOR:
            return editorEventChar(wParam);
    }
    return 0;
}

LRESULT WindowProc_MOUSEMOVE_activeId(UINT msg)
{
    switch (ui.active_id)
    {
        case DRAG_EXPLORER_VSCROLL:
            if (ui.show_explorer) {
                vscrollbar_handle_mouse(DRAG_EXPLORER_VSCROLL, msg, ui.mouse_x, ui.mouse_y, ui.layout.explorer_vscroll, ui.layout.exp_content_h, ui.layout.exp_list_h, &explorer.scroll_top, DIRTY_EXPLORER, ui.layout.explorer_area, NULL /*hwnd*/);
            }
            return 0;
        case DRAG_EDITOR_VSCROLL:
            if (vscrollbar_handle_mouse(DRAG_EDITOR_VSCROLL, msg, ui.mouse_x, ui.mouse_y, ui.layout.editor_vscroll, ui.layout.ed_content_h, ui.layout.editor_view.h, &editor.scroll_top, DIRTY_EDITOR, ui.layout.editor_area, NULL /*hwnd*/)) {
                scroll_determine_scrolled_into_view();
            }
            return 0;
        case DRAG_EDITOR_HSCROLL:
            hscrollbar_handle_mouse(DRAG_EDITOR_HSCROLL, msg, ui.mouse_x, ui.mouse_y, ui.layout.editor_hscroll, ui.layout.ed_content_w, ui.layout.editor_view.w, &editor.scroll_left, DIRTY_EDITOR, ui.layout.editor_area, NULL /*hwnd*/);
            return 0;
    }
}

LRESULT WindowProc_MOUSEMOVE_NOactiveIdNO()
{
    if (point_in_rect_aaa(ui.layout.editor_area))
    {
        editorMouseMove();
    }
    else if (point_in_rect_aaa(ui.layout.explorer_area))
    {
        explorerMouseMove();
    }
    else
    {
        headerMouseMove();
    }

    return 0;
}

LRESULT WindowProc_MOUSEMOVE(UINT msg, LPARAM lParam)
{
    ui.mouse_x = GET_X_LPARAM(lParam);
    ui.mouse_y = GET_Y_LPARAM(lParam);

    if (ui.active_id)
    {
        return WindowProc_MOUSEMOVE_activeId(msg);
    }
    else
    {
        return WindowProc_MOUSEMOVE_NOactiveIdNO(msg);
    }
}

LRESULT WindowProc_LBUTTONDOWN(HWND hwnd, UINT msg, LPARAM lParam)
{
    ui.mouse_x = GET_X_LPARAM(lParam); // AKA?: (int)(short)LOWORD(lParam);
    ui.mouse_y = GET_Y_LPARAM(lParam); // AKA?: (int)(short)HIWORD(lParam);
    ui.mouse_down = true;
    ui.mouse_clicked = true;

    if (point_in_rect_aaa(ui.layout.editor_area))
    {
        setEditorAsFocusContext();
        editorLButtonDown(hwnd, msg);
    }
    else if (point_in_rect_aaa(ui.layout.explorer_area))
    {
        setExplorerAsFocusContext();
        explorerLButtonDown(msg);
    }
    else
    {
        setHeaderAsFocusContext();
        headerLButtonDown(hwnd);
    }
    
    return 0;
}

LRESULT WindowProc_LBUTTONUP(UINT msg)
{
    if (ui.active_id)
    {
        if (vscrollbar_handle_mouse(DRAG_EDITOR_VSCROLL, msg, ui.mouse_x, ui.mouse_y, ui.layout.editor_vscroll, ui.layout.ed_content_h, ui.layout.editor_view.h, &editor.scroll_top, DIRTY_EDITOR, ui.layout.editor_area, NULL /*hwnd*/))
        {
            //scroll_determine_scrolled_into_view();
        }
        hscrollbar_handle_mouse(DRAG_EDITOR_HSCROLL, msg, ui.mouse_x, ui.mouse_y, ui.layout.editor_hscroll, ui.layout.ed_content_w, ui.layout.editor_view.w, &editor.scroll_left, DIRTY_EDITOR, ui.layout.editor_area, NULL /*hwnd*/);

        if (ui.show_explorer)
        {
            vscrollbar_handle_mouse(DRAG_EXPLORER_VSCROLL, msg, ui.mouse_x, ui.mouse_y, ui.layout.explorer_vscroll, ui.layout.exp_content_h, ui.layout.exp_list_h, &explorer.scroll_top, DIRTY_EXPLORER, ui.layout.explorer_area, NULL /*hwnd*/);
        }
    }

    // l-button-up still runs nonId after handling the id (contrary to l-button-down)
    if (ui.active_id != 0)
    {
        ReleaseCapture();
        ui.active_id = 0;
    }
    
    ui.mouse_down = false;
    return 0;
}

LRESULT WindowProc_PAINT(HWND hwnd, UINT msg)
{
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hwnd, &ps);
    Rect paint_rect = {
        ps.rcPaint.left,
        ps.rcPaint.top,
        ps.rcPaint.right - ps.rcPaint.left,
        ps.rcPaint.bottom - ps.rcPaint.top
    };
    present_dirty_rect(hdc, paint_rect);
    EndPaint(hwnd, &ps);
    return 0;
}

/// Here are the standout issues in WindowProc:
/// 
/// 1. Horizontal Scrolling Never Re-Decodes Lines (new_decodeLineTokens isn't called)
/// - In WM_MOUSEMOVE, WM_LBUTTONDOWN, and WM_LBUTTONUP, hscrollbar_handle_mouse(...) updates editor.scroll_left, but nothing calls scroll_determine_scrolled_into_view() or new_decodeLineTokens(...).
/// - Because your new decoder clips tokens to [firstVisibleCol, lastVisibleCol] based on scrollLeft, dragging the horizontal scrollbar will scroll horizontally into blank space until a vertical scroll happens.
///
/// 
/// 2. Clicking in the Editor Doesn't Mark DIRTY_EDITOR (Cursor Won't Redraw)
/// - In WM_LBUTTONDOWN inside ui.layout.editor_view, you update editor.cursor_line and editor.cursor_column, and call mark_dirty(DIRTY_STATUS, ui.layout.status_bar);, leaving DIRTY_CURSOR / DIRTY_EDITOR commented out.
/// - In WinMain, render_frame() only runs when ui.dirtyFlags != DIRTY_NONE and present_dirty_rect only blits to_blit (status_bar). Your InvalidateRect(hwnd, NULL, FALSE) calls trigger WM_PAINT, which blits the stale framebuffer (fb) without calling render_frame()—so clicking to move the cursor updates the status bar, but the cursor in the editor view won't visually move until something else dirties DIRTY_EDITOR.
/// 
/// 
/// 3. WM_LBUTTONDOWN -> ui.layout.editor_vscroll Sets ui.active_id = DRAG_EDITOR_VSCROLL Before vscrollbar_handle_mouse
/// - In WM_LBUTTONDOWN, you manually set ui.active_id = DRAG_EDITOR_VSCROLL; SetCapture(hwnd); before calling vscrollbar_handle_mouse(...), whereas for horizontal scroll and explorer scroll you don't.
/// - Depending on how vscrollbar_handle_mouse checks ui.active_id on WM_LBUTTONDOWN (e.g., if it checks if (ui.active_id == 0) to initiate a drag and compute drag_offset), pre-setting ui.active_id can either prevent drag_offset from being captured (causing the thumb to jump to the mouse Y) or leave active_id stuck if the user clicked the track instead of the thumb.
///
/// 4. WM_MOUSEWHEEL Uses Hardcoded fb.height - 70 Instead of ui.layout
/// - int viewport_h = fb.height - 70; disagrees with WM_MOUSEMOVE / WM_LBUTTONDOWN, which use ui.layout.editor_view.h and ui.layout.explorer_vscroll.h - (font_state.line_height + 4).
/// - Even more importantly, WM_MOUSEWHEEL allows scrolling + font_state.line_height past the bottom (max_scroll = ... + font_state.line_height), whereas vscrollbar_handle_mouse clamps against ed_content_h and ui.layout.editor_view.h—meaning the scrollbar thumb and wheel scroll have two different max_scroll ceilings.
///
/// 5. WM_LBUTTONUP Doesn't Update ui.mouse_x / ui.mouse_y from lParam
/// - WM_LBUTTONUP passes the stale ui.mouse_x / ui.mouse_y from the last WM_MOUSEMOVE instead of reading GET_X_LPARAM(lParam) / GET_Y_LPARAM(lParam).
///
LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
        case WM_CLOSE:
        case WM_DESTROY:
            return WindowProc_CLOSE_DESTROY();
        case WM_SIZE:
            return WindowProc_SIZE(lParam);
        case WM_KEYDOWN:
            return WindowProc_KEYDOWN(wParam);
        case WM_MOUSEWHEEL:
            return WindowProc_MOUSEWHEEL(wParam);
        case WM_CHAR:
            return WindowProc_CHAR(wParam);
        case WM_MOUSEMOVE:
            return WindowProc_MOUSEMOVE(msg, lParam);
        case WM_LBUTTONDOWN:
            return WindowProc_LBUTTONDOWN(hwnd, msg, lParam);
        case WM_LBUTTONUP:
            return WindowProc_LBUTTONUP(msg);
        case WM_PAINT:
            return WindowProc_PAINT(hwnd, msg);
    }
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

/// Here are the issues that stand out in WinMain:
/// - Unmatched GetDC(ui.hwnd) leak: You call HDC hdc = GetDC(ui.hwnd); right after resize_framebuffer(fb.width, fb.height) and pass it to init_font_cache, but you never call ReleaseDC(ui.hwnd, hdc) for it (and it gets shadowed by the inner HDC hdc inside the if (ui.dirtyFlags != DIRTY_NONE) block).
/// - 100% CPU busy-spin loop: PeekMessageA in a tight while (running) loop with no Sleep(1) or MsgWaitForMultipleObjects when ui.dirtyFlags == DIRTY_NONE pegs a CPU core continuously.
/// - Initial WM_SIZE / WM_PAINT race before init_editor(): CreateWindowExA with WS_VISIBLE dispatches WM_SIZE and WM_PAINT synchronously before resize_framebuffer, SET_app_isDark, init_font_cache, and init_editor run. If WindowProc touches editor, fb, or font_state during creation, it reads uninitialized state (create the window hidden, run your init_* calls, then call ShowWindow(ui.hwnd, nCmdShow)).
/// - dirtyFlags cleared after vs. before render_frame(): ui.dirtyRect is saved and cleared before render_frame(), whereas ui.dirtyFlags is presumably cleared inside render_frame(). If render_frame() sets or leaves any flag or if WM_PAINT doesn't validate the client area (BeginPaint/EndPaint), WM_PAINT will keep firing endlessly.
/// - Client area vs. outer window size mismatch: Passing fb.width and fb.height directly to CreateWindowExA sets the outer window size (including borders and title bar), making the client area smaller than fb.width x fb.height until WM_SIZE fixes it.
///
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow)
{
    WNDCLASSA wc = {0};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = "RawEditorClass";
    RegisterClassA(&wc);

    ui.hwnd = CreateWindowExA(
        0, wc.lpszClassName, "Raw C Framebuffer Editor (Consolas)",
        WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT, fb.width, fb.height,
        0, 0, hInstance, 0);
    
    DwmSetWindowAttribute(ui.hwnd, 20, &dark, sizeof(dark)); // 20 = DWMWA_USE_IMMERSIVE_DARK_MODE

    resize_framebuffer(fb.width, fb.height);
    HDC hdc = GetDC(ui.hwnd);

    SET_app_isDark();

    init_font_cache(hdc, "Consolas", 18);

    init_editor();
    decode_when_opening_file_callback = scroll_determine_scrolled_into_view;

    ui.focus.focusContext = FOCUS_HEADER;

    while (running)
    {
        MSG msg;
        while (PeekMessageA(&msg, 0, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }

        if (ui.dirtyFlags != DIRTY_NONE)
        {
            Rect to_blit = ui.dirtyRect;
            ui.dirtyRect = (Rect){0};

            render_frame();

            HDC hdc = GetDC(ui.hwnd);
            present_dirty_rect(hdc, to_blit);
            ReleaseDC(ui.hwnd, hdc);
        }
    }

    return 0;
}
