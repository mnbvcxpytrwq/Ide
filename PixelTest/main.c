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

void presentDirtyRect(HDC hdc, Rect r);

BOOL dark = TRUE;

static int running = 1;

void layout(void) {
    ui.layout.app_area = (Rect){0, 0, frameBuffer.width, frameBuffer.height};
    ui.layout.app_content_y = HEADER_HEIGHT;
    ui.layout.app_content_h = frameBuffer.height - HEADER_HEIGHT - FOOTER_HEIGHT;

    headerLayout();
    footerLayout();
    explorerLayout();
    editorLayout();
    
    mark_dirty(DirtyKind_All, ui.layout.app_area);
}

/*
TODO: The problem is:
identifiers and plainText(aka: punctuation)
both need to be high contrast versus
the background color of the editor.

BUT you also need when identifier/punctuation are
next to one another
that they are high contrast versus eachother.

So the answer is to modify a different component
that creates this illusion of "contrast".

I don't know how colors work.
But if you know a white that looks good.
Maybe that among other colors in the dark theme
is low contrast comparatively to any other color that could work.

But if you take like a dark theme red and a dark theme blue
they're probably side by side super high contrast.

I'm gonna deposit these checks now for real...
*/

/// 1. Missing Status Bar Redraw (DirtyKind_Status)
/// - In WindowProc, clicking in the editor calls mark_dirty(DirtyKind_Status, ui.layout.footer);, yet render never checks dirty & (DirtyKind_All | DirtyKind_Status) or calls a dirty_so_draw_status_bar() function.
/// - Because ui.dirtyFlags is wiped to DirtyKind_None at the top of render, DirtyKind_Status is discarded without ever drawing the status bar.
/// 
/// 4. Toolbar Button Hit-Testing Coupled to Rendering
/// - If dirty_so_draw_toolbar() handles click actions based on ui.mouse_clicked (implied by your comment // Must happen AFTER buttons are checked!), clicking a header button will only trigger its action if something already marked DirtyKind_Toolbar or DirtyKind_All on WM_LBUTTONDOWN.
///
void render(void) {
    if (frameBuffer.pixels && ui.dirtyFlags != DirtyKind_None) {
        uint32_t dirty = ui.dirtyFlags;
        ui.dirtyFlags = DirtyKind_None;

        if (dirty & (DirtyKind_All | DirtyKind_Header))
            headerRender();

        if (dirty & (DirtyKind_All | DirtyKind_Footer))
            footerRender();

        if (ui.showExplorer && (dirty & (DirtyKind_All | DirtyKind_Explorer)))
            explorerRender();

        if (dirty & (DirtyKind_All | DirtyKind_Editor | DirtyKind_Cursor))
            editorRender();

        if (dirty & (DirtyKind_Focus)) {
            switch (ui.focus.focusContextKind) {
                case FocusContextKind_Header:
                    headerRender_explicitlyFocused();
                    break;
                case FocusContextKind_Footer:
                    footerRender_explicitlyFocused();
                    break;
                case FocusContextKind_Explorer:
                    explorerRender_explicitlyFocused();
                    break;
                case FocusContextKind_Editor:
                    editorRender_explicitlyFocused();
                    break;
            }
        }
    }
    
    ui.mouse.isClicked = false; // Must happen AFTER buttons are checked!
}

LRESULT WindowProc_PAINT(HWND hwnd, UINT msg) {
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hwnd, &ps);
    Rect paint_rect = {
        ps.rcPaint.left,
        ps.rcPaint.top,
        ps.rcPaint.right - ps.rcPaint.left,
        ps.rcPaint.bottom - ps.rcPaint.top };
    presentDirtyRect(hdc, paint_rect);
    EndPaint(hwnd, &ps);
    return 0;
}

LRESULT WindowProc_CLOSE_DESTROY() {
    running = 0;
    PostQuitMessage(0);
    return 0;
}

