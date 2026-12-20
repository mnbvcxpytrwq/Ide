#pragma once

#include <windows.h>
#include <stdint.h> // Required for uint8_t, uint32_t
#include <stdbool.h>
#include "ui.h"

typedef enum {
    TokenColor_STANDARD_TEXT = 0,
    TokenColor_STRING        = 1,
    TokenColor_COMMENT       = 2,
    TokenColor_KEYWORD       = 3,
    TokenColor_KEYWORD_CTRL  = 4,
    TokenColor_IDENTIFIER    = 5,
    TokenColor_TYPE          = 6,
    TokenColor_MEMBER        = 7,
    TokenColor_FUNCTION      = 8,
    TokenColor_COUNT         = 9 // Replaces your hardcoded 9
} TokenColorId;

typedef enum {
    LINE_ENDING_CR   = 1, // '\r'
    LINE_ENDING_LF   = 2, // '\n'
    LINE_ENDING_CRLF = 3  // "\r\n"
} LineEndingKind;

typedef enum {
    EditKind_None = 0,
    EditKind_InsertLtr = 1,
    EditKind_DeleteLtr = 2,
    EditKind_BackspaceRtl = 3,
    EditKind_RemoveTextNoBatching = 4,
    EditKind_Tab = 5,
    EditKind_IndentMore = 6,
    EditKind_IndentLess = 7,
    EditKind_Enter = 8,
    EditKind_Paste = 9,
    EditKind_Duplicate = 10
} EditKind_;

typedef struct {
    char* text;
    int textCapacity; // Tracks allocated bytes (including '\0')
    int column;
    int textLength;
    uint32_t colorId;
} Token;

typedef struct {
    Token* tokens;
    int tokensCount;
    int tokensCapacity;
} CachedLine;

struct EditorState {
    int cursor_line;
    int cursor_column;

    // Text buffer (equivalent to Uint8Array)
    uint8_t* text_buffer;
    size_t text_buffer_count;
    size_t text_buffer_capacity;

    // Style buffer (equivalent to Uint8Array)
    uint8_t* style_buffer;
    size_t style_buffer_count;
    size_t style_buffer_capacity;

    // Line-end byte offsets (equivalent to Uint32Array)
    uint32_t* line_ends;
    size_t line_ends_count;
    size_t line_ends_capacity;

    int scroll_top;
    int scroll_left;
    int max_line_length;

    BOOL had_bom;

    LineEndingKind line_ending_kind;

    int virtualIndexLine;
    int lastSeenEditorViewH;
    int lastSeenEditorViewW;
    int virtualCount;
    int visible_cols;
    int ringBuffer_indexZero;

    CachedLine* cachedLines;

    EditKind_ editKind;
    uint32_t editPosition;
    uint32_t editLine;
    uint32_t editColumn;
    uint32_t editLength;

    uint8_t* insert_buffer;
    size_t insert_buffer_count;
    size_t insert_buffer_capacity;
};

typedef struct {
    uint32_t start;
    uint32_t end;
} LineSpan; // Or LineBounds / LineRange

// 1. Define the function pointer type matching new_decodeLineTokens
typedef void (*DecodeLineTokensFn)(
    int new_lowerBound,
    int loopLimit_argument,
    int view_startLineIndex,
    int scrollLeft,
    int viewportWidth
);

typedef void (*VoidCallbackFn)(void);

extern struct EditorState editor;

// 2. Declare the global callback variable
extern VoidCallbackFn decode_when_opening_file_callback;

int get_gutter_width(void);

void editor_editEvent_insert(char ch);

void editor_delete(void);

void draw_char(int cell_x, int cell_y, char ch, uint32_t fg_color);

bool editor_load_file(const char *path);

void init_editor(void);

LineSpan getLineBoundaryPositions(size_t indexLine);
size_t getLineStart_pos(size_t indexLine);
size_t getLine_lastValidColumn(size_t indexLine);
size_t getPositionIndex_cursor();

void render_editor_and_status(Rect editorView, int gutter_w, int status_h);
void drawStatusText(int status_h);
void render_scrollbars_editor(int editor_x, int content_y, int content_h, int sb_size, Rect editorView);
void scroll_determine_scrolled_into_view(void);
void new_decodeLineTokens(int new_lowerBound, int loopLimit_argument, int view_startLineIndex, int scrollLeft, int viewportWidth);

void dirty_so_draw_editor(void);

void setEditorAsFocusContext(void);
void renderEditorFocused(void);
void editorLButtonDown(HWND hwnd, UINT msg);

void editorMouseMove(void);
LRESULT editorKeyDown(WPARAM wParam, bool ctrl);

#define FINALIZE_EDIT_IF_PENDING() if (editor.editKind != EditKind_None) { edi_finalizeEdit(); }

LRESULT editorEventChar(WPARAM wParam);

void free_cached_lines(void);

void editorRender(void);
void editorLayout(void);
