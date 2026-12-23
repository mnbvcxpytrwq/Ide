#pragma once

#include <windows.h>
#include <stdint.h> // Required for uint8_t, uint32_t
#include <stdbool.h>
#include "ui.h"

typedef enum TokenColorKind {
    TokenColorKind_PlainText = 0,
    TokenColorKind_String = 1,
    TokenColorKind_Comment = 2,
    TokenColorKind_Keyword = 3,
    TokenColorKind_KeywordControl = 4,
    TokenColorKind_Identifier = 5,
    TokenColorKind_Type = 6,
    TokenColorKind_Member = 7,
    TokenColorKind_Function = 8,
    TokenColorKind_Count = 9 // Replaces your hardcoded 9
} TokenColorKind;

typedef enum LineEndingKind {
    LineEndingKind_Cr   = 1, // '\r'
    LineEndingKind_Lf   = 2, // '\n'
    LineEndingKind_Crlf = 3  // "\r\n"
} LineEndingKind;

typedef enum EditKind {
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
} EditKind;

typedef struct Token {
    char* text;
    int textCapacity; // Tracks allocated bytes (including '\0')
    int columnVisual;
    int textLength;
    uint32_t colorId;
} Token;

/// @brief Ring buffer indexed
typedef struct CachedLine {
    Token* tokens;
    int tokensCount;
    int tokensCapacity;
} CachedLine;

/// @brief Ring buffer indexed
/// This struct contains "only the visible text" similar to CachedLine, but it is less strict about what "visible" means.
/// That is to say, every visible and occupied column equates to 1 char in a token. (whereas lots of whitespace is skipped for CachedLine)
///
/// Write back into the visibleLines list the EditLine.line so you fake out the visible text to be with insertions and the scroll logic won't even think anything of it.
typedef struct EditLine {
    uint32_t editId;
    CachedLine* line;
} EditLine;

typedef struct EditorCursor {
    int line;
    int column;
    int columnVisual;

    EditKind editKind;
    uint32_t editPosition;
    uint32_t editLine;
    uint32_t editColumn;
    uint32_t editLength;
    uint32_t editEventCountOccurred;
    uint32_t editEventCountDrawn;
    uint32_t editId;

    uint8_t* insert_buffer;
    size_t insert_buffer_count;
    size_t insert_buffer_capacity;
} EditorCursor;

struct EditorState {

    wchar_t* file_path_wide;       // Wide string (UTF-16) for native Windows Unicode paths
    char* file_path;

    EditorCursor cursor;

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

    /// @brief Stores the visible text only.
    CachedLine* visibleLines;
    /// @brief Stores the entire line.
    ///
    /// TODO: I have given thought to the editing of extremely long lines...
    /// ...I believe you can do it yes. But I think the most pressing question
    /// is how the edit will determine what part of the line is in cache
    /// given that there are factors such as "visual character columnVisual" and "virtualization padding".
    /// The complexity of which seems feasible but given the current moment in time I believe
    /// the complexity is not yet of concern.
    /// So I'm gonna just read the entire line rather than an insertion trying to edit visibleLines directly.
    /// (I realize after looking at this for more than an hour further that the decoder is doing things like dropping indentation even in view and possible "trailing between colored tokens" idk I'm not touching this yet)
    /// 
    EditLine* editLines;
};

typedef struct LineSpan {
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

int get_gutter_width(void);

void editor_editEvent_insert(char ch);
void edi_editEvent_deleteLtr(void);
void edi_editEvent_backspaceRtl(void);
void edi_editEvent_removeTextNoBatching(void);
void edi_editEvent_tab(void);
void edi_editEvent_indentMore(void);
void edi_editEvent_indentLess(void);
void edi_editEvent_enter(void);
void edi_editEvent_paste(void);
void edi_editEvent_duplicate(void);

void draw_char(int cell_x, int cell_y, char ch, uint32_t fg_color);

bool editor_load_file(const char *path);

void init_editor(void);

LineSpan getLineBoundaryPositions(size_t indexLine);
size_t getLineStart_pos(size_t indexLine);
size_t getLine_lastValidColumn(size_t indexLine);
size_t getPositionIndex_cursor();

void render_editor(Rect editorView, int gutter_w);
void render_scrollbars_editor(int x, int app_content_y, int app_content_h, Rect editorView);
void scroll_determine_scrolled_into_view(void);
void new_decodeLineTokens(int new_lowerBound, int loopLimit_argument, int view_startLineIndex, int scrollLeft, int viewportWidth);

void setEditorAsFocusContext(void);
void editorRender_explicitlyFocused(void);
void editorLButtonDown(HWND hwnd, UINT msg);

void editorMouseMove(void);
LRESULT editorMouseWheel(WPARAM wParam);
LRESULT editorKeyDown(WPARAM wParam, bool ctrl);

#define FINALIZE_EDIT_IF_PENDING() if (editor.cursor.editKind != EditKind_None) { edi_finalizeEdit(); }

LRESULT editorEventChar(WPARAM wParam, bool ctrl);

void editorRender(void);
void editorLayout(void);