LRESULT WindowProc_SIZE(LPARAM lParam) {
    resizeFramebuffer(LOWORD(lParam), HIWORD(lParam));
    layout();
    return 0;
}

LRESULT WindowProc_KEYDOWN(WPARAM wParam) {

    // Google AI:
    // Key repeat on hold: If the user holds F12 down, Windows sends repeated WM_KEYDOWN messages with bit 30 of lParam set to 1. If you only want F12 to fire once per physical press, guard it with:
    // ...
    // if ((lParam & (1 << 30)) == 0) {
    //     editor_goto_definition();
    // }
    // ...

    bool ctrl  = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    bool shift = (GetKeyState(VK_SHIFT)   & 0x8000) != 0;

    switch (ui.focus.focusContextKind) {
        case FocusContextKind_Editor:
            return editorKeyDown(wParam, ctrl, shift);
        case FocusContextKind_Explorer:
            break;
        case FocusContextKind_Header:
            break;
    }

    return 0;
}

LRESULT WindowProc_MOUSEWHEEL(WPARAM wParam) {
    if (ui.mouse.x >= ui.explorerWidth) {
        return editorMouseWheel(wParam);
    }
    else {
        return explorerMouseWheel(wParam);
    }
}

LRESULT WindowProc_CHAR(WPARAM wParam) {
    bool ctrl  = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    bool shift = (GetKeyState(VK_SHIFT)   & 0x8000) != 0;

    switch (ui.focus.focusContextKind) {
        case FocusContextKind_Editor:
            return editorEventChar(wParam, ctrl);
    }
    return 0;
}

LRESULT WindowProc_MOUSEMOVE_activeId(UINT msg) {
    switch (ui.mouse.dragId) {
        case DragId_Explorer_VerticalScroll:
            if (ui.showExplorer) {
                vscrollbar_handle_mouse(DragId_Explorer_VerticalScroll, msg, ui.layout.explorer.verticalScroll, ui.layout.explorer.contentHeight, ui.layout.explorer.listHeight, &explorer.scrollTop, DirtyKind_Explorer, ui.layout.explorer.area, NULL /*hwnd*/);
            }
            return 0;
        case DragId_Editor_VerticalScroll:
            if (vscrollbar_handle_mouse(DragId_Editor_VerticalScroll, msg, ui.layout.editor.verticalScroll, ui.layout.editor.contentHeight, ui.layout.editor.text.h, &editor.scrollTop, DirtyKind_Editor, ui.layout.editor.area, NULL /*hwnd*/)) {
                scroll_determine_scrolled_into_view();
            }
            return 0;
        case DragId_Editor_HorizontalScroll:
            hscrollbar_handle_mouse(DragId_Editor_HorizontalScroll, msg, ui.layout.editor.horizontalScroll, ui.layout.editor.contentWidth, ui.layout.editor.text.w, &editor.scrollLeft, DirtyKind_Editor, ui.layout.editor.area, NULL /*hwnd*/);
            return 0;
        case DragId_Editor_Text:
            editorMouseMove_activeId();
            return 0;
    }
}

LRESULT WindowProc_MOUSEMOVE_NOactiveIdNO() {
    if (point_in_rect_aaa(ui.layout.editor.area)) {
        editorMouseMove();
    }
    else if (point_in_rect_aaa(ui.layout.explorer.area)) {
        explorerMouseMove();
    }
    else {
        headerMouseMove();
    }

    return 0;
}

