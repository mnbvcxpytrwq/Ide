#pragma once

#include <stdint.h>
#include <stdbool.h> // Required for bool, true, false
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include "ui.h"
#include "fonts.h"

static inline int min_int(int a, int b)
{
    return (a < b) ? a : b;
}

static inline int max_int(int a, int b)
{
    return (a > b) ? a : b;
}

static inline int clamp_int(int val, int min_val, int max_val)
{
    if (val < min_val) return min_val;
    if (val > max_val) return max_val;
    return val;
}

static inline void debug_log(const char* format, ...) {

    fprintf(stderr, "aaaaa\n");
    fflush(stderr); // Forces instant output instead of waiting for buffer to fill

    char buffer[1024];
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);

    OutputDebugStringA(buffer);
    OutputDebugStringA("\n"); // Automatically add newline like console.log
}

static inline bool point_in_rect(int x, int y, Rect r)
{
    return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
}

/// @brief TODO: name this / maybe also rename the original 'point_in_rect'
static inline bool point_in_rect_aaa(Rect r)
{
    // 0 pointer chasing ui is a "pinned value" so to speak
    return ui.mouse.x >= r.x && ui.mouse.x < r.x + r.w && ui.mouse.y >= r.y && ui.mouse.y < r.y + r.h;
}

static inline ScrollbarThumbInfo calc_vscrollbar_thumb(Rect track, int app_content_h, int viewport_h, int scrollTop)
{
    ScrollbarThumbInfo info = {0};
    if (track.h <= 0 || viewport_h <= 0)
        return info;

    int max_scroll = max_int(0, app_content_h - viewport_h + font_state.line_height);
    if (max_scroll == 0)
        return info;

    int total_h = app_content_h + font_state.line_height;
    int thumb_h = clamp_int((track.h * viewport_h) / total_h, 24, track.h);
    int scrollable_track = track.h - thumb_h;
    int thumb_y = track.y + (int)(((long long)scrollTop * scrollable_track) / max_scroll);

    info.valid            = true;
    info.max_scroll       = max_scroll;
    info.scrollable_track = scrollable_track;
    info.thumb            = (Rect){ track.x + 2, thumb_y, track.w - 4, thumb_h };
    return info;
}

static inline ScrollbarThumbInfo calc_hscrollbar_thumb(Rect track, int content_w, int viewport_w, int *scrollLeft)
{
    ScrollbarThumbInfo info = {0};
    if (track.w <= 0 || viewport_w <= 0)
        return info;

    int extra_pad  = font_state.char_width * 4;
    int max_scroll = max_int(0, content_w - viewport_w + extra_pad);
    if (max_scroll == 0)
    {
        if (scrollLeft) *scrollLeft = 0; // Reset if window resized wider than content
        return info;
    }

    if (scrollLeft && *scrollLeft > max_scroll)
        *scrollLeft = max_scroll;

    int current_scroll   = scrollLeft ? *scrollLeft : 0;
    int total_w          = content_w + extra_pad;
    int thumb_w          = clamp_int((track.w * viewport_w) / total_w, 24, track.w);
    int scrollable_track = track.w - thumb_w;
    int thumb_x          = track.x + (int)(((long long)current_scroll * scrollable_track) / max_scroll);

    info.valid            = true;
    info.max_scroll       = max_scroll;
    info.scrollable_track = scrollable_track;
    info.thumb            = (Rect){ thumb_x, track.y + 2, thumb_w, track.h - 4 };
    return info;
}

static inline Rect rect_union(Rect a, Rect b)
{
    if (a.w <= 0 || a.h <= 0) return b;
    if (b.w <= 0 || b.h <= 0) return a;

    int x1 = min_int(a.x, b.x);
    int y1 = min_int(a.y, b.y);
    int x2 = max_int(a.x + a.w, b.x + b.w);
    int y2 = max_int(a.y + a.h, b.y + b.h);

    return (Rect){ x1, y1, x2 - x1, y2 - y1 };
}

static inline void mark_dirty(uint32_t flag, Rect region)
{
    ui.dirtyFlags |= flag;
    if (ui.dirtyRect.w <= 0 || ui.dirtyRect.h <= 0)
        ui.dirtyRect = region;
    else
        ui.dirtyRect = rect_union(ui.dirtyRect, region);
}

typedef enum {
    ExceptionKind_Fatal,
    ExceptionKind_Todo,
    ExceptionKind_Uncertain,
} ExceptionKind;

void edi_throwException(ExceptionKind exceptionKind);

// Option 1: Mark it static inline in util.h (Simplest for small helpers)
// Option 2: Declare in util.h, Define in util.c (Best if the function is large)
// Google AI: Why Removing the Semicolon Matters...
// (I'm running on only a few hours of sleep, of which were reduced in quality due to being sick and the medicine cough syrup etc... lol I'm seeing all kinds of wack things that I'm typing it is what it is. i.e.: previous commit didn't even compile. Unless I did that as part of this commit and then fixed it before committing?)
#define FATAL() edi_throwException(ExceptionKind_Fatal)
#define TODO() edi_throwException(ExceptionKind_Todo)
#define UNCERTAIN() edi_throwException(ExceptionKind_Uncertain)

// util.h
static inline void* list_ensure_capacity(void* items, uint32_t count, uint32_t* capacity, size_t elem_size) {
    if (count == *capacity) {
        uint32_t new_cap = (*capacity == 0) ? 8 : (*capacity * 2);
        void* new_items = realloc(items, elem_size * (size_t)new_cap);
        if (new_items == NULL) {
            FATAL();
        }
        *capacity = new_cap;
        return new_items;
    }
    return items;
}


// Returns true on success, false on overflow or out-of-memory
bool ensure_capacity_uint8_t_buffer(
    size_t index,
    size_t count,
    const size_t* currentCount,
    size_t* currentCapacity,
    uint8_t** currentBuffer // Pointer-to-pointer so we can update the caller's pointer
);

// Returns true on success, false on overflow or out-of-memory
bool ensure_capacity_uint32_t_buffer(
    size_t index,
    size_t count,
    const size_t* currentCount,
    size_t* currentCapacity,
    uint32_t** currentBuffer // Pointer-to-pointer so we can update the caller's pointer
);
