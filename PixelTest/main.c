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

void layout(void) {
    headerLayout();
    explorerLayout();
    editorLayout();
    
    mark_dirty(DirtyKind_All, ui.layout.app_area);
}

/// 1. Missing Status Bar Redraw (DirtyKind_Status)
/// - In WindowProc, clicking in the editor calls mark_dirty(DirtyKind_Status, ui.layout.status_bar);, yet render never checks dirty & (DirtyKind_All | DirtyKind_Status) or calls a dirty_so_draw_status_bar() function.
/// - Because ui.dirtyFlags is wiped to DirtyKind_None at the top of render, DirtyKind_Status is discarded without ever drawing the status bar.
/// 
/// 2. Missing Cursor Redraw Flag (DirtyKind_Cursor)
/// - If DirtyKind_Cursor is a separate flag from DirtyKind_Editor (as seen in your commented-out ui.dirtyFlags |= (DirtyKind_Cursor | DirtyKind_Status) in WindowProc), render currently ignores DirtyKind_Cursor unless DirtyKind_Editor or DirtyKind_All is also set.
///
/// 
/// 3. ui.mouse_clicked Is Only Cleared When Something Is Dirty
/// - Because render() returns early if ui.dirtyFlags == DirtyKind_None, a click on a non-interactive area that doesn't call mark_dirty(...) leaves ui.mouse_clicked == true lingering until the next dirty frame.
/// - If dirty_so_draw_toolbar() or dirty_so_draw_explorer() checks ui.mouse_clicked for button hit-testing, a stale click could fire later when the mouse moves over a button and triggers a redraw. Clear ui.mouse_clicked = false; unconditionally at the end of the frame in WinMain (after render()), or ensure every click path clears it.
///
/// 4. Toolbar Button Hit-Testing Coupled to Rendering
/// - If dirty_so_draw_toolbar() handles click actions based on ui.mouse_clicked (implied by your comment // Must happen AFTER buttons are checked!), clicking a toolbar button will only trigger its action if something already marked DirtyKind_Toolbar or DirtyKind_All on WM_LBUTTONDOWN.
///
void render(void) {
    if (!fb.pixels || ui.dirtyFlags == DirtyKind_None)
        return;

    uint32_t dirty = ui.dirtyFlags;
    ui.dirtyFlags = DirtyKind_None; // Reset immediately

    if (dirty & (DirtyKind_All | DirtyKind_Toolbar)) // mark_dirty(DirtyKind_Toolbar, layout.toolbar);
        headerRender();

    if (ui.show_explorer && (dirty & (DirtyKind_All | DirtyKind_Explorer)))
        explorerRender();

    if (dirty & (DirtyKind_All | DirtyKind_Editor | DirtyKind_Cursor))
        editorRender();

    if (dirty & (DirtyKind_Focus))
    {
        switch (ui.focus.focusContext)
        {
            case FocusContextKind_Header:
                headerRender_explicitlyFocused();
                break;
            case FocusContextKind_Explorer:
                explorerRender_explicitlyFocused();
                break;
            case FocusContextKind_Editor:
                editorRender_explicitlyFocused();
                break;
        }
    }

    ui.mouse_clicked = false; // Must happen AFTER buttons are checked!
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
    layout();
    return 0;
}

LRESULT WindowProc_KEYDOWN(WPARAM wParam)
{
    bool ctrl  = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    bool shift = (GetKeyState(VK_SHIFT)   & 0x8000) != 0;

    switch (ui.focus.focusContext)
    {
        case FocusContextKind_Editor:
            return editorKeyDown(wParam, ctrl);
        case FocusContextKind_Explorer:
            break;
        case FocusContextKind_Header:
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

        mark_dirty(DirtyKind_Explorer, ui.layout.explorer_area);
    }
    else
    {
        editor.scroll_top -= scroll_step;

        int max_scroll = (editor.line_ends_count * font_state.line_height) - viewport_h + font_state.line_height;
        if (max_scroll < 0) max_scroll = 0;
        if (editor.scroll_top < 0) editor.scroll_top = 0;
        if (editor.scroll_top > max_scroll) editor.scroll_top = max_scroll;

        //ui.dirtyFlags |= DirtyKind_Editor;
        mark_dirty(DirtyKind_Editor, ui.layout.editor_area);
    }

    scroll_determine_scrolled_into_view();
    return 0;
}

LRESULT WindowProc_CHAR(WPARAM wParam)
{
    switch (ui.focus.focusContext) {
        case FocusContextKind_Editor:
            return editorEventChar(wParam);
    }
    return 0;
}