LRESULT WindowProc_SETCURSOR(UINT msg, WPARAM wParam, LPARAM lParam) {
    // if you capture the cursor this logic isn't needed.
    //// 1. If dragging, lock the cursor icon even if the mouse leaves the rect
    //if (ui.currentDragMode == DragMode_Splitter) {
    //    SetCursor(ui.cursorIcons.cursorSizewe);
    //    return TRUE;
    //}
    //if (ui.currentDragMode == DragMode_Text) {
    //    SetCursor(ui.cursorIcons.cursorIbeam);
    //    return TRUE;
    //}
    //if (ui.currentDragMode == DragMode_Scrollbar) {
    //    SetCursor(ui.cursorIcons.cursorArrow);
    //    return TRUE;
    //}

    if (LOWORD(lParam) == HTCLIENT) {
        // 2. Otherwise, pick the icon based on where the mouse is hovering
        POINT pt;
        GetCursorPos(&pt);
        ScreenToClient(ui.hwnd, &pt);

        if (point_in_rect(pt.x, pt.y, ui.layout.editor.text)) {
            SetCursor(ui.mouse.cursorIcons.cursorIbeam);
        }
        else {
            SetCursor(ui.mouse.cursorIcons.cursorArrow);
        }
        return TRUE; // Stop DefWindowProc from resetting the cursor
    }
    // For window borders, corners, and title bar (HTLEFT, HTBOTTOMRIGHT, HTCAPTION, etc.),
    // let Windows set the standard resize/arrow cursors automatically:
    return DefWindowProcA(ui.hwnd, msg, wParam, lParam);
}

LRESULT WindowProc_MOUSEMOVE(UINT msg, LPARAM lParam) {
    ui.mouse.x = GET_X_LPARAM(lParam);
    ui.mouse.y = GET_Y_LPARAM(lParam);

    if (ui.mouse.dragId) {
        return WindowProc_MOUSEMOVE_activeId(msg);
    }
    else {
        return WindowProc_MOUSEMOVE_NOactiveIdNO(msg);
    }
}

LRESULT WindowProc_LBUTTONDOWN(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    ui.mouse.x = GET_X_LPARAM(lParam); // AKA?: (int)(short)LOWORD(lParam);
    ui.mouse.y = GET_Y_LPARAM(lParam); // AKA?: (int)(short)HIWORD(lParam);
    ui.mouse.isDown = true;
    ui.mouse.isClicked = true;

    DWORD now = (DWORD)GetMessageTime();

    UINT max_time = GetDoubleClickTime();
    int max_dx = GetSystemMetrics(SM_CXDOUBLECLK) / 2;
    int max_dy = GetSystemMetrics(SM_CYDOUBLECLK) / 2;

    bool is_within_time = (now - ui.mouse.lastClickTime) <= max_time;
    bool is_within_dist = (abs(ui.mouse.x - ui.mouse.lastClickX) <= max_dx) &&
                          (abs(ui.mouse.y - ui.mouse.lastClickY) <= max_dy);

    if (is_within_time && is_within_dist) {
        ui.mouse.clickCount++;
    }
    else {
        ui.mouse.clickCount = 1;
    }
    
    ui.mouse.lastClickTime = now;
    ui.mouse.lastClickX = ui.mouse.x;
    ui.mouse.lastClickY = ui.mouse.y;

    bool shiftKey = (wParam & MK_SHIFT) != 0;

    if (point_in_rect_aaa(ui.layout.editor.area)) {
        setEditorAsFocusContext();
        editorLButtonDown(hwnd, msg, shiftKey);
    }
    else if (point_in_rect_aaa(ui.layout.explorer.area)) {
        setExplorerAsFocusContext();
        explorerLButtonDown(msg);
    }
    else if (point_in_rect_aaa(ui.layout.header.area)) {
        setHeaderAsFocusContext();
        headerLButtonDown(hwnd);
    }
    else if (point_in_rect_aaa(ui.layout.footer.area)) {
        setFooterAsFocusContext();
        footerLButtonDown(hwnd);
    }
    
    return 0;
}

