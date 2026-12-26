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
typedef struct CachedGutter {
    char* text;
    int textCapacity;
    int textLength;
    int num_x;
} CachedGutter;

/// @brief Ring buffer indexed
typedef struct CachedOverlay {
    int columnVisual;
    int widthVisual;
    uint32_t colorId;
} CachedOverlay;

/// @brief Ring buffer indexed
/// This struct contains "only the visible text" similar to CachedLine, but it is less strict about what "visible" means.
/// That is to say, every visible and occupied column equates to 1 char in a token. (whereas lots of whitespace is skipped for CachedLine)
///
/// Write back into the visibleLines list the EditLine.line so you fake out the visible text to be with insertions and the scroll logic won't even think anything of it.
typedef struct EditLine {
    uint32_t editId;
    CachedLine* line;
} EditLine;

typedef enum DetailRank2 {
    DetailRank2_Negative = 1,
    DetailRank2_Positive = 1,
    DetailRank2_Maintenance = 1
} DetailRank2;

typedef struct DetailSelection {
    uint32_t smallPosition;
    uint32_t small_line;
    uint32_t small_column;
    uint32_t small_columnVisual;

    uint32_t largePosition;
    uint32_t large_line;
    uint32_t large_column;
    uint32_t large_columnVisual;

    uint32_t INTRAsmallBound;
    uint32_t INTRAsmallBound_line;
    uint32_t INTRAsmallBound_column;
    uint32_t INTRAsmallBound_columnVisual;

    uint32_t INTRAlargeBound;
    uint32_t INTRAlargeBound_line;
    uint32_t INTRAlargeBound_column;
    uint32_t INTRAlargeBound_columnVisual;

    uint32_t small_origin_position;
    uint32_t small_origin_line;
    uint32_t small_origin_column;
    uint32_t small_origin_columnVisual;
    
    uint32_t large_origin_position;
    uint32_t large_origin_line;
    uint32_t large_origin_column;
    uint32_t large_origin_columnVisual;

    DetailRank2 previousDetailRank2;

    uint32_t previousEventLargePositionOfTheEventCursor;
    uint32_t smallColumnVisual;
    uint32_t largeColumnVisual;
    uint32_t rank3OriginLine;
} DetailSelection;

typedef struct EditorCursor {
    int line;
    int column;
    int columnVisual;
    int columnVisualSTORED;

    EditKind editKind;
    uint32_t editPosition;
    uint32_t editLine;
    uint32_t editColumn;
    uint32_t editLength;
    uint32_t editLengthVisual;
    uint32_t editEventCountOccurred;
    uint32_t editEventCountDrawn;
    uint32_t editId;

    uint8_t* insert;
    size_t insertCount;
    size_t insertCapacity;
    
    uint32_t anchorPosition;
    uint32_t anchorLine;
    uint32_t anchorColumn;
    uint32_t anchorColumnVisual;
    bool hasSelection;

    DetailSelection detailSelection;
} EditorCursor;

struct EditorState {

    char* filePath;

    EditorCursor cursor;

    // Text buffer (equivalent to Uint8Array)
    uint8_t* text;
    size_t textCount;
    size_t textCapacity;

    // Style buffer (equivalent to Uint8Array)
    uint8_t* style;
    size_t styleCount;
    size_t styleCapacity;

    // Line-end byte offsets (equivalent to Uint32Array)
    uint32_t* lines;
    size_t linesCount;
    size_t linesCapacity;

    int scrollTop;
    int scrollLeft;
    int maxLineLength;

    BOOL hadBomMark;

    /// @brief see related: 'tabBehavior_perTabEventOccurredByteLength'
    bool tabBehavior_trueInsertsTabs_falseInsertsSpaces;
    /// @brief see related: 'tabBehavior_trueInsertsTabs_falseInsertsSpaces'
    bool tabBehavior_perTabEventOccurredByteLength;

    LineEndingKind lineEndingKind;

    int virtualIndexLine;
    int lastSeenEditorViewH;
    int lastSeenEditorViewW;
    int virtualCount;
    int visible_cols;
    int ringBufferIndexZero;

    /// @brief Stores the visible gutters only
    CachedGutter* visibleGutters;

    /// @brief Stores the visible text only. (in short: think of 'editLines', but without any whitespace.) This is used when scrolling, and every entry is populated.
    CachedLine* visibleLines;
    /// @brief Stores the text within viewport only. This is used when editing, and only a matching 'entry.editId == cursor.editId' for a given entry indicates usability.
    EditLine* editLines;

    /// @brief stores the visible overlays only
    CachedOverlay* cachedOverlays;
};

typedef struct LineSpan {
    uint32_t start;
    uint32_t end;
} LineSpan; // Or LineBounds / LineRange

typedef struct getIndexFromX_Result {
    uint32_t column;
    uint32_t columnVisual;
} getIndexFromX_Result;

typedef struct getLineAndColumnIndices_RESULT {
    bool success;
    uint32_t line;
    uint32_t column;
} getLineAndColumnIndices_RESULT;

// 1. Define the function pointer type matching new_decodeLineTokens
typedef void (*DecodeLineTokensFn)(
    int new_lowerBound,
    int loopLimit_argument,
    int view_startLineIndex,
    int scrollLeft,
    int viewportWidth
);

typedef enum Ascii {
    Ascii_None = 0,
    Ascii_Tab = 9
} Ascii;

typedef enum CharacterKind {
    CharacterKind_None = 0,
    CharacterKind_Whitespace = 1,
    CharacterKind_Punctuation = 2,
    CharacterKind_LetterOrDigit = 3
} CharacterKind;

typedef void (*VoidCallbackFn)(void);

extern struct EditorState editor;

int get_gutter_width(void);

void editor_editEvent_insert(char ch);
void edi_editEvent_deleteLtr(bool ctrlKey);
void edi_editEvent_backspaceRtl(bool ctrlKey);
void edi_editEvent_removeTextNoBatching(void);
void edi_editEvent_tab(bool ctrl);
void edi_editEvent_indentMore(void);
void edi_editEvent_indentLess(void);
void edi_editEvent_enter(bool ctrl);
void edi_editEvent_paste(void);
void edi_editEvent_duplicate(void);

void draw_char(int cell_x, int cell_y, char ch, uint32_t fg_color);

bool editor_load_file(const char *path);

void init_editor(void);

LineSpan getLineBoundaryPositions(size_t indexLine);
size_t getLineStart_pos(size_t indexLine);
size_t getLine_lastValidColumn(size_t indexLine);
size_t getPositionIndex_cursor();

void render_editor();
void render_scrollbars_editor(int x, int app_content_y, int app_content_h, Rect editorView);
void scroll_determine_scrolled_into_view(void);
void new_decodeLineTokens(int new_lowerBound, int loopLimit_argument, int view_startLineIndex, int scrollLeft, int viewportWidth);

void setEditorAsFocusContext(void);
void editorRender_explicitlyFocused(void);
void editorLButtonDown(HWND hwnd, UINT msg, bool shiftKey);

void editorMouseMove(void);
void editorMouseMove_activeId(void);
LRESULT editorMouseWheel(WPARAM wParam);
LRESULT editorKeyDown(WPARAM wParam, bool ctrl, bool shiftKey);

#define FINALIZE_EDIT_IF_PENDING() if (editor.cursor.editKind != EditKind_None) { edi_finalizeEdit(); }

LRESULT editorEventChar(WPARAM wParam, bool ctrl);

void editorRender(void);
void editorLayout(void);