LRESULT WindowProc_MOUSEMOVE_activeId(UINT msg)
{
    switch (ui.active_id)
    {
        case DragKind_Explorer_VerticalScroll:
            if (ui.show_explorer) {
                vscrollbar_handle_mouse(DragKind_Explorer_VerticalScroll, msg, ui.mouse_x, ui.mouse_y, ui.layout.explorer_vscroll, ui.layout.exp_content_h, ui.layout.exp_list_h, &explorer.scroll_top, DirtyKind_Explorer, ui.layout.explorer_area, NULL /*hwnd*/);
            }
            return 0;
        case DragKind_Editor_VerticalScroll:
            if (vscrollbar_handle_mouse(DragKind_Editor_VerticalScroll, msg, ui.mouse_x, ui.mouse_y, ui.layout.editor_vscroll, ui.layout.ed_content_h, ui.layout.editor_view.h, &editor.scroll_top, DirtyKind_Editor, ui.layout.editor_area, NULL /*hwnd*/)) {
                scroll_determine_scrolled_into_view();
            }
            return 0;
        case DragKind_Editor_HorizontalScroll:
            hscrollbar_handle_mouse(DragKind_Editor_HorizontalScroll, msg, ui.mouse_x, ui.mouse_y, ui.layout.editor_hscroll, ui.layout.ed_content_w, ui.layout.editor_view.w, &editor.scroll_left, DirtyKind_Editor, ui.layout.editor_area, NULL /*hwnd*/);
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
        if (vscrollbar_handle_mouse(DragKind_Editor_VerticalScroll, msg, ui.mouse_x, ui.mouse_y, ui.layout.editor_vscroll, ui.layout.ed_content_h, ui.layout.editor_view.h, &editor.scroll_top, DirtyKind_Editor, ui.layout.editor_area, NULL /*hwnd*/))
        {
            //scroll_determine_scrolled_into_view();
        }
        hscrollbar_handle_mouse(DragKind_Editor_HorizontalScroll, msg, ui.mouse_x, ui.mouse_y, ui.layout.editor_hscroll, ui.layout.ed_content_w, ui.layout.editor_view.w, &editor.scroll_left, DirtyKind_Editor, ui.layout.editor_area, NULL /*hwnd*/);

        if (ui.show_explorer)
        {
            vscrollbar_handle_mouse(DragKind_Explorer_VerticalScroll, msg, ui.mouse_x, ui.mouse_y, ui.layout.explorer_vscroll, ui.layout.exp_content_h, ui.layout.exp_list_h, &explorer.scroll_top, DirtyKind_Explorer, ui.layout.explorer_area, NULL /*hwnd*/);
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
/// 2. Clicking in the Editor Doesn't Mark DirtyKind_Editor (Cursor Won't Redraw)
/// - In WM_LBUTTONDOWN inside ui.layout.editor_view, you update editor.cursor_line and editor.cursor_column, and call mark_dirty(DirtyKind_Status, ui.layout.status_bar);, leaving DirtyKind_Cursor / DirtyKind_Editor commented out.
/// - In WinMain, render() only runs when ui.dirtyFlags != DirtyKind_None and present_dirty_rect only blits to_blit (status_bar). Your InvalidateRect(hwnd, NULL, FALSE) calls trigger WM_PAINT, which blits the stale framebuffer (fb) without calling render()—so clicking to move the cursor updates the status bar, but the cursor in the editor view won't visually move until something else dirties DirtyKind_Editor.
/// 
/// 
/// 3. WM_LBUTTONDOWN -> ui.layout.editor_vscroll Sets ui.active_id = DragKind_Editor_VerticalScroll Before vscrollbar_handle_mouse
/// - In WM_LBUTTONDOWN, you manually set ui.active_id = DragKind_Editor_VerticalScroll; SetCapture(hwnd); before calling vscrollbar_handle_mouse(...), whereas for horizontal scroll and explorer scroll you don't.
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
/// - Unmatched GetDC(ui.hwnd) leak: You call HDC hdc = GetDC(ui.hwnd); right after resize_framebuffer(fb.width, fb.height) and pass it to init_font_cache, but you never call ReleaseDC(ui.hwnd, hdc) for it (and it gets shadowed by the inner HDC hdc inside the if (ui.dirtyFlags != DirtyKind_None) block).
/// - 100% CPU busy-spin loop: PeekMessageA in a tight while (running) loop with no Sleep(1) or MsgWaitForMultipleObjects when ui.dirtyFlags == DirtyKind_None pegs a CPU core continuously.
/// - Initial WM_SIZE / WM_PAINT race before init_editor(): CreateWindowExA with WS_VISIBLE dispatches WM_SIZE and WM_PAINT synchronously before resize_framebuffer, SET_app_isDark, init_font_cache, and init_editor run. If WindowProc touches editor, fb, or font_state during creation, it reads uninitialized state (create the window hidden, run your init_* calls, then call ShowWindow(ui.hwnd, nCmdShow)).
/// - dirtyFlags cleared after vs. before render(): ui.dirtyRect is saved and cleared before render(), whereas ui.dirtyFlags is presumably cleared inside render(). If render() sets or leaves any flag or if WM_PAINT doesn't validate the client area (BeginPaint/EndPaint), WM_PAINT will keep firing endlessly.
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

    ui.focus.focusContext = FocusContextKind_Header;

    while (running)
    {
        MSG msg;
        while (PeekMessageA(&msg, 0, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }

        if (ui.dirtyFlags != DirtyKind_None)
        {
            Rect to_blit = ui.dirtyRect;
            ui.dirtyRect = (Rect){0};

            render();

            HDC hdc = GetDC(ui.hwnd);
            present_dirty_rect(hdc, to_blit);
            ReleaseDC(ui.hwnd, hdc);
        }
    }

    return 0;
}