LRESULT WindowProc_LBUTTONUP(UINT msg) {

    // TODO:
    //
    // Google AI:
    //
    // 5. WM_LBUTTONUP Doesn't Update ui.x / ui.y from lParam
    // - WM_LBUTTONUP passes the stale ui.x / ui.y from the last WM_MOUSEMOVE instead of reading GET_X_LPARAM(lParam) / GET_Y_LPARAM(lParam).
    //
    // Make a decision about whether LBUTTONUP should update ui.x / ui.y.
    // Because if you capture mouse then LBUTTONUP outside of the app area then what does that mean? Is there a decision to be made about that?
    // 
    /*
    ui.x = GET_X_LPARAM(lParam); // AKA?: (int)(short)LOWORD(lParam);
    ui.y = GET_Y_LPARAM(lParam); // AKA?: (int)(short)HIWORD(lParam);
    */

    if (ui.mouse.dragId) {
        if (ui.mouse.currentDragMode == DragMode_Scrollbar) {
            if (vscrollbar_handle_mouse(DragId_Editor_VerticalScroll, msg, ui.layout.editor.verticalScroll, ui.layout.editor.contentHeight, ui.layout.editor.text.h, &editor.scrollTop, DirtyKind_Editor, ui.layout.editor.area, NULL /*hwnd*/)) {
            }
            else if (hscrollbar_handle_mouse(DragId_Editor_HorizontalScroll, msg, ui.layout.editor.horizontalScroll, ui.layout.editor.contentWidth, ui.layout.editor.text.w, &editor.scrollLeft, DirtyKind_Editor, ui.layout.editor.area, NULL /*hwnd*/)) {
            }
            else if (ui.showExplorer) {
                if (vscrollbar_handle_mouse(DragId_Explorer_VerticalScroll, msg, ui.layout.explorer.verticalScroll, ui.layout.explorer.contentHeight, ui.layout.explorer.listHeight, &explorer.scrollTop, DirtyKind_Explorer, ui.layout.explorer.area, NULL /*hwnd*/)) {
                }
            }
        }
        else if (ui.mouse.currentDragMode == DragMode_Text) {
            ReleaseCapture();
            ui.mouse.dragId = 0;
            ui.mouse.currentDragMode = DragMode_None;
            mark_dirty(DirtyKind_Editor, ui.layout.editor.text);
            return true;
        }
    }

    // l-button-up still runs nonId after handling the id (contrary to l-button-down)
    if (ui.mouse.dragId != 0) {
        ReleaseCapture();
        ui.mouse.dragId = 0;
    }
    
    ui.mouse.isDown = false;
    return 0;
}

/// Here are the standout issues in WindowProc:
/// 
/// 1. Horizontal Scrolling Never Re-Decodes Lines (new_decodeLineTokens isn't called)
/// - In WM_MOUSEMOVE, WM_LBUTTONDOWN, and WM_LBUTTONUP, hscrollbar_handle_mouse(...) updates editor.scrollLeft, but nothing calls scroll_determine_scrolled_into_view() or new_decodeLineTokens(...).
/// - Because your new decoder clips tokens to [firstVisibleCol, lastVisibleCol] based on scrollLeft, dragging the horizontal scrollbar will scroll horizontally into blank space until a vertical scroll happens.
/// 
/// 3. WM_LBUTTONDOWN -> ui.layout.verticalScroll Sets ui.dragId = DragId_Editor_VerticalScroll Before vscrollbar_handle_mouse
/// - In WM_LBUTTONDOWN, you manually set ui.dragId = DragId_Editor_VerticalScroll; SetCapture(hwnd); before calling vscrollbar_handle_mouse(...), whereas for horizontal scroll and explorer scroll you don't.
/// - Depending on how vscrollbar_handle_mouse checks ui.dragId on WM_LBUTTONDOWN (e.g., if it checks if (ui.dragId == 0) to initiate a drag and compute dragOffset), pre-setting ui.dragId can either prevent dragOffset from being captured (causing the thumb to jump to the mouse Y) or leave dragId stuck if the user clicked the track instead of the thumb.
///
/// 4. WM_MOUSEWHEEL Uses Hardcoded frameBuffer.height - 70 Instead of ui.layout
/// - int viewport_h = frameBuffer.height - 70; disagrees with WM_MOUSEMOVE / WM_LBUTTONDOWN, which use ui.layout.text.h and ui.layout.verticalScroll.h - (font_state.line_height + 4).
/// - Even more importantly, WM_MOUSEWHEEL allows scrolling + font_state.line_height past the bottom (max_scroll = ... + font_state.line_height), whereas vscrollbar_handle_mouse clamps against contentHeight and ui.layout.text.h—meaning the scrollbar thumb and wheel scroll have two different max_scroll ceilings.
///
LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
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
        case WM_SETCURSOR:
            return WindowProc_SETCURSOR(msg, wParam, lParam);
        case WM_MOUSEMOVE:
            return WindowProc_MOUSEMOVE(msg, lParam);
        case WM_LBUTTONDOWN:
            return WindowProc_LBUTTONDOWN(hwnd, msg, wParam, lParam);
        case WM_LBUTTONUP:
            return WindowProc_LBUTTONUP(msg);
        case WM_PAINT:
            return WindowProc_PAINT(hwnd, msg);
        case WM_CAPTURECHANGED:
            ui.mouse.isDown = false;
            ui.mouse.currentDragMode = DragMode_None;
            ui.mouse.dragId = 0;
            return 0;
    }
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

void presentDirtyRect(HDC hdc, Rect r) {
    if (!frameBuffer.pixels || r.w <= 0 || r.h <= 0)
        return;

    int x = max_int(0, r.x);
    int y = max_int(0, r.y);
    int w = min_int(frameBuffer.width - x, r.w - (x - r.x));
    int h = min_int(frameBuffer.height - y, r.h - (y - r.y));
    if (w <= 0 || h <= 0)
        return;

    // Ensure BITMAPINFOHEADER matches current framebuffer dimensions
    int dib_height = abs(frameBuffer.bitmap_info.bmiHeader.biHeight);
    int src_y = dib_height - (y + h);

    SetDIBitsToDevice(
        hdc,
        x, y,               // Dest top-left
        w, h,               // Width & height
        x, src_y,           // Source lower-left in DIB space
        0,                  // First scan line in array
        dib_height,         // Total scan lines in DIB
        frameBuffer.pixels,
        &frameBuffer.bitmap_info,
        DIB_RGB_COLORS);
}

/// Here are the issues that stand out in WinMain:
/// - Unmatched GetDC(ui.hwnd) leak: You call HDC hdc = GetDC(ui.hwnd); right after resizeFramebuffer(frameBuffer.width, frameBuffer.height) and pass it to init_font_cache, but you never call ReleaseDC(ui.hwnd, hdc) for it (and it gets shadowed by the inner HDC hdc inside the if (ui.dirtyFlags != DirtyKind_None) block).
/// - 100% CPU busy-spin loop: PeekMessageA in a tight while (running) loop with no Sleep(1) or MsgWaitForMultipleObjects when ui.dirtyFlags == DirtyKind_None pegs a CPU core continuously.
/// - Initial WM_SIZE / WM_PAINT race before init_editor(): CreateWindowExA with WS_VISIBLE dispatches WM_SIZE and WM_PAINT synchronously before resizeFramebuffer, SET_app_isDark, init_font_cache, and init_editor run. If WindowProc touches editor, frameBuffer, or font_state during creation, it reads uninitialized state (create the window hidden, run your init_* calls, then call ShowWindow(ui.hwnd, nCmdShow)).
/// - dirtyFlags cleared after vs. before render(): ui.dirtyRect is saved and cleared before render(), whereas ui.dirtyFlags is presumably cleared inside render(). If render() sets or leaves any flag or if WM_PAINT doesn't validate the client area (BeginPaint/EndPaint), WM_PAINT will keep firing endlessly.
/// - Client area vs. outer window size mismatch: Passing frameBuffer.width and frameBuffer.height directly to CreateWindowExA sets the outer window size (including borders and title bar), making the client area smaller than frameBuffer.width x frameBuffer.height until WM_SIZE fixes it.
///
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    WNDCLASSA wc = {0};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = "RawEditorClass";
    RegisterClassA(&wc);

    ui.hwnd = CreateWindowExA(
        0, wc.lpszClassName, "Raw C Framebuffer Editor (Consolas)",
        WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT, frameBuffer.width, frameBuffer.height,
        0, 0, hInstance, 0);
    
    DwmSetWindowAttribute(ui.hwnd, 20, &dark, sizeof(dark)); // 20 = DWMWA_USE_IMMERSIVE_DARK_MODE

    resizeFramebuffer(frameBuffer.width, frameBuffer.height);
    HDC hdc = GetDC(ui.hwnd);

    SET_app_isDark();

    init_font_cache(hdc, "Consolas", 18);

    init_editor();
    uiInit();

    ui.focus.focusContextKind = FocusContextKind_Header;

    while (running) {
        MSG msg;
        while (PeekMessageA(&msg, 0, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }

        if (ui.dirtyFlags != DirtyKind_None) {
            Rect to_blit = ui.dirtyRect;
            ui.dirtyRect = (Rect){0};

            render();

            HDC hdc = GetDC(ui.hwnd);
            presentDirtyRect(hdc, to_blit);
            ReleaseDC(ui.hwnd, hdc);
        }
    }

    return 0;
}

/// presentDirtyRect has a classic GDI StretchDIBits Y-origin bug for top-down DIBs.
///
/// When biHeight is negative (a top-down DIB), GDI treats YSrc as top-down (distance from the top edge of the DIB), not bottom-up. Passing src_y = frameBuffer.height - (y + h) flips the vertical source slice upside-down relative to the window—blitting the bottom of the framebuffer when you invalidate the top (such as the header or top lines), and vice versa.
///
/// What to Change
///
/// Pass y directly as YSrc instead of frameBuffer.height - (y + h):
/// ```c
/// // Top-down DIB (negative biHeight) uses top-down YSrc in StretchDIBits
/// StretchDIBits(
///     hdc,
///     x, y, w, h,
///     x, y, w, h,
///     frameBuffer.pixels, &frameBuffer.bitmap_info,
///     DIB_RGB_COLORS, SRCCOPY
/// );
/// ```
///
/// (Note: When y == 0 and h == frameBuffer.height—such as during a full-window WM_PAINT—frameBuffer.height - (0 + frameBuffer.height) happened to equal 0, which masked the bug on full redraws while breaking every partial dirty-rect blit!)
///
//void presentDirtyRect(HDC hdc, Rect r)
//{
//    if (!frameBuffer.pixels || r.w <= 0 || r.h <= 0)
//        return;
//
//    // Clamp to framebuffer bounds
//    int x = max_int(0, r.x);
//    int y = max_int(0, r.y);
//    int w = min_int(frameBuffer.width - x, r.w - (x - r.x));
//    int h = min_int(frameBuffer.height - y, r.h - (y - r.y));
//    if (w <= 0 || h <= 0)
//        return;
//
//    //// Top-down DIB (negative biHeight) still expects bottom-up YSrc in StretchDIBits
//    //int src_y = frameBuffer.height - (y + h);
//    int src_y = y;
//
//    /*
//    Google AI: Use int src_y = frameBuffer.height - (y + h); with positive h (or src_y = y with negative -h).
//    */
//
//    StretchDIBits(
//        hdc,
//        x, y, w, h,
//        x, src_y, w, h,
//        frameBuffer.pixels, &frameBuffer.bitmap_info,
//        DIB_RGB_COLORS, SRCCOPY
//    );
//}

/*
    Google AI:

    ...

    2. Switch to SetDIBitsToDevice (Faster & Cleaner for 1:1 Pixel Blits)

    Since you are blitting 1:1 pixels with zero stretching (nDestWidth == nSrcWidth and nDestHeight == nSrcHeight),
    SetDIBitsToDevice avoids StretchDIBits's scaling pipeline and sub-rect top-down quirks...

    ...
    */
