#include <windows.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h> // Required for memcmp
#include <assert.h>
#include <math.h>
#include "editor.h"
#include "fonts.h"
#include "frameBuffer.h"
#include "util.h"
#include "parser.h"
#include "ui.h"
#include "settings.h"

struct EditorState editor = {.cursor.editId = 1, .tabBehavior_trueInsertsTabs_falseInsertsSpaces = true, .tabBehavior_perTabEventOccurredByteLength = 1};

/// @brief 1 = Whitespace, 2 = Punctuation, 3 = LetterOrDigit
uint8_t* CHAR_KIND_TABLE;

void forPurposeOfEditing_decodeLineTokens(int new_lowerBound, int loopLimit_argument, int view_startLineIndex, int scrollLeft, int viewportWidth);
void edi_finalizeEdit(void);
void decode_selection_for_line(int ringBufferIndex, int indexLine);
bool paste_utf8_from_clipboard(HWND hwnd, uint8_t** out_utf8, uint32_t* out_len);
void render_force_fullscreen_redraw(void);
uint32_t getEntireLineVisualWidth(uint32_t lineStart, uint32_t lineEnd);

static inline bool getSelectionSmallLarge(uint32_t* smallSelectionPosition,
                                          uint32_t* smallSelectionLine,
                                          uint32_t* smallSelectionColumn,
                                          uint32_t* smallSelectionColumnVisual,
                                          // ----------------------------------
                                          uint32_t* largeSelectionPosition,
                                          uint32_t* largeSelectionLine,
                                          uint32_t* largeSelectionColumn,
                                          uint32_t* largeSelectionColumnVisual);

/// @brief -1 (if lineIndex is NOT in text), otherwise a valid ringBuffer index.
static inline int toRingBufferIndex(int lineIndex) {
    int virtualIndex = lineIndex - editor.virtualIndexLine;
    if (virtualIndex >= editor.virtualCount || virtualIndex < 0) {
        return -1;
    }
    else {
        return (virtualIndex + editor.ringBufferIndexZero) % editor.virtualCount;
    }
}

/// @brief avoid frequent invocations of this because it loops over the overlays and clears them all.
static inline void cursor_CLEAR_Selection() {

    editor.cursor.hasSelection = false;
    editor.cursor.anchorPosition = getPositionIndex_cursor();
    editor.cursor.anchorLine = editor.cursor.line;
    editor.cursor.anchorColumn = editor.cursor.column;
    editor.cursor.anchorColumnVisual = editor.cursor.columnVisual;

    for (int i = 0; i < editor.virtualCount; i++) {
        editor.cachedOverlays[i].widthVisual = 0;
    }
}

static inline void preKeyboardMovementSelectionLogic(bool shiftKey) {
    if (shiftKey) {
        if (!editor.cursor.hasSelection) {
            editor.cursor.hasSelection = true;
            editor.cursor.anchorPosition = getPositionIndex_cursor();
            editor.cursor.anchorLine = editor.cursor.line;
            editor.cursor.anchorColumn = editor.cursor.column;
            editor.cursor.anchorColumnVisual = editor.cursor.columnVisual;
        }
    }
    else {
        if (editor.cursor.hasSelection) {
            editor.cursor.hasSelection = false;
            editor.cursor.anchorPosition = getPositionIndex_cursor();
            editor.cursor.anchorLine = editor.cursor.line;
            editor.cursor.anchorColumn = editor.cursor.column;
            editor.cursor.anchorColumnVisual = editor.cursor.columnVisual;
        }
    }
}

/**
 * @param {*} shiftKey 
 */
static inline void postKeyboardMovementSelectionLogic(bool shiftKey) {
    if (shiftKey) {
        int ringBufferIndex = toRingBufferIndex(editor.cursor.line);
        if (ringBufferIndex != -1) {
            decode_selection_for_line(ringBufferIndex, editor.cursor.line);
        }
    }
}

// Helper to verify the exact bytes after a hash match (handles hash collisions safely)
static inline bool span_equals(const uint8_t* ptr, size_t len, const char* literal, size_t literal_len) {
    return (len == literal_len) && (memcmp(ptr, literal, literal_len) == 0);
}

static inline bool edi_ensureCapacity_text(uint32_t pos, uint32_t len) {
    return ensure_capacity_uint8_t_buffer(pos, len, &editor.textCount, &editor.textCapacity, &editor.text);
}

static inline bool edi_ensureCapacity_lineEndingPositions(uint32_t pos, uint32_t len) {
    return ensure_capacity_uint32_t_buffer(pos, len, &editor.linesCount, &editor.linesCapacity, &editor.lines);
}

static inline bool edi_ensureCapacity_style(uint32_t pos, uint32_t len) {
    return ensure_capacity_uint8_t_buffer(pos, len, &editor.styleCount, &editor.styleCapacity, &editor.style);
}

static inline bool edi_ensureCapacity_insert(uint32_t pos, uint32_t len) {
    return ensure_capacity_uint8_t_buffer(pos, len, &editor.cursor.insertCount, &editor.cursor.insertCapacity, &editor.cursor.insert);
}

void textByteList_insertBytes(int index, const uint8_t* bytes, int offset, int length) {
    // 1. Validate that the source parameters are valid
    if (offset < 0 || length < 0 || (length > 0 && bytes == NULL)) {
        // throw FATAL;
    }

    // 2. Validate that the target insertion index makes sense
    if (index < 0 || index > editor.textCount) {
        // throw FATAL;
    }

    edi_ensureCapacity_text(index, length);

    if (index != editor.textCount) {
        memmove(editor.text + index + length,
                editor.text + index,
                editor.textCount - index);
    }

    if (length > 0) {
        memcpy(editor.text + index, bytes + offset, length);
    }

    editor.textCount += length;
}

/// @brief Does not clear trailing information.
void textByteList_removeAt(uint32_t index, uint32_t count) {
    // Bounds checks (written without 'index + count' to prevent uint32_t overflow)
    assert(index <= editor.textCount && "removeAt(...): index > textCount");
    assert(count <= editor.textCount - index && "removeAt(...): index + count > textCount");

    if (count == 0) {
        return;
    }

    uint32_t shiftableCount = editor.textCount - (index + count);
    if (shiftableCount > 0) {
        memmove(&editor.text[index],
                &editor.text[index + count],
                (size_t)shiftableCount);
    }

    editor.textCount -= count;
}

void styleBuffer_insertBytes(int index, uint8_t byte, int offset, int length) {
    // 1. Validate that the source parameters are within the actual bounds of incomingBs
    if (offset < 0 || length < 0 || offset + length > 1 /*incomingBs.length*/) {
        // throw FATAL;
    }

    // 2. Validate that the target insertion index makes sense
    if (index < 0 || index > editor.styleCount) {
        // throw FATAL;
    }

    edi_ensureCapacity_style(index, length);

    if (index != editor.styleCount) {
        memmove(editor.style + index + length,
                editor.style + index,
                editor.styleCount - index);
    }

    memset(editor.style + index, byte, length);

    editor.styleCount += length;
}

/// @brief Does not clear trailing information.
void styleBuffer_removeAt(uint32_t index, uint32_t count) {
    // Bounds checks (written without 'index + count' to prevent uint32_t overflow)
    assert(index <= editor.styleCount && "removeAt(...): index > styleCount");
    assert(count <= editor.styleCount - index && "removeAt(...): index + count > styleCount");

    if (count == 0) {
        return;
    }

    uint32_t shiftableCount = editor.styleCount - (index + count);
    if (shiftableCount > 0) {
        memmove(&editor.style[index],
                &editor.style[index + count],
                (size_t)shiftableCount);
    }

    editor.styleCount -= count;
}

int get_gutter_width(void) {
    int lines = max_int(1, editor.linesCount);
    int digits = 1;
    while (lines >= 10) {
        lines /= 10;
        digits++;
    }
    if (digits < 3)
        digits = 3; // Minimum 3-digit width (e.g., "  1" .. "999")

    // Left padding (8px) + digits + right padding (12px)
    return 8 + (digits * font_state.char_width) + 12;
}

static inline bool TRY_BATCH_CONTINUE_WITH(EditKind continuationEditKind) {
    if (editor.cursor.editKind != continuationEditKind) {
        edi_finalizeEdit();
        editor.cursor.editKind = continuationEditKind;
        editor.cursor.editLine = editor.cursor.line;
        editor.cursor.editColumn = editor.cursor.column;
        editor.cursor.editPosition = getPositionIndex_cursor();
        return false;
    }
    else {
        return true;
    }
}

// you gotta keep in mind how bad I'm feeling from starting over. I know I have to so I'm just tanking it but I feel like garbage when writing code and it is gonna probably be that way for a little bit until I get things going again
// "why is this guy completely incompetent"
// 0 focus, 0 feeling of motivation.
// just all grind

void lineEndPositionList_insert(int index, const uint32_t* positions, int offset, int length) {
    // 1. Validate that the source parameters are valid
    if (offset < 0 || length < 0 || (length > 0 && positions == NULL)) {
        // throw FATAL;
    }

    // 2. Validate that the target insertion index makes sense
    if (index < 0 || index > editor.linesCount) {
        // throw FATAL;
    }

    edi_ensureCapacity_lineEndingPositions(index, length);

    if (index != editor.linesCount) {
        memmove(editor.lines + index + length,
                editor.lines + index,
                (size_t)(editor.linesCount - index) * sizeof(uint32_t));
    }

    if (length > 0) {
        memcpy(editor.lines + index,
               positions + offset,
               (size_t)length * sizeof(uint32_t));
    }

    editor.linesCount += length;
}

// insert
void edi_finalizeEdit_insertLtr(void) {
    // given the current state of the following for loop, you do indeed need this set to 0 otherwise the 0th line will not track visual length properly cause it'll try to update a line index of '-1' in the heap.
    int indexLine_editOccurredOn = 0;
    for (int i = editor.linesCount - 1; i >= 0; i--) {
        if (editor.cursor.editPosition <= editor.lines[i]) {
            editor.lines[i] += editor.cursor.editLength;
        }
        else {
            if (i == editor.linesCount - 1) {
                indexLine_editOccurredOn = i;
            }
            else {
                indexLine_editOccurredOn = i + 1;
            }
            break;
        }
    }
    textByteList_insertBytes(editor.cursor.editPosition, editor.cursor.insert, /*offset*/ 0, /*length*/ editor.cursor.insertCount);
    styleBuffer_insertBytes(editor.cursor.editPosition, 0, 0, editor.cursor.insertCount);

    // throw TODO;
}

// Google AI: Here is lineEndPositionList_removeAt matching the exact style, validation checks, and memmove pattern of your insert function:
void lineEndPositionList_removeAt(int index, int length) {
    // 1. Validate that length is valid
    if (length < 0) {
        // throw FATAL;
    }

    // 2. Validate that the target removal range fits within bounds
    if (index < 0 || index > editor.linesCount || length > editor.linesCount - index) {
        // throw FATAL;
    }

    if (length == 0) {
        return;
    }

    int trailingCount = editor.linesCount - (index + length);
    if (trailingCount > 0) {
        memmove(editor.lines + index,
                editor.lines + index + length,
                (size_t)trailingCount * sizeof(uint32_t));
    }

    editor.linesCount -= length;
}

/// @brief TODO: how do I separate edits from "FPS"? this is gonna tie them together.
void editor_editEvent_insert_rendering(char ch) {
    if (editor.scrollLeft > 0) {
        render_force_fullscreen_redraw();
        // TODO: this
        return;
    }
    
    int ringBufferIndex = toRingBufferIndex(editor.cursor.editLine);

    if (ringBufferIndex < 0) {
        // throw TODO; // The line of text is not vertically within view.
    }

    CachedLine* line = &editor.visibleLines[ringBufferIndex];
    EditLine* editLine = &editor.editLines[ringBufferIndex];
    if (editLine->editId != editor.cursor.editId) {
        // TODO: This feels "slightly" awkward cause it felt like I shoulda gotten the right side syntax highlighting but I know the underlying decode result so it makes sense that I got the left. But since the left is a whitespace it's just awkward feeling.
        // TODO: Type 2 characters at the end of a line causes segmentation fault question mark?
        // TODO: Empty line

        forPurposeOfEditing_decodeLineTokens(editor.cursor.editLine, editor.cursor.editLine + 1, editor.virtualIndexLine, editor.scrollLeft, editor.lastSeenEditorViewW);
        line = &editor.visibleLines[ringBufferIndex];
        editLine->line = line;
        editLine->editId = editor.cursor.editId;
    }

    int tokenIndex = 0;
    Token* token = NULL;
    int goalColumn = editor.cursor.editColumn + editor.cursor.editEventCountDrawn;
    editor.cursor.editEventCountDrawn++;
    int runningColumn = 0;
    int relativeIndex = 0;

    for (int i = 0; i < line->tokensCount; i++) {
        Token* checkToken = &line->tokens[i];
        if (goalColumn <= runningColumn + checkToken->textLength) {
            tokenIndex = i;
            token = checkToken;
            relativeIndex = goalColumn - runningColumn;
            break;
        }
        runningColumn += checkToken->textLength;
    }

    for (int i = tokenIndex + 1; i < line->tokensCount; i++) {
        line->tokens[i].columnVisual++;
    }

    int requiredBytes = (token->textLength) + 2; // this is plus 2, plus 1 for the line end then +1 for the additional character?
    if (requiredBytes > token->textCapacity) {
        int newTextCap = requiredBytes < 32 ? 32 : (requiredBytes + 32 /*holding down an insert gets 32 padding so you don't realloc over and over vs when scrolling where you'd want it to be as small as possible I imagine*/);
        char* newText = realloc(token->text, (size_t)newTextCap);
        if (!newText) {
            // throw FATAL;
            return; // Out of memory
        }
        token->text = newText;
        token->textCapacity = newTextCap;
    }

    memmove(token->text + relativeIndex + 1,
            token->text + relativeIndex,
            token->textLength - relativeIndex + 1); // +1 to ensure '\0' always shifts

    token->text[relativeIndex] = ch;
    token->textLength++;

    mark_dirty(DirtyKind_Editor, ui.layout.editor.area);
}

void editor_editEvent_insert(char ch) {
    if (editor.cursor.hasSelection) {
        edi_editEvent_removeTextNoBatching();
    }

    TRY_BATCH_CONTINUE_WITH(EditKind_InsertLtr);

    edi_ensureCapacity_insert(editor.cursor.insertCount, 2);
    editor.cursor.insert[editor.cursor.insertCount] = ch;
    editor.cursor.insertCount++;
    editor.cursor.insert[editor.cursor.insertCount] = '\0';

    editor.cursor.column++;
    editor.cursor.columnVisual++;
    editor.cursor.columnVisualSTORED = editor.cursor.columnVisual;
    editor.cursor.editEventCountOccurred++;
    editor.cursor.editLength++;
    
    editor_editEvent_insert_rendering(ch);
}

// delete
void edi_finalizeEdit_deleteLtr(void) {
    uint32_t linesRemoved = 0;
    uint32_t firstLineIndexToRemove = 0;

    int indexLine_editOccurredOn = 0;
    // given the current state of the following for loop, you do indeed need this set to 0 otherwise the 0th line will not track visual length properly cause it'll try to update a line index of '-1' in the heap.
    for (int i = editor.linesCount - 1; i >= 0; i--) {
        uint32_t lineEndPos = editor.lines[i];
        if (editor.cursor.editPosition <= lineEndPos) {
            if (editor.cursor.editPosition + editor.cursor.editLength > lineEndPos) { // This isn't the same as the other ones that look similar due to (at time of this comment) this if statement here (at a minimum)
                firstLineIndexToRemove = i;
                linesRemoved++;
            }
            editor.lines[i] -= editor.cursor.editLength;
        }
        else {
            if (i == editor.linesCount - 1) {
                indexLine_editOccurredOn = i;
            }
            else {
                indexLine_editOccurredOn = i + 1;
            }
            break;
        }
    }

    lineEndPositionList_removeAt(firstLineIndexToRemove, linesRemoved);

    textByteList_removeAt(editor.cursor.editPosition, editor.cursor.editLength);
    styleBuffer_removeAt(editor.cursor.editPosition, editor.cursor.editLength);
}

void editor_editEvent_deleteLtr_rendering(int lastValidIndexColumn) {
    if (editor.scrollLeft > 0) {
        render_force_fullscreen_redraw();
        // TODO: this
        return;
    }
    
    int ringBufferIndex = toRingBufferIndex(editor.cursor.editLine);

    if (ringBufferIndex < 0) {
        // throw TODO; // The line of text is not vertically within view.
        return;
    }

    if (editor.cursor.column >= lastValidIndexColumn - editor.cursor.editEventCountDrawn) {
        edi_finalizeEdit();
        render_force_fullscreen_redraw();
        return;
    }

    CachedLine* line = &editor.visibleLines[ringBufferIndex];
    EditLine* editLine = &editor.editLines[ringBufferIndex];
    if (editLine->editId != editor.cursor.editId) {
        forPurposeOfEditing_decodeLineTokens(editor.cursor.editLine, editor.cursor.editLine + 1, editor.virtualIndexLine, editor.scrollLeft, editor.lastSeenEditorViewW);
        line = &editor.visibleLines[ringBufferIndex];
        editLine->line = line;
        editLine->editId = editor.cursor.editId;
    }

    int tokenIndex = 0;
    Token* token = NULL;
    int goalColumn = editor.cursor.editColumn;
    editor.cursor.editEventCountDrawn++;
    int runningColumn = 0;
    int relativeIndex = 0;

    // TODO: You solve horizontal scrolling by just tracking the column in addition to the columnVisual, and then initialize runningColumn to column.
    // TODO: Well wait^... it depends if you're using columnVisual or not, if you're using columnVisual then you already have this information it's a non-issue.
    // TODO: all in all it is a non-issue because either way you know what to do.
    // TODO: If the cursor isn't in view when it doesn't matter you can ignore drawing because a scroll cursor into view will trigger and do the render for you.
    // TODO: You'd have to watch for delete key at the end of the horizontal viewport not being misconstrued as the end of the line or for any other similar case.

    for (int i = 0; i < line->tokensCount; i++) {
        Token* checkToken = &line->tokens[i];
        if (goalColumn < runningColumn + checkToken->textLength) {
            tokenIndex = i;
            token = checkToken;
            relativeIndex = goalColumn - runningColumn;
            break;
        }
        runningColumn += checkToken->textLength;
    }

    // If token is null then return or something

    for (int i = tokenIndex + 1; i < line->tokensCount; i++) {
        line->tokens[i].columnVisual--;
    }

    // TODO:...
    // ...
    // int requiredBytes perhaps could come into play when you delete the end of a line and thus need to join the lines together

    // Shift bytes left by 1 over the deleted character (includes '\0')
    memmove(token->text + relativeIndex,
            token->text + relativeIndex + 1,
            token->textLength - relativeIndex);

    token->textLength--;

    mark_dirty(DirtyKind_Editor, ui.layout.editor.area);

    // throw TODO;
}

void edi_editEvent_deleteLtr(bool ctrlKey) {
    if (editor.cursor.hasSelection) {
        edi_editEvent_removeTextNoBatching();
        return;
    }

    TRY_BATCH_CONTINUE_WITH(EditKind_DeleteLtr);
    
    int lastValidIndexColumn = getLine_lastValidColumn(editor.cursor.line);

    if (editor.cursor.column == lastValidIndexColumn) {
        if (editor.cursor.line < editor.linesCount - 1) {
            editor.cursor.editEventCountOccurred++;
            editor.cursor.editLength++;
            editor.cursor.editLengthVisual++;
        }
        else {
            // throw TODO;
            return;
        }
    }
    else {
        if (ctrlKey) {
            // throw TODO;
        }
        else {
            editor.cursor.editLength++;
            editor.cursor.editEventCountOccurred++;
            // throw TODO;
        }
    }

    editor_editEvent_deleteLtr_rendering(lastValidIndexColumn);
}

// backspace
void edi_finalizeEdit_backspaceLtr(void) {
    uint32_t linesRemoved = 0;
    uint32_t firstLineIndexToRemove = 0;

    int indexLine_editOccurredOn = 0;
    // given the current state of the following for loop, you do indeed need this set to 0 otherwise the 0th line will not track visual length properly cause it'll try to update a line index of '-1' in the heap.
    for (int i = editor.linesCount - 1; i >= 0; i--) {
        uint32_t lineEndPos = editor.lines[i];
        if (editor.cursor.editPosition <= lineEndPos) {
            if (editor.cursor.editPosition + editor.cursor.editLength > lineEndPos) { // This isn't the same as the other ones that look similar due to (at time of this comment) this if statement here (at a minimum)
                firstLineIndexToRemove = i;
                linesRemoved++;
            }
            editor.lines[i] -= editor.cursor.editLength;
        }
        else {
            if (i == editor.linesCount - 1) {
                indexLine_editOccurredOn = i;
            }
            else {
                indexLine_editOccurredOn = i + 1;
            }
            break;
        }
    }

    lineEndPositionList_removeAt(firstLineIndexToRemove, linesRemoved);

    textByteList_removeAt(editor.cursor.editPosition, editor.cursor.editLength);
    styleBuffer_removeAt(editor.cursor.editPosition, editor.cursor.editLength);
}

void editor_editEvent_backspaceRtl_rendering(int lastValidIndexColumn) {
    if (editor.scrollLeft > 0) {
        // TODO: This doesn't make sense to me you'd have to force a finalize in order to fullscreen_redraw to show the correct text?
        render_force_fullscreen_redraw();
        // TODO: this
        return;
    }
    
    int ringBufferIndex = toRingBufferIndex(editor.cursor.editLine);

    if (ringBufferIndex < 0) {
        // throw TODO; // The line of text is not vertically within view.
        return;
    }

    if (editor.cursor.column >= lastValidIndexColumn - editor.cursor.editEventCountDrawn) {
        edi_finalizeEdit();
        render_force_fullscreen_redraw();
        return;
    }

    CachedLine* line = &editor.visibleLines[ringBufferIndex];
    EditLine* editLine = &editor.editLines[ringBufferIndex];
    if (editLine->editId != editor.cursor.editId) {
        forPurposeOfEditing_decodeLineTokens(editor.cursor.editLine, editor.cursor.editLine + 1, editor.virtualIndexLine, editor.scrollLeft, editor.lastSeenEditorViewW);
        line = &editor.visibleLines[ringBufferIndex];
        editLine->line = line;
        editLine->editId = editor.cursor.editId;
    }

    int tokenIndex = 0;
    Token* token = NULL;
    int goalColumn = editor.cursor.editColumn;
    editor.cursor.editEventCountDrawn++;
    int runningColumn = 0;
    int relativeIndex = 0;

    // TODO: You solve horizontal scrolling by just tracking the column in addition to the columnVisual, and then initialize runningColumn to column.
    // TODO: Well wait^... it depends if you're using columnVisual or not, if you're using columnVisual then you already have this information it's a non-issue.
    // TODO: all in all it is a non-issue because either way you know what to do.
    // TODO: If the cursor isn't in view when it doesn't matter you can ignore drawing because a scroll cursor into view will trigger and do the render for you.
    // TODO: You'd have to watch for delete key at the end of the horizontal viewport not being misconstrued as the end of the line or for any other similar case.

    for (int i = 0; i < line->tokensCount; i++) {
        Token* checkToken = &line->tokens[i];
        if (goalColumn < runningColumn + checkToken->textLength) {
            tokenIndex = i;
            token = checkToken;
            relativeIndex = goalColumn - runningColumn;
            break;
        }
        runningColumn += checkToken->textLength;
    }

    // If token is null then return or something

    for (int i = tokenIndex + 1; i < line->tokensCount; i++) {
        line->tokens[i].columnVisual--;
    }

    // TODO:...
    // ...
    // int requiredBytes perhaps could come into play when you delete the end of a line and thus need to join the lines together

    // Shift bytes left by 1 over the deleted character (includes '\0')
    memmove(token->text + relativeIndex,
            token->text + relativeIndex + 1,
            token->textLength - relativeIndex);

    token->textLength--;

    mark_dirty(DirtyKind_Editor, ui.layout.editor.area);

    // throw TODO;
}

void edi_editEvent_backspaceRtl(bool ctrl) {
    if (editor.cursor.hasSelection) {
        edi_editEvent_removeTextNoBatching();
        return;
    }

    TRY_BATCH_CONTINUE_WITH(EditKind_BackspaceRtl);

    if (editor.cursor.column == 0) {
        if (editor.cursor.line > 0) {
            editor.cursor.line--;
            editor.cursor.column = getLine_lastValidColumn(editor.cursor.line);
            LineSpan lineSpan = getLineBoundaryPositions(editor.cursor.line);
            editor.cursor.columnVisual = getEntireLineVisualWidth(lineSpan.start, lineSpan.end);
            editor.cursor.columnVisualSTORED = editor.cursor.columnVisual;
            editor.cursor.editEventCountOccurred++;

            editor.cursor.editPosition -= 1;
            editor.cursor.editLine = editor.cursor.line;
            editor.cursor.editColumn = editor.cursor.column;
            editor.cursor.editLength++;
            editor.cursor.editLengthVisual++;
        }
        else {
            // throw TODO;
            return;
        }
    }
    else {
        if (ctrl) {
            // throw TODO;
        }
        else {
            editor.cursor.editPosition -= 1;
            editor.cursor.editColumn -= 1;
            editor.cursor.editLength++;
            editor.cursor.editLengthVisual++;
            editor.cursor.column -= 1;
            editor.cursor.columnVisual--;
            editor.cursor.columnVisualSTORED = editor.cursor.columnVisual;
            editor.cursor.editEventCountOccurred++;
            // throw TODO;
        }
    }

    editor_editEvent_backspaceRtl_rendering(getLine_lastValidColumn(editor.cursor.line));
}

// removeTextNoBatching
void edi_finalizeEdit_removeTextNoBatching(void) {
    uint32_t smallSelectionPosition;
    uint32_t smallSelectionLine;
    uint32_t smallSelectionColumn;
    uint32_t smallSelectionColumnVisual;
    // ---------------------------------
    uint32_t largeSelectionPosition;
    uint32_t largeSelectionLine;
    uint32_t largeSelectionColumn;
    uint32_t largeSelectionColumnVisual;
    //
    bool anchorIsSmallSelectionPosition = getSelectionSmallLarge(
        &smallSelectionPosition,
        &smallSelectionLine,
        &smallSelectionColumn,
        &smallSelectionColumnVisual,
        // -------------------------
        &largeSelectionPosition,
        &largeSelectionLine,
        &largeSelectionColumn,
        &largeSelectionColumnVisual);

    editor.cursor.editLength = largeSelectionPosition - smallSelectionPosition;
    editor.cursor.editPosition = smallSelectionPosition;

    uint32_t linesRemoved = largeSelectionLine - smallSelectionLine;
    uint32_t firstLineIndexToRemove = 0;

    int indexLine_editOccurredOn = 0;
    // given the current state of the following for loop, you do indeed need this set to 0 otherwise the 0th line will not track visual length properly cause it'll try to update a line index of '-1' in the heap.
    for (int i = editor.linesCount - 1; i >= 0; i--) {
        uint32_t lineEndPos = editor.lines[i];
        if (editor.cursor.editPosition <= lineEndPos) {
            if (editor.cursor.editPosition + editor.cursor.editLength > lineEndPos) { // This isn't the same as the other ones that look similar due to (at time of this comment) this if statement here (at a minimum)
                firstLineIndexToRemove = i;
            }
            editor.lines[i] -= editor.cursor.editLength;
        }
        else {
            if (i == editor.linesCount - 1) {
                indexLine_editOccurredOn = i;
            }
            else {
                indexLine_editOccurredOn = i + 1;
            }
            break;
        }
    }

    lineEndPositionList_removeAt(firstLineIndexToRemove, linesRemoved);

    textByteList_removeAt(editor.cursor.editPosition, editor.cursor.editLength);
    styleBuffer_removeAt(editor.cursor.editPosition, editor.cursor.editLength);


    // throw TODO;
}

void editor_editEvent_removeTextNoBatching_rendering() {
    // throw TODO;
}

void edi_editEvent_removeTextNoBatching_singleLineRange(int ringBufferIndex, uint32_t indexLine, uint32_t indexColumn, uint32_t selectionColumnEnd)  {
    CachedLine* line = &editor.visibleLines[ringBufferIndex];
    EditLine* editLine = &editor.editLines[ringBufferIndex];
    if (editLine->editId != editor.cursor.editId) {
        forPurposeOfEditing_decodeLineTokens(indexLine, indexLine + 1, editor.virtualIndexLine, editor.scrollLeft, editor.lastSeenEditorViewW);
        line = &editor.visibleLines[ringBufferIndex];
        editLine->line = line;
        editLine->editId = editor.cursor.editId;
    }

    int tokenIndex = 0;
    Token* token = NULL;
    int goalColumn = indexColumn;
    editor.cursor.editEventCountDrawn++;
    int runningColumn = 0;
    int relativeIndex = 0;

    for (int i = 0; i < line->tokensCount; i++) {
        Token* checkToken = &line->tokens[i];
        if (goalColumn < runningColumn + checkToken->textLength) {
            tokenIndex = i;
            token = checkToken;
            relativeIndex = goalColumn - runningColumn;
            break;
        }
        runningColumn += checkToken->textLength;
    }

    // If token is null then return or something

    uint32_t removedCount = 0;

    uint32_t allPendingRemovals = selectionColumnEnd - indexColumn;

    bool isAtEndOfLine = false;

    while (allPendingRemovals > 0) {
        if (isAtEndOfLine) {
            // TODO: this
            break;
        }

        int tokenPendingRemovals = (token->textLength - relativeIndex) < allPendingRemovals ? (token->textLength - relativeIndex) : allPendingRemovals;

        for (int i = tokenIndex + 1; i < line->tokensCount; i++) {
            line->tokens[i].columnVisual -= tokenPendingRemovals;
        }

        // TODO:...
        // ...
        // int requiredBytes perhaps could come into play when you delete the end of a line and thus need to join the lines together

        // Shift bytes left by 1 over the deleted character (includes '\0')
        memmove(token->text + relativeIndex,
                token->text + relativeIndex + tokenPendingRemovals,
                token->textLength - relativeIndex - (tokenPendingRemovals - 1));

        token->textLength -= tokenPendingRemovals;

        allPendingRemovals -= tokenPendingRemovals;

        if (tokenIndex + 1 >= line->tokensCount) {
            isAtEndOfLine = true;
        }
        else {
            tokenIndex++;
            token = &line->tokens[tokenIndex];
            //int goalColumn = smallSelectionColumn;
            //editor.cursor.editEventCountDrawn++;
            //int runningColumn = 0;
            relativeIndex = 0;
        }
    }
    
    // throw TODO;
}

void edi_editEvent_removeTextNoBatching(void) {
    FINALIZE_EDIT_IF_PENDING();
    editor.cursor.editKind = EditKind_RemoveTextNoBatching;
    
    uint32_t smallSelectionPosition;
    uint32_t smallSelectionLine;
    uint32_t smallSelectionColumn;
    uint32_t smallSelectionColumnVisual;
    // ---------------------------------
    uint32_t largeSelectionPosition;
    uint32_t largeSelectionLine;
    uint32_t largeSelectionColumn;
    uint32_t largeSelectionColumnVisual;
    //
    bool anchorIsSmallSelectionPosition = getSelectionSmallLarge(
        &smallSelectionPosition,
        &smallSelectionLine,
        &smallSelectionColumn,
        &smallSelectionColumnVisual,
        // -------------------------
        &largeSelectionPosition,
        &largeSelectionLine,
        &largeSelectionColumn,
        &largeSelectionColumnVisual);

    bool isJustTheSmallLineCase = smallSelectionLine == largeSelectionLine;

    if (isJustTheSmallLineCase) {
        int smallRingBufferIndex = toRingBufferIndex(smallSelectionLine);
        if (smallRingBufferIndex != -1) {
            edi_editEvent_removeTextNoBatching_singleLineRange(smallRingBufferIndex, smallSelectionLine, smallSelectionColumn, largeSelectionColumn);
        }
    }

    edi_finalizeEdit();
    mark_dirty(DirtyKind_Editor, ui.layout.editor.area);

    // throw TODO;
    //editor_editEvent_removeTextNoBatching_rendering();

    editor.cursor.line = smallSelectionLine;
    editor.cursor.column = smallSelectionColumn;
    editor.cursor.columnVisual = smallSelectionColumnVisual;
    editor.cursor.columnVisualSTORED = editor.cursor.columnVisual;

    cursor_CLEAR_Selection();

    if (!isJustTheSmallLineCase) {
        render_force_fullscreen_redraw();
    }
}



void bbb() {

}

// tab
void edi_finalizeEdit_tab(void) {

    int bytesLength = sizeof(uint8_t) * editor.tabBehavior_perTabEventOccurredByteLength * editor.cursor.editEventCountOccurred;
    uint8_t* bytes = malloc(bytesLength + 1);
    bytes[bytesLength] = '\0';
    char tabC = editor.tabBehavior_trueInsertsTabs_falseInsertsSpaces ? '\t' : ' ';
    for (int i = 0; i < editor.cursor.editEventCountOccurred; i += editor.tabBehavior_perTabEventOccurredByteLength) {
        for (int k = 0; k < editor.tabBehavior_perTabEventOccurredByteLength; k++) {
            bytes[i + k] = tabC;
        }
    }

    // given the current state of the following for loop, you do indeed need this set to 0 otherwise the 0th line will not track visual length properly cause it'll try to update a line index of '-1' in the heap.
    int indexLine_editOccurredOn = 0;
    for (int i = editor.linesCount - 1; i >= 0; i--) {
        if (editor.cursor.editPosition <= editor.lines[i]) {
            editor.lines[i] += bytesLength;
        }
        else {
            if (i == editor.linesCount - 1) {
                indexLine_editOccurredOn = i;
            }
            else {
                indexLine_editOccurredOn = i + 1;
            }
            break;
        }
    }
    textByteList_insertBytes(editor.cursor.editPosition, bytes, /*offset*/ 0, /*length*/ bytesLength);
    styleBuffer_insertBytes(editor.cursor.editPosition, 0, 0, bytesLength);

    free(bytes);
    // throw TODO;
}

void editor_editEvent_tab_rendering() {
    if (editor.scrollLeft > 0) {
        render_force_fullscreen_redraw();
        // TODO: this
        return;
    }
    
    int ringBufferIndex = toRingBufferIndex(editor.cursor.editLine);

    if (ringBufferIndex < 0) {
        // throw TODO; // The line of text is not vertically within view.
    }

    CachedLine* line = &editor.visibleLines[ringBufferIndex];
    EditLine* editLine = &editor.editLines[ringBufferIndex];
    if (editLine->editId != editor.cursor.editId) {
        forPurposeOfEditing_decodeLineTokens(editor.cursor.editLine, editor.cursor.editLine + 1, editor.virtualIndexLine, editor.scrollLeft, editor.lastSeenEditorViewW);
        line = &editor.visibleLines[ringBufferIndex];
        editLine->line = line;
        editLine->editId = editor.cursor.editId;
    }

    int tokenIndex = 0;
    Token* token = NULL;
    int goalColumn = editor.cursor.editColumn + editor.cursor.editEventCountDrawn;
    editor.cursor.editEventCountDrawn++;
    int runningColumn = 0;
    int relativeIndex = 0;

    for (int i = 0; i < line->tokensCount; i++) {
        Token* checkToken = &line->tokens[i];
        if (goalColumn <= runningColumn + checkToken->textLength) {
            tokenIndex = i;
            token = checkToken;
            relativeIndex = goalColumn - runningColumn;
            break;
        }
        runningColumn += checkToken->textLength;
    }

    for (int i = tokenIndex + 1; i < line->tokensCount; i++) {
        line->tokens[i].columnVisual += 4;
    }

    int requiredBytes = (token->textLength) + 4 + 1; // this is plus 2, plus 1 for the line end then +1 for the additional character?
    if (requiredBytes > token->textCapacity) {
        int newTextCap = requiredBytes < 32 ? 32 : (requiredBytes + 32 /*holding down an insert gets 32 padding so you don't realloc over and over vs when scrolling where you'd want it to be as small as possible I imagine*/);
        char* newText = realloc(token->text, (size_t)newTextCap);
        if (!newText) {
            // throw FATAL;
            return; // Out of memory
        }
        token->text = newText;
        token->textCapacity = newTextCap;
    }

    memmove(token->text + relativeIndex + 4,
            token->text + relativeIndex,
            token->textLength - relativeIndex + 1); // +1 to ensure '\0' always shifts

    //char tabC = editor.tabBehavior_trueInsertsTabs_falseInsertsSpaces ? '\t' : ' ';
    // TODO: if you're not at start of tab then it isn't 4
    // it's always 4 cause you're in the UI logic here and the UI logic expands tabs into spaces so they draw correctly.
            
    for (int i = 0; i < 4; i++) {
        // TODO: Don't do this with a for loop.
        token->text[relativeIndex + i] = ' ';
    }
    
    token->textLength += 4;

    mark_dirty(DirtyKind_Editor, ui.layout.editor.area);
    // throw TODO;
}

void edi_editEvent_tab(bool ctrl) {
    TRY_BATCH_CONTINUE_WITH(EditKind_Tab);
    
    //if (editor.cursor.editEventCountOccurred == 0) {
    //    editor.cursor.editPosition = EDI_getPositionIndex_cursor_raw();
    //    editor.cursor.line = editor.cursor.line;
    //    editor.cursor.column = editor.cursor.column;
    //}

    editor.cursor.editEventCountOccurred++;

    // TODO: I probably don't want these if else statements in here long term.
    if (editor.tabBehavior_perTabEventOccurredByteLength == 4) {
        // 4 space characters are being inserted.
        editor.cursor.columnVisual += editor.tabBehavior_perTabEventOccurredByteLength;
        editor.cursor.editLength += editor.tabBehavior_perTabEventOccurredByteLength;
    }
    else {
        // 1 tab character ('\t') is being inserted
        // thus match visual width of the insertion to the next tab-stop.

        // Tab Length (L) = 4 - (col (mod 4));
        int tabLengthL = 4 - (editor.cursor.columnVisual % 4);
        editor.cursor.columnVisual += tabLengthL;
        editor.cursor.editLength += editor.tabBehavior_perTabEventOccurredByteLength;
        if (editor.cursor.editEventCountOccurred == 1) {
            //
            // TODO: Don't do this...
            // ...but the first tab might not be a tab-width of 4.
            // Since this code exists already that gets the tabLength,
            // and cursor_edit_eventCount_occurred was just incremented,
            // then if 'cursor_edit_eventCount_occurred === 1' then this is the tab being typed
            // of this edit batch.
            //
            // The 'cursor_editLengthVisual' isn't currently being used for
            // the tab key.
            // Thus I can store the first tab key's tabWidth in there.
            //
            // Then when finalizing the tab edit
            // I know every tab being inserted after the first is indeed a tabWidth of 4
            // so I just multiple 4 by editLength (amount of tabs to insert)
            // then I subtract 4 and then add 'cursor_editLengthVisual'.
            // or something like that.
            //
            editor.cursor.editLengthVisual = tabLengthL;
        }
    }

    editor.cursor.column += editor.tabBehavior_perTabEventOccurredByteLength;

    editor.cursor.columnVisualSTORED = editor.cursor.columnVisual;
    // throw TODO;

    editor_editEvent_tab_rendering();
}

// indentMore
void edi_finalizeEdit_indentMore(void) {
    // throw TODO;
}

void editor_editEvent_indentMore_rendering() {
    // throw TODO;
}

void edi_editEvent_indentMore(void) {
    TRY_BATCH_CONTINUE_WITH(EditKind_IndentMore);
    
    // throw TODO;

    editor_editEvent_indentMore_rendering();
}

// indentLess
void edi_finalizeEdit_indentLess(void) {
    // throw TODO;
}

void editor_editEvent_indentLess_rendering() {
    // throw TODO;
}

void edi_editEvent_indentLess(void) {
    TRY_BATCH_CONTINUE_WITH(EditKind_IndentLess);
    
    // throw TODO;

    editor_editEvent_indentLess_rendering();
}

// enter
void edi_finalizeEdit_enter(void) {
    // throw TODO;
}

void editor_editEvent_enter_rendering() {
    // throw TODO;
}

void edi_editEvent_enter(bool ctrl) {
    TRY_BATCH_CONTINUE_WITH(EditKind_Enter);
    
    // throw TODO;

    editor_editEvent_enter_rendering();
}

// paste
void edi_finalizeEdit_paste(void) {
    // throw TODO;
}

void editor_editEvent_paste_rendering() {
    // throw TODO;
}

void edi_editEvent_paste(void) {
    FINALIZE_EDIT_IF_PENDING();

    uint8_t* ptr;
    uint32_t out_len;
    if (paste_utf8_from_clipboard(ui.hwnd, &ptr, &out_len)) {

        editor.cursor.editPosition = getPositionIndex_cursor();

        // TODO: don't 'sizeof(uint8_t) * out_len', but for now it means I Don't have to resize anything cause guaranteed to always fit even if every byte is (byte)'\n'
        uint32_t* newLineEndingPositions = malloc(sizeof(uint32_t) * out_len);
        uint32_t newLineEndingPositions_COUNT = 0;
        
        

        uint8_t* aaa = malloc(sizeof(uint8_t) * out_len + 1);
        aaa[out_len] = '\0';
        int writeIndex = 0;
        for (int readIndex = 0; readIndex < out_len; readIndex++) {
            uint8_t b = ptr[readIndex];
            switch (b) {
                case '\r':
                    if (readIndex + 1 < out_len && ptr[readIndex + 1] == '\n') {
                        readIndex++;
                    }
                    newLineEndingPositions[newLineEndingPositions_COUNT++] = editor.cursor.editPosition + writeIndex;
                    aaa[writeIndex++] = '\n';
                    break;
                case '\n':
                    newLineEndingPositions[newLineEndingPositions_COUNT++] = editor.cursor.editPosition + writeIndex;
                    aaa[writeIndex++] = '\n';
                    break;
                default:
                    aaa[writeIndex++] = b;
                    break;
            }
        }
        aaa[writeIndex] = '\0';


        
        editor.cursor.editLength = writeIndex;

        // given the current state of the following for loop, you do indeed need this set to 0 otherwise the 0th line will not track visual length properly cause it'll try to update a line index of '-1' in the heap.
        int indexLine_editOccurredOn = 0;
        for (int i = editor.linesCount - 1; i >= 0; i--) {
            if (editor.cursor.editPosition <= editor.lines[i]) {
                editor.lines[i] += editor.cursor.editLength;
            }
            else {
                if (i == editor.linesCount - 1) {
                    indexLine_editOccurredOn = i;
                }
                else {
                    /*
                    4. Edge case on indexLine_editOccurredOn when pasting at the very end of the file (EOF):
                    Look at the else branch in your editor.lines loop:
                    - Because editor.lines[editor.linesCount - 1] stores the EOF offset, editor.cursor.editPosition <= editor.lines[i] is always true on the first iteration (i = editor.linesCount - 1), so i == editor.linesCount - 1 in the else branch can never actually be reached (not a crash, just dead logic—indexLine_editOccurredOn = i + 1 handles it cleanly).
                    */
                    indexLine_editOccurredOn = i + 1;
                }
                break;
            }
        }


        textByteList_insertBytes(editor.cursor.editPosition, aaa, /*offset*/ 0, /*length*/ writeIndex);
        styleBuffer_insertBytes(editor.cursor.editPosition, 0, 0, writeIndex);

        lineEndPositionList_insert(editor.cursor.line, newLineEndingPositions, 0, newLineEndingPositions_COUNT);
        
        free(aaa);
        free(newLineEndingPositions);
        free(ptr);

        render_force_fullscreen_redraw();
    }

    //editor_editEvent_paste_rendering();
}

// duplicate
void edi_finalizeEdit_duplicate(void) {
    // throw TODO;
}

void editor_editEvent_duplicate_rendering() {
    // throw TODO;
}

void edi_editEvent_duplicate(void) {
    TRY_BATCH_CONTINUE_WITH(EditKind_Duplicate);
    
    // throw TODO;

    editor_editEvent_duplicate_rendering();
}

/// @brief TODO: make sure you keep the style buffer size in sync so you don't need bounds checks in your code itself when scrolling to determine the syntax highlighting.
/// I want to focus on extremely strict mixing of pending edits and cursor movements. So anything that can move the cursor I'll have invoke this conditionally if there is a pending edit.
/// ^ batch edit checking is extremely minimal, cuz I'm not gonna have to check cursor position given that any other movement of the cursor would have ended up finalizing the pending edit.
void edi_finalizeEdit(void) {
    switch (editor.cursor.editKind) {
        case EditKind_InsertLtr:
            edi_finalizeEdit_insertLtr();
            break;
        case EditKind_DeleteLtr:
            edi_finalizeEdit_deleteLtr();
            break;
        case EditKind_BackspaceRtl:
            edi_finalizeEdit_backspaceLtr();
            break;
        case EditKind_RemoveTextNoBatching:
            edi_finalizeEdit_removeTextNoBatching();
            break;
        case EditKind_Tab:
            edi_finalizeEdit_tab();
            break;
        case EditKind_IndentMore:
            edi_finalizeEdit_indentMore();
            break;
        case EditKind_IndentLess:
            edi_finalizeEdit_indentLess();
            break;
        case EditKind_Enter:
            edi_finalizeEdit_enter();
            break;
        case EditKind_Paste:
            edi_finalizeEdit_paste();
            break;
        case EditKind_Duplicate:
            edi_finalizeEdit_duplicate();
            break;
    }

    editor.cursor.editKind = EditKind_None;
    editor.cursor.editLine = 0;
    editor.cursor.editColumn = 0;
    editor.cursor.editPosition = 0;
    editor.cursor.editLength = 0;
    editor.cursor.editEventCountOccurred = 0;
    editor.cursor.editEventCountDrawn = 0;
    editor.cursor.editId++;
    editor.cursor.insertCount = 0;
}

void draw_char(int cell_x, int cell_y, char ch, uint32_t fg_color) {
    if (ch < 32 || ch > 126)
        return;
    struct Glyph *g = &font_state.glyphs[(uint8_t)ch];
    if (!g->bitmap)
        return;

    uint32_t fg_r = (fg_color >> 16) & 0xFF;
    uint32_t fg_g = (fg_color >> 8) & 0xFF;
    uint32_t fg_b = fg_color & 0xFF;

    int start_x = cell_x + g->offset_x;
    int start_y = cell_y + g->offset_y + 2;

    for (int row = 0; row < g->height; row++) {
        int py = start_y + row;
        if (py < 0 || py >= frameBuffer.height)
            continue;

        uint32_t *fb_row = frameBuffer.pixels + (py * frameBuffer.width);
        uint8_t *src_row = g->bitmap + (row * g->pitch);

        for (int col = 0; col < g->width; col++) {
            uint32_t alpha = src_row[col];
            if (alpha == 0)
                continue;

            int px = start_x + col;
            if (px < 0 || px >= frameBuffer.width)
                continue;

            if (alpha >= 64) {
                fb_row[px] = fg_color;
            }
            else {
                uint32_t bg = fb_row[px];
                uint32_t bg_r = (bg >> 16) & 0xFF;
                uint32_t bg_g = (bg >> 8) & 0xFF;
                uint32_t bg_b = bg & 0xFF;
                uint32_t inv = 64 - alpha;

                uint32_t r = (fg_r * alpha + bg_r * inv) >> 6;
                uint32_t g_col = (fg_g * alpha + bg_g * inv) >> 6;
                uint32_t b = (fg_b * alpha + bg_b * inv) >> 6;

                fb_row[px] = (r << 16) | (g_col << 8) | b;
            }
        }
    }
}

bool editor_load_file(const char *path) {
    if (!path || path[0] == '\0') {
        return false;
    }

    // Convert UTF-8 path to UTF-16 for Windows APIs (handles long paths up to 32,767 chars)
    int wide_len = MultiByteToWideChar(CP_UTF8, 0, path, -1, NULL, 0);
    if (wide_len <= 0) {
        return false;
    }

    WCHAR *wide_path = (WCHAR *)malloc((size_t)wide_len * sizeof(WCHAR));
    if (!wide_path) {
        return false;
    }
    MultiByteToWideChar(CP_UTF8, 0, path, -1, wide_path, wide_len);

    // 1. Open file handle and get file size
    HANDLE hFile = CreateFileW(
        wide_path,
        GENERIC_READ,
        FILE_SHARE_READ,
        NULL,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        NULL);
    free(wide_path);

    if (hFile == INVALID_HANDLE_VALUE) {
        return false;
    }

    LARGE_INTEGER file_size_li;
    if (!GetFileSizeEx(hFile, &file_size_li)) {
        CloseHandle(hFile);
        return false;
    }

    // Guard against files > 4GB (since lines uses uint32_t)
    if (file_size_li.QuadPart < 0 || file_size_li.QuadPart > UINT32_MAX - 1024) {
        CloseHandle(hFile);
        return false;
    }

    const size_t file_size = (size_t)file_size_li.QuadPart;
    const size_t padding_length = 1024;
    const size_t total_capacity = file_size + padding_length;

    // 2. Allocate ONE single buffer with tail padding built in (equivalent to Buffer.allocUnsafe)
    uint8_t *raw_buffer = (uint8_t *)malloc(total_capacity);
    if (!raw_buffer) {
        CloseHandle(hFile);
        return false;
    }

    // 3. Read file bytes directly into the buffer (loop handles large reads safely)
    size_t total_read = 0;
    while (total_read < file_size) {
        DWORD chunk_to_read = (DWORD)((file_size - total_read) > MAXDWORD ? MAXDWORD : (file_size - total_read));
        DWORD bytes_read = 0;
        if (!ReadFile(hFile, raw_buffer + total_read, chunk_to_read, &bytes_read, NULL) || bytes_read == 0) {
            free(raw_buffer);
            CloseHandle(hFile);
            return false;
        }
        total_read += (size_t)bytes_read;
    }
    CloseHandle(hFile);

    // 4. Detect UTF-8 BOM
    bool had_bom_mark = false;
    size_t data_start_index = 0;

    if (file_size >= 3 &&
        raw_buffer[0] == 0xEF &&
        raw_buffer[1] == 0xBB &&
        raw_buffer[2] == 0xBF) {
        had_bom_mark = true;
        data_start_index = 3;
    }

    // 5. Scan ahead to judge the first line break
    const uint8_t CR = 13; // '\r'
    const uint8_t LF = 10; // '\n'
    LineEndingKind lineEndingKind = LineEndingKind_Lf;

    for (size_t i = data_start_index; i < file_size; i++) {
        if (raw_buffer[i] == CR) {
            if (i + 1 < file_size && raw_buffer[i + 1] == LF) {
                lineEndingKind = LineEndingKind_Crlf;
            }
            else {
                lineEndingKind = LineEndingKind_Cr;
            }
            break;
        }
        else if (raw_buffer[i] == LF) {
            lineEndingKind = LineEndingKind_Lf;
            break;
        }
    }

    // Prepare lines array (start with a reasonable initial capacity)
    size_t linesCapacity = 256;
    uint32_t *lines = (uint32_t *)malloc(linesCapacity * sizeof(uint32_t));
    if (!lines) {
        free(raw_buffer);
        return false;
    }

    // 6. In-place normalization loop + record every line_end position
    size_t target_index = 0;
    size_t linesCount = 0;
    size_t current_line_start = 0;
    int maxLineLength = 0;

    for (size_t i = data_start_index; i < file_size; i++) {
        uint8_t b = raw_buffer[i];

        if (b == CR) {
            if (i + 1 < file_size && raw_buffer[i + 1] == LF) {
                // CRLF pair: skip the CR; the next iteration will process LF
                continue;
            }
            else {
                // Isolated CR: normalize into LF in-place
                b = LF;
            }
        }

        if (b == LF) {
            // Grow lines if full
            if (linesCount >= linesCapacity) {
                size_t new_cap = linesCapacity * 2;
                uint32_t *new_lines = (uint32_t *)realloc(lines, new_cap * sizeof(uint32_t));
                if (!new_lines) {
                    free(lines);
                    free(raw_buffer);
                    return false;
                }
                lines = new_lines;
                linesCapacity = new_cap;
            }

            // Record the byte index of this '\n'
            lines[linesCount++] = (uint32_t)target_index;

            int line_len = (int)(target_index - current_line_start);
            if (line_len > maxLineLength) {
                maxLineLength = line_len;
            }
            current_line_start = target_index + 1;
        }

        raw_buffer[target_index++] = b;
    }

    // Record the final line end (from after the last '\n' to target_index)
    if (linesCount >= linesCapacity) {
        uint32_t *new_lines = (uint32_t *)realloc(lines, (linesCapacity + 1) * sizeof(uint32_t));
        if (!new_lines) {
            free(lines);
            free(raw_buffer);
            return false;
        }
        lines = new_lines;
        linesCapacity += 1;
    }
    lines[linesCount++] = (uint32_t)target_index;

    int final_line_len = (int)(target_index - current_line_start);
    if (final_line_len > maxLineLength) {
        maxLineLength = final_line_len;
    }

    // 7. Zero out the 1024-byte padding tail (also overwrites leftover shrunk CRLF bytes)
    const size_t text_byte_length = target_index;
    const size_t padded_length = text_byte_length + padding_length;
    memset(raw_buffer + text_byte_length, 0, padding_length);

    // 8. Swap new allocations into global editor state (freeing any previous file's buffers)
    char *new_path = _strdup(path);
    if (!new_path) {
        free(raw_buffer);
        free(lines);
        return false;
    }

    free(editor.text);
    free(editor.lines);
    free(editor.filePath);

    editor.filePath = new_path;
    editor.text = raw_buffer;
    editor.textCount = text_byte_length;
    editor.textCapacity = padded_length;

    editor.lines = lines;
    editor.linesCount = linesCount;
    editor.linesCapacity = linesCapacity;

    editor.hadBomMark = had_bom_mark;
    editor.lineEndingKind = lineEndingKind;
    editor.maxLineLength = maxLineLength;

    ui.layout.editor.contentHeight = editor.linesCount * font_state.line_height;
    ui.layout.editor.contentWidth = editor.maxLineLength * font_state.char_width;

    // Reset cursor and scroll
    editor.cursor.line = 0;
    editor.cursor.column = 0;
    editor.cursor.columnVisual = 0;
    editor.cursor.columnVisualSTORED = editor.cursor.column;
    editor.scrollTop = 0;
    editor.scrollLeft = 0;

    parse();

    editor.virtualIndexLine = editor.virtualCount;
    scroll_determine_scrolled_into_view();

    return true;
}

LineSpan getLineBoundaryPositions(size_t indexLine) {
    if (indexLine < editor.linesCount) {
        if (indexLine == 0) {
            return (LineSpan){ 0, editor.lines[0] };
        }
        return (LineSpan){
            editor.lines[indexLine - 1] + 1,
            editor.lines[indexLine] };
    }

    return (LineSpan){ 0, 0 };
}

size_t getLineStart_pos(size_t indexLine) {
    if (indexLine < editor.linesCount) {
        if (indexLine == 0) {
            return 0;
        }
        return editor.lines[indexLine - 1] + 1;
    }

    return 0;
}

size_t getLine_lastValidColumn(size_t indexLine) {
    if (indexLine < editor.linesCount) {
        if (indexLine == 0) {
            return editor.lines[indexLine];
        }
        else {
            return editor.lines[indexLine] - (editor.lines[indexLine - 1] + 1);
        }
    }
    return 0;
}

size_t getPositionIndex_cursor() {
    return getLineStart_pos(editor.cursor.line) + editor.cursor.column;
}

size_t getPositionIndex_overload(uint32_t line, uint32_t column) {
    return getLineStart_pos(line) + column;
}

void init_editor(void) {
    CHAR_KIND_TABLE = malloc(sizeof(uint8_t) * 256);
    memset(CHAR_KIND_TABLE, 2, sizeof(uint8_t) * 256);
    CHAR_KIND_TABLE[9] = 1; // Whitespace: '\t' (9)
    CHAR_KIND_TABLE[10] = 1; // Whitespace: '\n' (10)
    CHAR_KIND_TABLE[13] = 1; // Whitespace: '\r' (13)
    CHAR_KIND_TABLE[32] = 1; // Whitespace: ' ' (32)
    for (int i = 48; i <= 57; i++) { CHAR_KIND_TABLE[i] = 3; } // Digits: '0'-'9' (48-57)
    for (int i = 65; i <= 90; i++) { CHAR_KIND_TABLE[i] = 3; } // Uppercase: 'A'-'Z' (65-90)
    CHAR_KIND_TABLE[95] = 3; // Underscore: '_' (95)
    for (int i = 97; i <= 122; i++) { CHAR_KIND_TABLE[i] = 3; } // Lowercase: 'a'-'z' (97-122)

    ensure_capacity_uint8_t_buffer(
        0,
        16,
        &editor.textCount,
        &editor.textCapacity,
        &editor.text);
    
    ensure_capacity_uint8_t_buffer(
        0,
        16,
        &editor.styleCount,
        &editor.styleCapacity,
        &editor.style);
    editor.style[0] = 1;
    editor.style[1] = 1;
    editor.style[2] = 1;
    editor.styleCount = 3;

    ensure_capacity_uint32_t_buffer(
        0,
        16,
        &editor.linesCount,
        &editor.linesCapacity,
        &editor.lines);
}

void render_scrollbars_editor(int x, int app_content_y, int app_content_h, Rect editorView) {
    // 2. Editor right scrollbar (uses ui.layout.verticalScroll directly)
    int prev_scroll_top = editor.scrollTop;
    ui_vscrollbar(DragId_Editor_VerticalScroll, ui.layout.editor.verticalScroll, ui.layout.editor.contentHeight, editorView.h, editor.scrollTop);
    if (editor.scrollTop != prev_scroll_top) {
        scroll_determine_scrolled_into_view();
    }

    // Bottom horizontal scrollbar (uses ui.layout.horizontalScroll directly)
    ui_hscrollbar(3, ui.layout.editor.horizontalScroll, ui.layout.editor.contentWidth, editorView.w, &editor.scrollLeft);

    // Bottom-right corner dead-zone square between vertical & horizontal scrollbars
    draw_rect((Rect){ ui.layout.editor.verticalScroll.x, ui.layout.editor.horizontalScroll.y, SCROLLBAR_SIZE, SCROLLBAR_SIZE }, 0x00252526);
}

static void free_cached_lines(void) {
    if (!editor.visibleLines) {
        return;
    }

    free(editor.cachedOverlays);
    editor.cachedOverlays = NULL;
    
    for (int i = 0; i < editor.virtualCount; i++) {
        CachedGutter* gutter = &editor.visibleGutters[i];
        if (gutter->text) {
            free(gutter->text);
        }
    }
    free(editor.visibleGutters);
    editor.visibleGutters = NULL;

    for (int i = 0; i < editor.virtualCount; i++) {
        CachedLine* line = &editor.visibleLines[i];
        if (line->tokens) {
            // Loop up to tokensCapacity (not tokensCount) so pooled buffers from earlier frames are freed
            for (int j = 0; j < line->tokensCapacity; j++) {
                free(line->tokens[j].text);
            }
            free(line->tokens);
        }
    }
    free(editor.visibleLines);
    editor.visibleLines = NULL;

    free(editor.editLines);
    editor.editLines = NULL;
}

void render_editor() {
    if (ui.layout.editor.text.w <= 0 || ui.layout.editor.text.h <= 0) return;

    int ringBufferIndex = editor.ringBufferIndexZero - 1;
    int lineIndex = editor.virtualIndexLine - 1;

    for (int i = 0; i < editor.virtualCount; i++) {
        lineIndex++;
        ringBufferIndex++;
        if (ringBufferIndex >= editor.virtualCount) {
            ringBufferIndex = 0;
        }

        int y = ui.layout.editor.text.y + (lineIndex * font_state.line_height) - editor.scrollTop;

        CachedGutter* gutter = &editor.visibleGutters[ringBufferIndex];
        uint32_t num_color = (lineIndex == editor.cursor.line) ? 0x00CCCCCC : 0x006E7681;
        draw_text_clipped(gutter->num_x, y, gutter->text, num_color, ui.layout.editor.gutterCLIP);

        CachedOverlay* overlay = &editor.cachedOverlays[ringBufferIndex];
        if (overlay->widthVisual > 0) {
            int ox = ui.layout.editor.text.x + (overlay->columnVisual * font_state.char_width) - editor.scrollLeft;
            int ow = overlay->widthVisual * font_state.char_width;

            Rect overlay_rect = { ox, y, ow, font_state.line_height };
            draw_rect_clipped(overlay_rect, overlay->colorId, ui.layout.editor.text);
        }

        CachedLine* line = &editor.visibleLines[ringBufferIndex];

        int x = ui.layout.editor.text.x + (0/*col*/ * font_state.char_width) - editor.scrollLeft;

        for (int j = 0; j < line->tokensCount; j++) {
            Token* token = &line->tokens[j];
            draw_text((token->columnVisual/*col*/ * font_state.char_width) + x, y, token->text, token->colorId);
        }
    }

    // 3. Render cursor inside `ui.layout.editor.text`
    int cx = ui.layout.editor.text.x + (editor.cursor.columnVisual * font_state.char_width) - editor.scrollLeft;
    int cy = ui.layout.editor.text.y + (editor.cursor.line * font_state.line_height) - editor.scrollTop;

    Rect cursor_rect = { cx, cy, 2, font_state.line_height };
    draw_rect_clipped(cursor_rect, 0x0089B4FA, ui.layout.editor.text);
}

static inline void append_cached_token(CachedLine* line, const char* charBuf, int bufLen, int columnVisual, uint8_t styleId) {
    int index = line->tokensCount;

    if (index >= line->tokensCapacity) {
        int oldCapacity = line->tokensCapacity;
        int newCapacity = (oldCapacity == 0) ? 8 : oldCapacity * 2;
        void* newTokens = realloc(line->tokens, (size_t)newCapacity * sizeof(line->tokens[0]));
        if (!newTokens) {
            return; // Out of memory
        }
        line->tokens = newTokens;
        line->tokensCapacity = newCapacity;

        // Zero-initialize newly added token slots so text == NULL and textCapacity == 0
        memset(&line->tokens[oldCapacity], 0, (size_t)(newCapacity - oldCapacity) * sizeof(line->tokens[0]));
    }

    Token* token = &line->tokens[index];
    int requiredBytes = bufLen + 1;

    // Reuse existing text buffer if it's big enough; otherwise grow with a small minimum (e.g., 32 bytes)
    if (requiredBytes > token->textCapacity) {
        int newTextCap = requiredBytes < 32 ? 32 : requiredBytes;
        char* newText = realloc(token->text, (size_t)newTextCap);
        if (!newText) {
            return; // Out of memory
        }
        token->text = newText;
        token->textCapacity = newTextCap;
    }

    memcpy(token->text, charBuf, (size_t)bufLen);
    token->text[bufLen] = '\0';
    token->columnVisual = columnVisual;
    token->textLength = bufLen;
    token->colorId = settings.tokenColors[styleId];

    line->tokensCount++;
}

/// @brief returns true if anchor was smaller than end.
static inline bool getSelectionSmallLarge(uint32_t* smallSelectionPosition,
                                          uint32_t* smallSelectionLine,
                                          uint32_t* smallSelectionColumn,
                                          uint32_t* smallSelectionColumnVisual,
                                          // ----------------------------------
                                          uint32_t* largeSelectionPosition,
                                          uint32_t* largeSelectionLine,
                                          uint32_t* largeSelectionColumn,
                                          uint32_t* largeSelectionColumnVisual) {

    uint32_t cursorPosition = getPositionIndex_cursor();

    if (editor.cursor.anchorPosition < cursorPosition) {
        *smallSelectionPosition = editor.cursor.anchorPosition;
        *smallSelectionLine = editor.cursor.anchorLine;
        *smallSelectionColumn = editor.cursor.anchorColumn;
        *smallSelectionColumnVisual = editor.cursor.anchorColumnVisual;

        *largeSelectionPosition = cursorPosition;
        *largeSelectionLine = editor.cursor.line;
        *largeSelectionColumn = editor.cursor.column;
        *largeSelectionColumnVisual = editor.cursor.columnVisual;

        return true;
    }
    else {
        *largeSelectionPosition = editor.cursor.anchorPosition;
        *largeSelectionLine = editor.cursor.anchorLine;
        *largeSelectionColumn = editor.cursor.anchorColumn;
        *largeSelectionColumnVisual = editor.cursor.anchorColumnVisual;

        *smallSelectionPosition = cursorPosition;
        *smallSelectionLine = editor.cursor.line;
        *smallSelectionColumn = editor.cursor.column;
        *smallSelectionColumnVisual = editor.cursor.columnVisual;

        return false;
    }
}

void decode_selection_for_line(int ringBufferIndex, int indexLine) {
    uint32_t smallSelectionPosition;
    uint32_t smallSelectionLine;
    uint32_t smallSelectionColumn;
    uint32_t smallSelectionColumnVisual;
    // ---------------------------------
    uint32_t largeSelectionPosition;
    uint32_t largeSelectionLine;
    uint32_t largeSelectionColumn;
    uint32_t largeSelectionColumnVisual;
    //
    bool anchorIsSmallSelectionPosition = getSelectionSmallLarge(
        &smallSelectionPosition,
        &smallSelectionLine,
        &smallSelectionColumn,
        &smallSelectionColumnVisual,
        // -------------------------
        &largeSelectionPosition,
        &largeSelectionLine,
        &largeSelectionColumn,
        &largeSelectionColumnVisual);
    
    if (smallSelectionLine == indexLine) {
        if (largeSelectionLine == indexLine) {
            editor.cachedOverlays[ringBufferIndex].columnVisual = smallSelectionColumnVisual;
            editor.cachedOverlays[ringBufferIndex].widthVisual = largeSelectionColumnVisual - smallSelectionColumnVisual;
            editor.cachedOverlays[ringBufferIndex].colorId = settings.appColors.selectionColor;
        }
        else {
            editor.cachedOverlays[ringBufferIndex].columnVisual = smallSelectionColumnVisual;
            editor.cachedOverlays[ringBufferIndex].widthVisual = getLine_lastValidColumn(indexLine) + 1 - smallSelectionColumnVisual;
            editor.cachedOverlays[ringBufferIndex].colorId = settings.appColors.selectionColor;
        }
    }
    else if (largeSelectionLine == indexLine) {
        editor.cachedOverlays[ringBufferIndex].columnVisual = 0;
        editor.cachedOverlays[ringBufferIndex].widthVisual = largeSelectionColumnVisual;
        editor.cachedOverlays[ringBufferIndex].colorId = settings.appColors.selectionColor;
    }
    else if (indexLine > smallSelectionLine && indexLine < largeSelectionLine) {
        editor.cachedOverlays[ringBufferIndex].columnVisual = 0;
        editor.cachedOverlays[ringBufferIndex].widthVisual = getLine_lastValidColumn(indexLine) + 1;
        editor.cachedOverlays[ringBufferIndex].colorId = settings.appColors.selectionColor;
    }
    else {
        editor.cachedOverlays[ringBufferIndex].widthVisual = 0;
    }
}

void new_decodeLineTokens(int new_lowerBound, int loopLimit_argument, int view_startLineIndex, int scrollLeft, int viewportWidth) {
    int new_lineStart = 0;
    int new_lineEnd = -1;
    if (new_lowerBound < editor.linesCount && new_lowerBound != 0) {
        new_lineEnd = editor.lines[new_lowerBound - 1];
    }

    char local_charBuffer[2048];

    int ringBufferIndex = (editor.ringBufferIndexZero - 1) + (new_lowerBound - view_startLineIndex);
    if (ringBufferIndex >= editor.virtualCount) {
        ringBufferIndex -= editor.virtualCount;
    }

    const int local_characterWidth = font_state.char_width;

    int firstVisibleCol = (scrollLeft / local_characterWidth) - 1;
    if (firstVisibleCol < 0) {
        firstVisibleCol = 0;
    }
    const int lastVisibleCol = ((scrollLeft + viewportWidth + local_characterWidth - 1) / local_characterWidth) + 1;

    for (int indexLine = new_lowerBound; indexLine < loopLimit_argument; indexLine++) {
        ringBufferIndex++;
        if (ringBufferIndex >= editor.virtualCount) {
            ringBufferIndex = 0;
        }

        CachedLine* line = &editor.visibleLines[ringBufferIndex];
        line->tokensCount = 0; // Keep allocated token text buffers alive for reuse

        new_lineStart = new_lineEnd + 1;
        if (indexLine < editor.linesCount) {
            // fatal > 10 digits (max amount of digits in uint32)
            int len = snprintf(editor.visibleGutters[ringBufferIndex].text, editor.visibleGutters[ringBufferIndex].textCapacity, "%d", indexLine + 1);
            editor.visibleGutters[ringBufferIndex].textLength = len;
            editor.visibleGutters[ringBufferIndex].num_x = (ui.layout.editor.text.x - 12) - (len * font_state.char_width);
            new_lineEnd = editor.lines[indexLine];
        }
        else {
            // fatal > 10 digits (max amount of digits in uint32)
            editor.visibleGutters[ringBufferIndex].text[0] = '~';
            editor.visibleGutters[ringBufferIndex].text[1] = '\0';
            editor.visibleGutters[ringBufferIndex].textLength = 1;
            editor.visibleGutters[ringBufferIndex].num_x = (ui.layout.editor.text.x - 12) - (editor.visibleGutters[ringBufferIndex].textLength * font_state.char_width);
            new_lineEnd = new_lineStart;
        }

        if (editor.cursor.hasSelection) {
            decode_selection_for_line(ringBufferIndex, indexLine);
        }
        else {
            editor.cachedOverlays[ringBufferIndex].widthVisual = 0;
        }

        if (new_lineStart != new_lineEnd) {
            const int safeLineEnd = new_lineEnd < editor.styleCount ? new_lineEnd : editor.styleCount;

            int innerI = new_lineStart;
            int col = 0;

            // Fast-skip leading indentation AND everything left of firstVisibleCol
            while (innerI < safeLineEnd) {
                const uint8_t byte = editor.text[innerI];

                if (byte == 0x20) {
                    col++;
                    innerI++;
                }
                else if (byte == 0x09) {
                    col += 4 - (col & 3);
                    innerI++;
                }
                else if (col < firstVisibleCol) {
                    col++;
                    innerI++;
                    while (innerI < safeLineEnd && (editor.text[innerI] & 0xC0) == 0x80) {
                        innerI++;
                    }
                }
                else {
                    break;
                }
            }

            if (innerI >= safeLineEnd || col >= lastVisibleCol) {
                continue;
            }

            int countDrawnCharacters = col;

            while (innerI < safeLineEnd && col < lastVisibleCol) {
                int bufIdx = 0;
                const uint8_t initialStyleId = editor.style[innerI];

                while (innerI < safeLineEnd && bufIdx < 2044 && col < lastVisibleCol) {
                    const uint8_t byte = editor.text[innerI];

                    if (editor.style[innerI] != initialStyleId && byte != 0x20 && byte != 0x09) {
                        break;
                    }

                    innerI++;

                    if (byte == 0x20) {
                        col++;
                        local_charBuffer[bufIdx++] = ' ';
                        continue;
                    }

                    if (byte == 0x09) {
                        const int spacesNeeded = 4 - (col & 3);
                        col += spacesNeeded;

                        for (int s = 0; s < spacesNeeded; s++) {
                            local_charBuffer[bufIdx++] = ' ';
                        }
                        continue;
                    }

                    local_charBuffer[bufIdx++] = (char)byte;
                    if ((byte & 0x80) != 0) {
                        while (innerI < safeLineEnd && (editor.text[innerI] & 0xC0) == 0x80) {
                            local_charBuffer[bufIdx++] = (char)editor.text[innerI++];
                        }
                    }

                    col++;
                }

                while (bufIdx > 0 && local_charBuffer[bufIdx - 1] == ' ') {
                    bufIdx--;
                }

                if (bufIdx > 0) {
                    append_cached_token(
                        line,
                        local_charBuffer,
                        bufIdx,
                        countDrawnCharacters,
                        initialStyleId);
                }

                countDrawnCharacters = col;
            }
        }
        else {
            /*

TODO: this isn't working?

Two Details to Watch For

- Check append_cached_token for len == 0: Make sure append_cached_token handles len == 0 cleanly (e.g., malloc(1) or ensuring token->text != NULL and writing token->text[0] = '\0'). If append_cached_token calls malloc(len) directly without + 1, malloc(0) can return NULL on some C runtimes, which would still leave token->text == NULL when you later call memmove or realloc on it.
- Whitespace-only lines: Notice that lines containing only spaces or tabs (new_lineStart != new_lineEnd) hit the if branch, skip all whitespace in the first while loop, and hit if (innerI >= safeLineEnd) continue;—leaving line->tokensCount == 0 just like an empty line. If your text insertion logic expects every line to have at least 1 token, add the same empty token fallback right after the inner while loops when line->tokensCount == 0:

            */
            char emptyBuf[1] = { '\0' };
            append_cached_token(
                line,
                emptyBuf,
                0,
                0,
                0);
        }
    }
}

/// @brief (a large change in selection occurred this checks every visible line) // TODO: optimize the internals of this so you diff the previous selection bounds and determine exactly which visible lines need to be "decoded" for their selection?
void cursor_FORCE_DECODE_Selection(void) {
    int ringBufferIndex = editor.ringBufferIndexZero - 1;
    const int loopLimit_argument = editor.virtualIndexLine + editor.virtualCount;

    for (int indexLine = editor.virtualIndexLine; indexLine < loopLimit_argument; indexLine++) {
        ringBufferIndex++;
        if (ringBufferIndex >= editor.virtualCount) {
            ringBufferIndex = 0;
        }

        if (editor.cursor.hasSelection) {
            decode_selection_for_line(ringBufferIndex, indexLine);
        }
        else {
            editor.cachedOverlays[ringBufferIndex].widthVisual = 0;
        }
    }
}

void cursor_FORCE_DECODE_Selection_targetLineIndex(int indexLine) {
    int ringBufferIndex = toRingBufferIndex(indexLine);
    const int loopLimit_argument = editor.virtualIndexLine + editor.virtualCount;

    if (ringBufferIndex != -1) {
        if (editor.cursor.hasSelection) {
            decode_selection_for_line(ringBufferIndex, indexLine);
        }
        else {
            editor.cachedOverlays[ringBufferIndex].widthVisual = 0;
        }
    }
}

void forPurposeOfEditing_decodeLineTokens(int new_lowerBound, int loopLimit_argument, int view_startLineIndex, int scrollLeft, int viewportWidth) {
    int new_lineStart = 0;
    int new_lineEnd = -1;
    if (new_lowerBound < editor.linesCount && new_lowerBound != 0) {
        new_lineEnd = editor.lines[new_lowerBound - 1];
    }

    char local_charBuffer[2048];

    int ringBufferIndex = (editor.ringBufferIndexZero - 1) + (new_lowerBound - view_startLineIndex);
    if (ringBufferIndex >= editor.virtualCount) {
        ringBufferIndex -= editor.virtualCount;
    }

    const int local_characterWidth = font_state.char_width;

    int firstVisibleCol = (scrollLeft / local_characterWidth) - 1;
    if (firstVisibleCol < 0) {
        firstVisibleCol = 0;
    }
    const int lastVisibleCol = ((scrollLeft + viewportWidth + local_characterWidth - 1) / local_characterWidth) + 1;

    for (int indexLine = new_lowerBound; indexLine < loopLimit_argument; indexLine++) {
        ringBufferIndex++;
        if (ringBufferIndex >= editor.virtualCount) {
            ringBufferIndex = 0;
        }

        CachedLine* line = &editor.visibleLines[ringBufferIndex];
        line->tokensCount = 0; // Keep allocated token text buffers alive for reuse

        new_lineStart = new_lineEnd + 1;
        if (indexLine < editor.linesCount) {
            new_lineEnd = editor.lines[indexLine];
        }
        else {
            new_lineEnd = new_lineStart;
        }

        if (new_lineStart != new_lineEnd) {
            const int safeLineEnd = new_lineEnd < editor.styleCount ? new_lineEnd : editor.styleCount;

            int innerI = new_lineStart;
            int col = 0;

            // 1. Only skip characters strictly to the LEFT of firstVisibleCol (keep visible indentation!)
            while (innerI < safeLineEnd && col < firstVisibleCol) {
                const uint8_t byte = editor.text[innerI];

                if (byte == 0x20) {
                    col++;
                    innerI++;
                }
                else if (byte == 0x09) {
                    const int nextCol = col + (4 - (col & 3));
                    // If a tab crosses firstVisibleCol, stop here so its visible spaces are emitted
                    if (nextCol > firstVisibleCol) {
                        break;
                    }
                    col = nextCol;
                    innerI++;
                }
                else {
                    col++;
                    innerI++;
                    while (innerI < safeLineEnd && (editor.text[innerI] & 0xC0) == 0x80) {
                        innerI++;
                    }
                }
            }

            if (innerI < safeLineEnd && col < lastVisibleCol) {
                int countDrawnCharacters = col;

                while (innerI < safeLineEnd && col < lastVisibleCol) {
                    int bufIdx = 0;
                    const uint8_t initialStyleId = editor.style[innerI];

                    while (innerI < safeLineEnd && bufIdx < 2044 && col < lastVisibleCol) {
                        const uint8_t byte = editor.text[innerI];

                        if (editor.style[innerI] != initialStyleId && byte != 0x20 && byte != 0x09) {
                            break;
                        }

                        innerI++;

                        if (byte == 0x20) {
                            col++;
                            local_charBuffer[bufIdx++] = ' ';
                            continue;
                        }

                        if (byte == 0x09) {
                            const int spacesNeeded = 4 - (col & 3);
                            // If scrolled mid-tab, only emit the portion of the tab at or after firstVisibleCol
                            for (int s = 0; s < spacesNeeded; s++) {
                                if (col >= firstVisibleCol) {
                                    local_charBuffer[bufIdx++] = ' ';
                                }
                                col++;
                            }
                            if (countDrawnCharacters < firstVisibleCol) {
                                countDrawnCharacters = firstVisibleCol;
                            }
                            continue;
                        }

                        local_charBuffer[bufIdx++] = (char)byte;
                        if ((byte & 0x80) != 0) {
                            while (innerI < safeLineEnd && (editor.text[innerI] & 0xC0) == 0x80) {
                                local_charBuffer[bufIdx++] = (char)editor.text[innerI++];
                            }
                        }

                        col++;
                    }

                    // 2. Do NOT trim trailing spaces (`while (bufIdx > 0 && local_charBuffer[bufIdx - 1] == ' ') bufIdx--;` removed)

                    if (bufIdx > 0) {
                        append_cached_token(
                            line,
                            local_charBuffer,
                            bufIdx,
                            countDrawnCharacters,
                            initialStyleId);
                    }

                    countDrawnCharacters = col;
                }
            }
        }

        // 3. Fallback: Ensure blank lines (or lines scrolled completely past their end) always have 1 token
        if (line->tokensCount == 0) {
            char emptyBuf[1] = { '\0' };
            int startCol = firstVisibleCol;
            append_cached_token(
                line,
                emptyBuf,
                0,
                startCol,
                0);
        }
    }
}

void scroll_determine_scrolled_into_view(void) {
    int local_prevVli = editor.virtualIndexLine;
    int local_currVli = editor.scrollTop / font_state.line_height | 0;
    editor.virtualIndexLine = local_currVli;

    int diff = local_currVli - local_prevVli;

    int new_lowerBound = 0;

    if (diff != 0) {
        FINALIZE_EDIT_IF_PENDING();

        if (diff >= editor.virtualCount || diff <= -editor.virtualCount) {
            new_lowerBound = local_currVli;
            diff = editor.virtualCount; // Bound the loop run to the size of your screen viewport
        }
        else if (diff > 0) {
            new_lowerBound = local_prevVli + editor.virtualCount;
            editor.ringBufferIndexZero = (editor.ringBufferIndexZero + diff) % editor.virtualCount;
        }
        else {
            new_lowerBound = local_currVli;
            diff *= -1;
            editor.ringBufferIndexZero = (editor.ringBufferIndexZero - diff + editor.virtualCount) % editor.virtualCount;
        }

        new_decodeLineTokens(new_lowerBound, new_lowerBound + diff, local_currVli, editor.scrollLeft, editor.lastSeenEditorViewW);
    }
    else {
        // If diff is 0 (like a pure horizontal scroll), no newly visible lines need decoding
        new_lowerBound = 0;
        diff = 0;
    }
}

void setEditorAsFocusContext(void) {
    if (ui.focus.focusContextKind == FocusContextKind_Editor)
        return;
    
    ui.focus.focusContextKind = FocusContextKind_Editor;
    ui.focus.focusTarget = 0;
    mark_dirty(DirtyKind_Focus, ui.layout.app_area);
}

void editorRender_explicitlyFocused(void) {
    draw_rect_outline(ui.layout.editor.area, 0x00D946EF, 2);
}

getIndexFromX_Result ret_getIndexFromColumn_RESET(uint32_t targetColumn, uint32_t lineStart, uint32_t lineEnd) {
    uint32_t indexColumn = 0;
    uint32_t visualColumns = 0;
    uint32_t positionIndex = lineStart;

    while (positionIndex < lineEnd) {
        int charLength = 1;

        if (editor.text[positionIndex] == Ascii_Tab) {
            charLength = 4 - (visualColumns % 4);
        }

        // If the click is before the midpoint of this character/tab, target this index
        if (targetColumn == indexColumn) {
            return (getIndexFromX_Result){ .column = indexColumn, .columnVisual = visualColumns };
        }

        visualColumns += charLength;
        positionIndex++;
        indexColumn++;
    }

    return (getIndexFromX_Result){ .column = indexColumn, .columnVisual = visualColumns };
}

getIndexFromX_Result ret_getIndexFromX_RESET(int rx, uint32_t lineStart, uint32_t lineEnd) {
    uint32_t indexColumn = 0;
    uint32_t visualColumns = 0;
    uint32_t positionIndex = lineStart;

    while (positionIndex < lineEnd) {
        int charLength = 1;

        if (editor.text[positionIndex] == Ascii_Tab) {
            charLength = 4 - (visualColumns % 4);
        }

        // Calculate pixel boundaries for the current character
        int charLeftX = visualColumns * font_state.char_width;
        int charRightX = (visualColumns + charLength) * font_state.char_width;
        int charMidpointX = charLeftX + (charRightX - charLeftX) / 2;

        // If the click is before the midpoint of this character/tab, target this index
        if (rx < charMidpointX) {
            return (getIndexFromX_Result){ .column = indexColumn, .columnVisual = visualColumns };
        }

        visualColumns += charLength;
        positionIndex++;
        indexColumn++;
    }

    return (getIndexFromX_Result){ .column = indexColumn, .columnVisual = visualColumns };
}

uint32_t getEntireLineVisualWidth(uint32_t lineStart, uint32_t lineEnd) {
    uint32_t indexColumn = 0;
    uint32_t visualColumns = 0;
    uint32_t positionIndex = lineStart;

    while (positionIndex < lineEnd) {
        int charLength = 1;

        if (editor.text[positionIndex] == Ascii_Tab) {
            charLength = 4 - (visualColumns % 4);
        }

        visualColumns += charLength;
        positionIndex++;
        indexColumn++;
    }

    return visualColumns;
}

getLineAndColumnIndices_RESULT getLineAndColumnIndices(uint32_t positionIndex) {
    uint32_t left = 0;
    uint32_t right = editor.linesCount - 1;

    uint32_t indexLine = -1;
    uint32_t indexColumn = -1;

    while (left <= right) {
        uint32_t mid = floor(((double)(left + right)) / 2);

        if (editor.lines[mid] >= positionIndex) {
            indexLine = mid;

            if (editor.lines[mid] == positionIndex) {
                break;
            }

            right = mid - 1;
        }
        else if (editor.lines[mid] < positionIndex) {
            left = mid + 1;
        }
        else {
            return (getLineAndColumnIndices_RESULT){ .success = false }; // NaN
        }
    }

    if (indexLine == -1) {
        return (getLineAndColumnIndices_RESULT){ .success = false }; // NaN
    }

    if (indexLine == 0) {
        indexColumn = positionIndex;
    }
    else {
        indexColumn = positionIndex - (editor.lines[indexLine - 1] + 1);
    }

    return (getLineAndColumnIndices_RESULT){ .success = true, .line=indexLine, .column=indexColumn };
}

/// @brief Why does this exist? 
uint32_t getLineEnd_pos(uint32_t indexLine) {
    if (indexLine < editor.linesCount) {
        if (indexLine == 0) {
            return editor.lines[indexLine];
        }
        else {
            return editor.lines[indexLine];
        }
    }
    return 0;
}

CharacterKind getCharacterCurrent_KIND(uint32_t column, uint32_t positionIndex, uint32_t lineEnd) {
    if (column < lineEnd) {
        return CHAR_KIND_TABLE[editor.text[positionIndex]];
    }
    else {
        return CharacterKind_None;
    }
}

CharacterKind getCharacterPrevious_KIND(uint32_t column, uint32_t positionIndex) {
    if (column != 0) {
        return CHAR_KIND_TABLE[editor.text[positionIndex - 1]];
    }
    else {
        return CharacterKind_None;
    }
}

void editorLButtonDown_detailRankOne(bool shiftKey, int indexLineClicked, int indexColumnClicked, int indexColumnClickedVisual) {
    editor.cursor.line = indexLineClicked;
    editor.cursor.column = indexColumnClicked;
    editor.cursor.columnVisual = indexColumnClickedVisual;
    editor.cursor.columnVisualSTORED = editor.cursor.columnVisual;

    if (shiftKey) {
        editor.cursor.hasSelection = true;
        cursor_FORCE_DECODE_Selection();
    }
    else {
        editor.cursor.anchorPosition = getPositionIndex_cursor();
        editor.cursor.anchorColumnVisual = editor.cursor.columnVisual;
        editor.cursor.anchorLine = editor.cursor.line;
        cursor_CLEAR_Selection();
    }
    mark_dirty(DirtyKind_Cursor, ui.layout.editor.area);
    mark_dirty(DirtyKind_Status, ui.layout.footer.area);
}

void editorLButtonDown_detailRankTwo(bool shiftKey, int indexLineClicked, int indexColumnClicked, int indexColumnClickedVisual) {
    if (shiftKey) {
        editorLButtonDown_detailRankOne(shiftKey, indexLineClicked, indexColumnClicked, indexColumnClickedVisual);
        return;
    }

    editor.cursor.hasSelection = true;

    editor.cursor.line = indexLineClicked;
    editor.cursor.column = indexColumnClicked;
    editor.cursor.columnVisual = indexColumnClickedVisual;
    uint32_t positionIndex = getPositionIndex_cursor();
    
    LineSpan lineSpan = getLineBoundaryPositions(editor.cursor.line);
    int line_start = lineSpan.start;
    int line_end = lineSpan.end;

    CharacterKind leftCharacterKind = getCharacterPrevious_KIND(editor.cursor.column, positionIndex);
    CharacterKind rightCharacterKind = getCharacterCurrent_KIND(editor.cursor.column, positionIndex, line_end);

    if (leftCharacterKind == rightCharacterKind) {
        CharacterKind goalCharacterKind = rightCharacterKind;

        uint32_t tempIndexColumn = editor.cursor.column;
        uint32_t tempIndexColumnVisual = editor.cursor.columnVisual;
        uint32_t tempPositionIndex = getPositionIndex_overload(editor.cursor.line, tempIndexColumn);
        while (tempIndexColumn > 0) {
            tempIndexColumn--;
            tempIndexColumnVisual--; // TODO: if '\t'
            tempPositionIndex--;
            leftCharacterKind = getCharacterPrevious_KIND(tempIndexColumn, tempPositionIndex);
            if (leftCharacterKind != goalCharacterKind) {
                editor.cursor.anchorPosition = tempPositionIndex;
                editor.cursor.anchorColumnVisual = tempIndexColumnVisual;
                break;
            }
        }

        uint32_t lineLength = line_end - line_start;
        bool rightWasFound = false;
        tempIndexColumn = editor.cursor.column;
        tempIndexColumnVisual = editor.cursor.columnVisual;
        tempPositionIndex = getPositionIndex_overload(editor.cursor.line, tempIndexColumn);
        while (tempIndexColumn < lineLength) {
            tempIndexColumn++;
            tempIndexColumnVisual++; // TODO: if '\t'
            tempPositionIndex++;
            rightCharacterKind = getCharacterCurrent_KIND(tempIndexColumn, tempPositionIndex, line_end);
            if (rightCharacterKind != goalCharacterKind) {
                editor.cursor.column = tempIndexColumn;
                editor.cursor.columnVisual = tempIndexColumnVisual;
                rightWasFound = true;
                break;
            }
        }

        if (!rightWasFound) {
            // end of line
            editor.cursor.column = tempIndexColumn;
            editor.cursor.columnVisual = tempIndexColumnVisual;
        }

        mark_dirty(DirtyKind_Cursor, ui.layout.editor.area);
        mark_dirty(DirtyKind_Status, ui.layout.footer.area);
        cursor_FORCE_DECODE_Selection_targetLineIndex(editor.cursor.line);
    }
    else if (leftCharacterKind > rightCharacterKind) {
        CharacterKind goalCharacterKind = leftCharacterKind;

        uint32_t tempIndexColumn = editor.cursor.column;
        uint32_t tempIndexColumnVisual = editor.cursor.columnVisual;
        uint32_t originalPositionIndex = getPositionIndex_overload(editor.cursor.line, tempIndexColumn);
        uint32_t tempPositionIndex = originalPositionIndex;

        while (editor.cursor.column > 0) {
            tempIndexColumn--;
            tempIndexColumnVisual--; // TODO: if '\t'
            tempPositionIndex--;
            leftCharacterKind = getCharacterPrevious_KIND(tempIndexColumn, tempPositionIndex);
            if (leftCharacterKind != goalCharacterKind) {
                editor.cursor.anchorPosition = tempPositionIndex;
                editor.cursor.columnVisual = tempIndexColumnVisual;
                break;
            }
        }

        //editor.cursor.selectionEnd = originalPositionIndex;
        //editor.cursor.selectionIndexColumnVISUALEnd = editor.cursor.columnVisual;

        mark_dirty(DirtyKind_Cursor, ui.layout.editor.area);
        mark_dirty(DirtyKind_Status, ui.layout.footer.area);
        cursor_FORCE_DECODE_Selection_targetLineIndex(editor.cursor.line);
    }
    else {
        CharacterKind goalCharacterKind = rightCharacterKind;

        uint32_t positionIndex = getPositionIndex_overload(editor.cursor.line, editor.cursor.column);
        editor.cursor.anchorPosition = positionIndex;
        editor.cursor.columnVisual = editor.cursor.columnVisual;

        uint32_t lineLength = line_end - line_start;
        bool rightWasFound = false;

        while (editor.cursor.column < lineLength) {
            editor.cursor.column++;
            editor.cursor.columnVisual++;
            positionIndex++;
            rightCharacterKind = getCharacterCurrent_KIND(editor.cursor.column, positionIndex, line_end);
            if (rightCharacterKind != goalCharacterKind) {
                rightWasFound = true;
                break;
            }
        }

        if (!rightWasFound) {
            //// end of line
            //editor.cursor.selectionEnd = positionIndex;
            //editor.cursor.selectionIndexColumnVISUALEnd = editor.cursor.columnVisual;
        }

        mark_dirty(DirtyKind_Cursor, ui.layout.editor.area);
        mark_dirty(DirtyKind_Status, ui.layout.footer.area);
        cursor_FORCE_DECODE_Selection_targetLineIndex(editor.cursor.line);
    }

    bool anchorIsSmallSelectionPosition = getSelectionSmallLarge(
        &editor.cursor.detailSelection.small_origin_position,
        &editor.cursor.detailSelection.small_origin_line,
        &editor.cursor.detailSelection.small_origin_column,
        &editor.cursor.detailSelection.small_origin_columnVisual,
        // -------------------------
        &editor.cursor.detailSelection.large_origin_position,
        &editor.cursor.detailSelection.large_origin_line,
        &editor.cursor.detailSelection.large_origin_column,
        &editor.cursor.detailSelection.large_origin_columnVisual);

    editor.cursor.detailSelection.isLessenable = false;
    editor.cursor.detailSelection.previousDetailRank2 = DetailRank2_Origin;
}

void editorLButtonDown_detailRankThree(bool shiftKey, int indexLineClicked, int indexColumnClicked, int indexColumnClickedVisual) {
    if (shiftKey) {
        editorLButtonDown_detailRankOne(shiftKey, indexLineClicked, indexColumnClicked, indexColumnClickedVisual);
        return;
    }

    editor.cursor.line = indexLineClicked;
    editor.cursor.column = indexColumnClicked;
    editor.cursor.columnVisual = indexColumnClicked;
    
    editor.cursor.hasSelection = true;

    editor.cursor.anchorPosition = getPositionIndex_overload(editor.cursor.line, 0);
    editor.cursor.anchorLine = editor.cursor.line;
    editor.cursor.anchorColumn = 0;
    editor.cursor.anchorColumnVisual = 0;
    
    editor.cursor.detailSelection.rank3OriginLine = editor.cursor.line;

    if (editor.cursor.line == editor.linesCount - 1) {
        editor.cursor.column = getLine_lastValidColumn(editor.cursor.line);
        LineSpan lineSpan = getLineBoundaryPositions(editor.cursor.line);
        editor.cursor.columnVisual = getEntireLineVisualWidth(lineSpan.start, lineSpan.end);
        mark_dirty(DirtyKind_Cursor, ui.layout.editor.area);
        mark_dirty(DirtyKind_Status, ui.layout.footer.area);
        cursor_FORCE_DECODE_Selection_targetLineIndex(indexLineClicked);
        cursor_FORCE_DECODE_Selection_targetLineIndex(editor.cursor.line);
    }
    else {
        editor.cursor.line++;
        editor.cursor.column = 0;
        editor.cursor.columnVisual = 0;
        //LineSpan lineSpan = getLineBoundaryPositions(editor.cursor.line);
        mark_dirty(DirtyKind_Cursor, ui.layout.editor.area);
        mark_dirty(DirtyKind_Status, ui.layout.footer.area);
        cursor_FORCE_DECODE_Selection_targetLineIndex(indexLineClicked);
        cursor_FORCE_DECODE_Selection_targetLineIndex(editor.cursor.line);
    }

    //if (editor.cursor.anchorPosition < editor.cursor.selectionEnd) {
    //    editor.cursor.detailSelection.smallPosition = editor.cursor.anchorPosition;
    //    editor.cursor.detailSelection.largePosition = editor.cursor.selectionEnd;
    //    editor.cursor.detailSelection.smallColumnVisual = editor.cursor.selectionIndexColumnVISUALAnchor;
    //    editor.cursor.detailSelection.largeColumnVisual = editor.cursor.selectionIndexColumnVISUALEnd;
    //}
    //else {
    //    editor.cursor.detailSelection.smallPosition = editor.cursor.selectionEnd;
    //    editor.cursor.detailSelection.largePosition = editor.cursor.anchorPosition;
    //    editor.cursor.detailSelection.smallColumnVisual = editor.cursor.selectionIndexColumnVISUALEnd;
    //    editor.cursor.detailSelection.largeColumnVisual = editor.cursor.selectionIndexColumnVISUALAnchor;
    //}
}

void editorLButtonDown(HWND hwnd, UINT msg, bool shiftKey) {
    FINALIZE_EDIT_IF_PENDING();

    if (point_in_rect_aaa(ui.layout.editor.text)) {
        if (editor.linesCount > 0) {
            SetCapture(hwnd);
            ui.mouse.currentDragMode = DragMode_Text;
            ui.mouse.dragId = DragId_Editor_Text;

            int rX = max_int(0, ui.mouse.x - ui.layout.editor.text.x + editor.scrollLeft);
            int rY = max_int(0, ui.mouse.y - ui.layout.editor.text.y + editor.scrollTop);

            int indexColumn = (int)lround((double)rX / font_state.char_width);
            int indexLine = rY / font_state.line_height; // operands are max_int to >0
            int indexColumnVisual = indexColumn;

            if (indexLine >= editor.linesCount) {
                indexLine = editor.linesCount - 1;
            }

            LineSpan lineSpan = getLineBoundaryPositions(indexLine);

            //if (editor.cursor.line == indexLine) {
            //    //if (rX >= cursor_cursorTranslateXValue) {
            //    //    ret_getIndexFromX_sameLine_newRxIsLarger(rX, ret_getLineBoundaryPositions_start, ret_getLineBoundaryPositions_end, editor.cursor.column, editor.cursor.columnVisual);
            //    //}
            //    //else {
            //    //    ret_getIndexFromX_sameLine_newRxIsSmaller(rX, ret_getLineBoundaryPositions_start, editor.cursor.column, editor.cursor.columnVisual);
            //    //}
            //}
            //else {
            //    getIndexFromX_Result result = ret_getIndexFromX_RESET(rX, lineSpan.start, lineSpan.end);
            //}

            getIndexFromX_Result result = ret_getIndexFromX_RESET(rX, lineSpan.start, lineSpan.end);
            indexColumn = result.column;
            indexColumnVisual = result.columnVisual;

            int lastValidIndexColumn = getLine_lastValidColumn(indexLine);
            if (indexColumn > lastValidIndexColumn) {
                indexColumn = lastValidIndexColumn;
            }

            //if (editor.cursor.line == indexLine && editor.cursor.column == indexColumn) {
            //    return;
            //}

            if (ui.mouse.clickCount % 3 == 0) {
                ui.mouse.detailRank = 3;
                editorLButtonDown_detailRankThree(shiftKey, indexLine, indexColumn, indexColumnVisual);
            }
            else if (ui.mouse.clickCount % 2 == 0) {
                ui.mouse.detailRank = 2;
                editorLButtonDown_detailRankTwo(shiftKey, indexLine, indexColumn, indexColumnVisual);
            }
            else {
                ui.mouse.detailRank = 1;
                editorLButtonDown_detailRankOne(shiftKey, indexLine, indexColumn, indexColumnVisual);
            }
        }
    }
    else if (point_in_rect_aaa(ui.layout.editor.verticalScroll)) {
        if (vscrollbar_handle_mouse(DragId_Editor_VerticalScroll, msg, ui.layout.editor.verticalScroll, ui.layout.editor.contentHeight, ui.layout.editor.text.h, &editor.scrollTop, DirtyKind_Editor, ui.layout.editor.area, hwnd)) {
            scroll_determine_scrolled_into_view();
        }
        // Update editor.scrollTop & set ui.dirty_flags |= DirtyKind_Editor
    }
    else if (hscrollbar_handle_mouse(DragId_Editor_HorizontalScroll, msg, ui.layout.editor.horizontalScroll, ui.layout.editor.contentWidth, ui.layout.editor.text.w, &editor.scrollLeft, DirtyKind_Editor, ui.layout.editor.area, hwnd)) {

    }
}

void editorMouseMove(void) {
}

void editorMouseMove_activeId_detailRankOne(uint32_t indexLine, uint32_t indexColumn, uint32_t indexColumnVisual) {
    editor.cursor.line = indexLine;
    editor.cursor.column = indexColumn;
    editor.cursor.columnVisual = indexColumnVisual;
    editor.cursor.columnVisualSTORED = editor.cursor.columnVisual;
    editor.cursor.hasSelection = true;
    
    cursor_FORCE_DECODE_Selection();
    mark_dirty(DirtyKind_Cursor, ui.layout.editor.area);
    mark_dirty(DirtyKind_Status, ui.layout.footer.area);
}

void editorMouseMove_activeId_detailRankTwo_furtherNegative(uint32_t indexLineClicked, uint32_t indexColumnClicked, uint32_t indexColumnClickedVisual, uint32_t positionIndexClicked, uint32_t currentPositionIndex) {
    editor.cursor.line = indexLineClicked;
    editor.cursor.column = indexColumnClicked;
    editor.cursor.columnVisual = indexColumnClickedVisual;
    uint32_t positionIndex = positionIndexClicked;

    CharacterKind goalCharacterKind = getCharacterCurrent_KIND(editor.cursor.column, positionIndex, getLineEnd_pos(editor.cursor.line));
    uint32_t tempPositionIndex = positionIndex;

    while (editor.cursor.column > 0) {
        // TODO: This is missing at minimum tab width logic here, probably within every other place in this function too.
        CharacterKind leftCharacterKind = getCharacterPrevious_KIND(editor.cursor.column, tempPositionIndex);
        if (leftCharacterKind != goalCharacterKind) {
            break;
        }
        tempPositionIndex--;
        editor.cursor.column--;
        editor.cursor.columnVisual--;
    }

    // ----

    editor.cursor.detailSelection.lessen_position = positionIndexClicked;
    editor.cursor.detailSelection.lessen_line = indexLineClicked;
    editor.cursor.detailSelection.lessen_column = indexColumnClicked;
    editor.cursor.detailSelection.lessen_columnVisual = indexColumnClickedVisual;

    LineSpan lineSpan = getLineBoundaryPositions(editor.cursor.line);
    uint32_t line_end = lineSpan.end;
    uint32_t lineLength = line_end - lineSpan.start;

    while (editor.cursor.detailSelection.lessen_column < lineLength) {

        editor.cursor.detailSelection.lessen_position++;
        editor.cursor.detailSelection.lessen_column++;
        editor.cursor.detailSelection.lessen_columnVisual++;

        CharacterKind rightCharacterKind = getCharacterCurrent_KIND(editor.cursor.detailSelection.lessen_column, editor.cursor.detailSelection.lessen_position, line_end);
        if (rightCharacterKind != goalCharacterKind) {
            break;
        }
    }
}

void editorMouseMove_activeId_detailRankTwo_furtherPositive(uint32_t indexLineClicked, uint32_t indexColumnClicked, uint32_t indexColumnClickedVisual, uint32_t positionIndexClicked, uint32_t currentPositionIndex) {
    LineSpan lineSpan = getLineBoundaryPositions(editor.cursor.line);
    uint32_t line_end = lineSpan.end;
    uint32_t lineLength = line_end - lineSpan.start;

    editor.cursor.line = indexLineClicked;
    editor.cursor.column = indexColumnClicked;
    editor.cursor.columnVisual = indexColumnClickedVisual;
    uint32_t positionIndex = positionIndexClicked;
    
    CharacterKind leftCharacterKind = getCharacterPrevious_KIND(editor.cursor.column, positionIndex);
    CharacterKind goalCharacterKind = leftCharacterKind;
    
    while (editor.cursor.column < lineLength) {
        CharacterKind rightCharacterKind = getCharacterCurrent_KIND(editor.cursor.column, positionIndex, line_end);
        if (rightCharacterKind != goalCharacterKind) {
            break;
        }
        positionIndex++;
        editor.cursor.column++;
        editor.cursor.columnVisual++;
    }

    // ----
    
    editor.cursor.detailSelection.lessen_position = positionIndexClicked;
    editor.cursor.detailSelection.lessen_line = indexLineClicked;
    editor.cursor.detailSelection.lessen_column = indexColumnClicked;
    editor.cursor.detailSelection.lessen_columnVisual = indexColumnClickedVisual;

    while (editor.cursor.detailSelection.lessen_column > 0) {
        editor.cursor.detailSelection.lessen_position--;
        editor.cursor.detailSelection.lessen_column--;
        editor.cursor.detailSelection.lessen_columnVisual--;

        CharacterKind leftCharacterKind = getCharacterPrevious_KIND(editor.cursor.detailSelection.lessen_column, editor.cursor.detailSelection.lessen_position);
        if (leftCharacterKind != goalCharacterKind) {
            break;
        }
    }
}

void editorMouseMove_activeId_detailRankTwo_lessenNegative(uint32_t indexLineClicked, uint32_t indexColumnClicked, uint32_t indexColumnClickedVisual, uint32_t positionIndexClicked, uint32_t currentPositionIndex) {
    editor.cursor.line = editor.cursor.detailSelection.lessen_line;
    editor.cursor.column = editor.cursor.detailSelection.lessen_column;
    editor.cursor.columnVisual = editor.cursor.detailSelection.lessen_columnVisual;

    CharacterKind goalCharacterKind = getCharacterCurrent_KIND(editor.cursor.column, positionIndexClicked, getLineEnd_pos(editor.cursor.line));

    editor.cursor.detailSelection.lessen_position = positionIndexClicked;
    editor.cursor.detailSelection.lessen_line = indexLineClicked;
    editor.cursor.detailSelection.lessen_column = indexColumnClicked;
    editor.cursor.detailSelection.lessen_columnVisual = indexColumnClickedVisual;

    LineSpan lineSpan = getLineBoundaryPositions(editor.cursor.line);
    uint32_t line_end = lineSpan.end;
    uint32_t lineLength = line_end - lineSpan.start;

    while (editor.cursor.detailSelection.lessen_column < lineLength) {

        editor.cursor.detailSelection.lessen_position++;
        editor.cursor.detailSelection.lessen_column++;
        editor.cursor.detailSelection.lessen_columnVisual++;

        CharacterKind rightCharacterKind = getCharacterCurrent_KIND(editor.cursor.detailSelection.lessen_column, editor.cursor.detailSelection.lessen_position, line_end);
        if (rightCharacterKind != goalCharacterKind) {
            break;
        }
    }
}

void editorMouseMove_activeId_detailRankTwo_lessenPositive(uint32_t indexLineClicked, uint32_t indexColumnClicked, uint32_t indexColumnClickedVisual, uint32_t positionIndexClicked, uint32_t currentPositionIndex) {
    editor.cursor.line = editor.cursor.detailSelection.lessen_line;
    editor.cursor.column = editor.cursor.detailSelection.lessen_column;
    editor.cursor.columnVisual = editor.cursor.detailSelection.lessen_columnVisual;

    CharacterKind leftCharacterKind = getCharacterPrevious_KIND(editor.cursor.column, getPositionIndex_cursor());
    CharacterKind goalCharacterKind = leftCharacterKind;

    editor.cursor.detailSelection.lessen_position = positionIndexClicked;
    editor.cursor.detailSelection.lessen_line = indexLineClicked;
    editor.cursor.detailSelection.lessen_column = indexColumnClicked;
    editor.cursor.detailSelection.lessen_columnVisual = indexColumnClickedVisual;

    // TODO: You'd actually need a while loop here so you continually do a lessen if they manage to move their cursor super far or something.
    // but then at what point do you just reset to origin and then further positive from origin?
    //
    // Retrospective comment: like, another while loop beyond the one that is currently here lol
    while (editor.cursor.detailSelection.lessen_column > 0) {
        editor.cursor.detailSelection.lessen_position--;
        editor.cursor.detailSelection.lessen_column--;
        editor.cursor.detailSelection.lessen_columnVisual--;

        CharacterKind leftCharacterKind = getCharacterPrevious_KIND(editor.cursor.detailSelection.lessen_column, editor.cursor.detailSelection.lessen_position);
        if (leftCharacterKind != goalCharacterKind) {
            break;
        }
    }
}

void editorMouseMove_activeId_detailRankTwo_swapFromPositiveToOrigin(uint32_t indexLineClicked, uint32_t indexColumnClicked, uint32_t indexColumnClickedVisual, uint32_t positionIndexClicked, uint32_t currentPositionIndex) {
    editor.cursor.line = editor.cursor.detailSelection.large_origin_line;
    editor.cursor.column = editor.cursor.detailSelection.large_origin_column;
    editor.cursor.columnVisual = editor.cursor.detailSelection.large_origin_columnVisual;

    editor.cursor.detailSelection.previousDetailRank2 = DetailRank2_Origin;

    // TODO: both of the lessen are bugged I think. They're not correctly determining the lessen...
    // ...I might be done though for today.
}

void editorMouseMove_activeId_detailRankTwo_swapFromNegativeToOrigin(uint32_t indexLineClicked, uint32_t indexColumnClicked, uint32_t indexColumnClickedVisual, uint32_t positionIndexClicked, uint32_t currentPositionIndex) {
    editor.cursor.anchorPosition = editor.cursor.detailSelection.small_origin_position;
    editor.cursor.anchorLine = editor.cursor.detailSelection.small_origin_line;
    editor.cursor.anchorColumn = editor.cursor.detailSelection.small_origin_column;
    editor.cursor.anchorColumnVisual = editor.cursor.detailSelection.small_origin_columnVisual;

    editor.cursor.line = editor.cursor.detailSelection.large_origin_line;
    editor.cursor.column = editor.cursor.detailSelection.large_origin_column;
    editor.cursor.columnVisual = editor.cursor.detailSelection.large_origin_columnVisual;

    editor.cursor.detailSelection.previousDetailRank2 = DetailRank2_Origin;
}

/// @brief This function does nothing, but 'editorMouseMove_activeId_detailRankTwo_swapFromOriginToNegative' is necessary and this function just keeps the pattern.
void editorMouseMove_activeId_detailRankTwo_swapFromOriginToPositive(uint32_t indexLineClicked, uint32_t indexColumnClicked, uint32_t indexColumnClickedVisual, uint32_t positionIndexClicked, uint32_t currentPositionIndex) {
    
}

void editorMouseMove_activeId_detailRankTwo_swapFromOriginToNegative(uint32_t indexLineClicked, uint32_t indexColumnClicked, uint32_t indexColumnClickedVisual, uint32_t positionIndexClicked, uint32_t currentPositionIndex) {
    editor.cursor.line = editor.cursor.detailSelection.small_origin_line;
    editor.cursor.column = editor.cursor.detailSelection.small_origin_column;
    editor.cursor.columnVisual = editor.cursor.detailSelection.small_origin_columnVisual;

    editor.cursor.anchorPosition = editor.cursor.detailSelection.large_origin_position;
    editor.cursor.anchorLine = editor.cursor.detailSelection.large_origin_line;
    editor.cursor.anchorColumn = editor.cursor.detailSelection.large_origin_column;
    editor.cursor.anchorColumnVisual = editor.cursor.detailSelection.large_origin_columnVisual;

    editor.cursor.detailSelection.previousDetailRank2 = DetailRank2_Negative;
}

void editorMouseMove_activeId_detailRankTwo(uint32_t indexLineClicked, uint32_t indexColumnClicked, uint32_t indexColumnClickedVisual) {
    uint32_t currentPositionIndex = getPositionIndex_cursor();
    uint32_t positionIndexClicked = getPositionIndex_overload(indexLineClicked, indexColumnClicked);

    if (editor.cursor.detailSelection.previousDetailRank2 == DetailRank2_Origin) {
        // During 'DetailRank2_Origin'
        // - large position is the cursor
        // - small position is the anchor
        if (positionIndexClicked > currentPositionIndex) {
            editorMouseMove_activeId_detailRankTwo_swapFromOriginToPositive(indexLineClicked, indexColumnClicked, indexColumnClickedVisual, positionIndexClicked, currentPositionIndex);
            editorMouseMove_activeId_detailRankTwo_furtherPositive(indexLineClicked, indexColumnClicked, indexColumnClickedVisual, positionIndexClicked, currentPositionIndex);
        }
        else if (positionIndexClicked < editor.cursor.anchorPosition) {
            editorMouseMove_activeId_detailRankTwo_swapFromOriginToNegative(indexLineClicked, indexColumnClicked, indexColumnClickedVisual, positionIndexClicked, currentPositionIndex);
            editorMouseMove_activeId_detailRankTwo_furtherNegative(indexLineClicked, indexColumnClicked, indexColumnClickedVisual, positionIndexClicked, currentPositionIndex);
        }
    }
    else if (editor.cursor.detailSelection.previousDetailRank2 == DetailRank2_Positive) {
        // During 'DetailRank2_Positive':
        // - large position is the cursor
        // - small position is the anchor
        if (positionIndexClicked > currentPositionIndex) {
            editorMouseMove_activeId_detailRankTwo_furtherPositive(indexLineClicked, indexColumnClicked, indexColumnClickedVisual, positionIndexClicked, currentPositionIndex);
        }
        else if (positionIndexClicked <= editor.cursor.detailSelection.small_origin_position) {
            editorMouseMove_activeId_detailRankTwo_swapFromPositiveToOrigin(indexLineClicked, indexColumnClicked, indexColumnClickedVisual, positionIndexClicked, currentPositionIndex);
            // TODO: swapFromOriginToNegative here
            editorMouseMove_activeId_detailRankTwo_furtherNegative(indexLineClicked, indexColumnClicked, indexColumnClickedVisual, positionIndexClicked, currentPositionIndex);
        }
        else if (positionIndexClicked <= editor.cursor.detailSelection.large_origin_position) {
            editorMouseMove_activeId_detailRankTwo_swapFromPositiveToOrigin(indexLineClicked, indexColumnClicked, indexColumnClickedVisual, positionIndexClicked, currentPositionIndex);
        }
        else if (positionIndexClicked <= editor.cursor.detailSelection.lessen_position) {
            editorMouseMove_activeId_detailRankTwo_lessenPositive(indexLineClicked, indexColumnClicked, indexColumnClickedVisual, positionIndexClicked, currentPositionIndex);
        }
    }
    else if (editor.cursor.detailSelection.previousDetailRank2 == DetailRank2_Negative) {
        // During 'DetailRank2_Negative':
        // - large position is the anchor
        // - small position is the cursor
        if (positionIndexClicked < currentPositionIndex) {
            editorMouseMove_activeId_detailRankTwo_furtherNegative(indexLineClicked, indexColumnClicked, indexColumnClickedVisual, positionIndexClicked, currentPositionIndex);
        }
        else if (positionIndexClicked >= editor.cursor.detailSelection.large_origin_position) {
            editorMouseMove_activeId_detailRankTwo_swapFromNegativeToOrigin(indexLineClicked, indexColumnClicked, indexColumnClickedVisual, positionIndexClicked, currentPositionIndex);
            // TODO: swapFromOriginToPositve here
            editorMouseMove_activeId_detailRankTwo_furtherPositive(indexLineClicked, indexColumnClicked, indexColumnClickedVisual, positionIndexClicked, currentPositionIndex);
        }
        else if (positionIndexClicked >= editor.cursor.detailSelection.small_origin_position) {
            editorMouseMove_activeId_detailRankTwo_swapFromNegativeToOrigin(indexLineClicked, indexColumnClicked, indexColumnClickedVisual, positionIndexClicked, currentPositionIndex);
        }
        else if (positionIndexClicked >= editor.cursor.detailSelection.lessen_position) {
            editorMouseMove_activeId_detailRankTwo_lessenNegative(indexLineClicked, indexColumnClicked, indexColumnClickedVisual, positionIndexClicked, currentPositionIndex);
        }
    }

    cursor_FORCE_DECODE_Selection();
    mark_dirty(DirtyKind_Cursor, ui.layout.editor.area);
    mark_dirty(DirtyKind_Status, ui.layout.footer.area);
}

void editorMouseMove_activeId(void) {
    if (!ui.mouse.isDown || editor.linesCount <= 0 || !point_in_rect_aaa(ui.layout.editor.text)) {
        return;
    }

    //// Fast inline rounding when rX >= 0:
    // uint32_t indexColumn = (uint32_t)(rX / EDI_characterWidth + 0.5);

    //// Using float (fast and usually plenty of precision for pixel math)
    //int indexColumn = (int)lroundf((float)rX / font_state.char_width);

    //// Or using double
    //int indexColumn = (int)lround((double)rX / font_state.char_width);

    int rX = max_int(0, ui.mouse.x - ui.layout.editor.text.x + editor.scrollLeft);
    int rY = max_int(0, ui.mouse.y - ui.layout.editor.text.y + editor.scrollTop);

    int indexColumn = (int)lround((double)rX / font_state.char_width);
    int indexLine = rY / font_state.line_height; // operands are max_int to >0
    int indexColumnVisual = indexColumn;

    if (indexLine >= editor.linesCount) {
        indexLine = editor.linesCount - 1;
    }

    LineSpan lineSpan = getLineBoundaryPositions(indexLine);

    //if (editor.cursor.line == indexLine) {
    //    //if (rX >= cursor_cursorTranslateXValue) {
    //    //    ret_getIndexFromX_sameLine_newRxIsLarger(rX, ret_getLineBoundaryPositions_start, ret_getLineBoundaryPositions_end, editor.cursor.column, editor.cursor.columnVisual);
    //    //}
    //    //else {
    //    //    ret_getIndexFromX_sameLine_newRxIsSmaller(rX, ret_getLineBoundaryPositions_start, editor.cursor.column, editor.cursor.columnVisual);
    //    //}
    //}
    //else {
    //    getIndexFromX_Result result = ret_getIndexFromX_RESET(rX, lineSpan.start, lineSpan.end);
    //}

    getIndexFromX_Result result = ret_getIndexFromX_RESET(rX, lineSpan.start, lineSpan.end);
    indexColumn = result.column;
    indexColumnVisual = result.columnVisual;

    int lastValidIndexColumn = getLine_lastValidColumn(indexLine);
    if (indexColumn > lastValidIndexColumn) {
        indexColumn = lastValidIndexColumn;
    }

    if (editor.cursor.line == indexLine && editor.cursor.column == indexColumn) {
        return;
    }

    if (ui.mouse.detailRank == 3) {
        //onMouseMoveDetailRankThree(indexLine, indexColumn);
    }
    else if (ui.mouse.detailRank == 2) {
        editorMouseMove_activeId_detailRankTwo(indexLine, indexColumn, indexColumnVisual);
    }
    else if (ui.mouse.detailRank == 1) {
        editorMouseMove_activeId_detailRankOne(indexLine, indexColumn, indexColumnVisual);
    }
}

LRESULT editorMouseWheel(WPARAM wParam) {
    FINALIZE_EDIT_IF_PENDING();

    int wheel_delta = GET_WHEEL_DELTA_WPARAM(wParam);
    int scroll_step = (wheel_delta / WHEEL_DELTA) * (font_state.line_height * 3);
    int viewport_h  = frameBuffer.height - 70; // Subtract header (34) + status bar (24) + bottom scrollbar (12)

    editor.scrollTop -= scroll_step;

    int max_scroll = (editor.linesCount * font_state.line_height) - viewport_h + font_state.line_height;
    if (max_scroll < 0) max_scroll = 0;
    if (editor.scrollTop < 0) editor.scrollTop = 0;
    if (editor.scrollTop > max_scroll) editor.scrollTop = max_scroll;

    mark_dirty(DirtyKind_Editor, ui.layout.editor.area);

    scroll_determine_scrolled_into_view();

    return 0;
}

LRESULT editorKeyDown_VK_LEFT(bool ctrl, bool shiftKey) {
    FINALIZE_EDIT_IF_PENDING();
    if (editor.cursor.hasSelection && !shiftKey) {
        uint32_t smallSelectionPosition;
        uint32_t smallSelectionLine;
        uint32_t smallSelectionColumn;
        uint32_t smallSelectionColumnVisual;
        // ---------------------------------
        uint32_t largeSelectionPosition;
        uint32_t largeSelectionLine;
        uint32_t largeSelectionColumn;
        uint32_t largeSelectionColumnVisual;
        //
        bool anchorIsSmallSelectionPosition = getSelectionSmallLarge(
            &smallSelectionPosition,
            &smallSelectionLine,
            &smallSelectionColumn,
            &smallSelectionColumnVisual,
            // -------------------------
            &largeSelectionPosition,
            &largeSelectionLine,
            &largeSelectionColumn,
            &largeSelectionColumnVisual);

        editor.cursor.line = smallSelectionLine;
        editor.cursor.column = smallSelectionColumnVisual;
        editor.cursor.columnVisual = smallSelectionColumnVisual;
        editor.cursor.columnVisualSTORED = editor.cursor.columnVisual;
        cursor_CLEAR_Selection();
        mark_dirty(DirtyKind_Cursor, ui.layout.editor.area);
    }
    else {
        preKeyboardMovementSelectionLogic(shiftKey);
        if (editor.cursor.column <= 0) {
            if (editor.cursor.line > 0) {
                editor.cursor.line--;
                editor.cursor.column = getLine_lastValidColumn(editor.cursor.line);
                editor.cursor.columnVisual = editor.cursor.column;
                editor.cursor.columnVisualSTORED = editor.cursor.columnVisual;
            }
            else {
                editor.cursor.columnVisualSTORED = editor.cursor.columnVisual;
                return 0;
            }
        }
        else {
            if (ctrl) {
                uint32_t cursorPosition = getPositionIndex_cursor();
                CharacterKind goalCharacterKind = getCharacterPrevious_KIND(editor.cursor.column, cursorPosition);
                bool visualCorruption = false;
                do {
                    editor.cursor.column--;
                    cursorPosition--;
                    if (editor.text[cursorPosition] == Ascii_Tab) {
                        visualCorruption = true;
                    }
                    else {
                        editor.cursor.columnVisual--;
                    }
                } while(getCharacterPrevious_KIND(editor.cursor.column, cursorPosition) == goalCharacterKind);
                if (visualCorruption) {
                    LineSpan lineSpan = getLineBoundaryPositions(editor.cursor.line);
                    getIndexFromX_Result result = ret_getIndexFromColumn_RESET(editor.cursor.column, lineSpan.start, lineSpan.end);
                    editor.cursor.columnVisual = result.columnVisual;
                }
            }
            else {
                editor.cursor.column--;
                if (editor.text[getPositionIndex_cursor()] == Ascii_Tab) {
                    LineSpan lineSpan = getLineBoundaryPositions(editor.cursor.line);
                    getIndexFromX_Result result = ret_getIndexFromColumn_RESET(editor.cursor.column, lineSpan.start, lineSpan.end);
                    editor.cursor.columnVisual = result.columnVisual;
                }
                else {
                    editor.cursor.columnVisual--;
                }
            }
        }
        editor.cursor.columnVisualSTORED = editor.cursor.columnVisual;
        postKeyboardMovementSelectionLogic(shiftKey);
        mark_dirty(DirtyKind_Cursor, ui.layout.editor.area);
    }
    return 0; // if (editor.cursor.column <= 0) has an early return.
}

LRESULT editorKeyDown_VK_DOWN(bool ctrl, bool shiftKey) {
    FINALIZE_EDIT_IF_PENDING();
    if (ctrl) {
        int total_content_h = editor.linesCount * font_state.line_height;
        int max_scroll_top  = max_int(0, total_content_h - ui.layout.editor.text.h);
        int next_scroll_top = min_int(max_scroll_top, editor.scrollTop + font_state.line_height);
        if (next_scroll_top != editor.scrollTop) {
            editor.scrollTop = next_scroll_top;
            mark_dirty(DirtyKind_Editor, ui.layout.editor.area);
            scroll_determine_scrolled_into_view();
        }
    }
    else {
        if (editor.cursor.hasSelection && !shiftKey) {
            cursor_CLEAR_Selection();
        }
        preKeyboardMovementSelectionLogic(shiftKey); // pre needs to be regardless of line so you can clear a selection on lineIndex 0 by hitting up
        if (editor.cursor.line < editor.linesCount - 1) {
            editor.cursor.line++;
            int lastValidColumn = getLine_lastValidColumn(editor.cursor.line);
            if (lastValidColumn < editor.cursor.columnVisualSTORED) {
                editor.cursor.column = lastValidColumn;
                editor.cursor.columnVisual = editor.cursor.column;
            }
            else {
                editor.cursor.column = editor.cursor.columnVisualSTORED;
                editor.cursor.columnVisual = editor.cursor.columnVisualSTORED;
            }
            //getLineBoundaryPositions(editor.cursor.line);
            //set_indexColumn_and_visualColumn_relativeTo_storedVisualWidth(ret_getLineBoundaryPositions_start, ret_getLineBoundaryPositions_end);
            postKeyboardMovementSelectionLogic(shiftKey); // post only runs logic if shiftKey is true
            if (shiftKey) {
                // it's cause I wrote it for UP (albeit wrong), and then tested the DOWN which didn't have the code.
                cursor_FORCE_DECODE_Selection_targetLineIndex(editor.cursor.line - 1);
                cursor_FORCE_DECODE_Selection_targetLineIndex(editor.cursor.line);
            }
        }
        mark_dirty(DirtyKind_Editor, ui.layout.editor.area);
    }
    return 0;
}

LRESULT editorKeyDown_VK_UP(bool ctrl, bool shiftKey) {
    FINALIZE_EDIT_IF_PENDING();
    if (ctrl) {
        int next_scroll_top = max_int(0, editor.scrollTop - font_state.line_height);
        if (next_scroll_top != editor.scrollTop) {
            editor.scrollTop = next_scroll_top;
            mark_dirty(DirtyKind_Editor, ui.layout.editor.area);
            scroll_determine_scrolled_into_view();
        }
    }
    else {
        if (editor.cursor.hasSelection && !shiftKey) {
            cursor_CLEAR_Selection();
        }
        preKeyboardMovementSelectionLogic(shiftKey); // pre needs to be regardless of line so you can clear a selection on lineIndex 0 by hitting up
        if (editor.cursor.line > 0) {
            editor.cursor.line--;
            int lastValidColumn = getLine_lastValidColumn(editor.cursor.line);
            if (lastValidColumn < editor.cursor.columnVisualSTORED) {
                editor.cursor.column = lastValidColumn;
                editor.cursor.columnVisual = editor.cursor.column;
            }
            else {
                editor.cursor.column = editor.cursor.columnVisualSTORED;
                editor.cursor.columnVisual = editor.cursor.columnVisualSTORED;
            }
            //getLineBoundaryPositions(editor.cursor.line);
            //set_indexColumn_and_visualColumn_relativeTo_storedVisualWidth(ret_getLineBoundaryPositions_start, ret_getLineBoundaryPositions_end);
            postKeyboardMovementSelectionLogic(shiftKey); // post only runs logic if shiftKey is true
            if (shiftKey) {
                cursor_FORCE_DECODE_Selection_targetLineIndex(editor.cursor.line + 1);
                cursor_FORCE_DECODE_Selection_targetLineIndex(editor.cursor.line);
            }
        }
        mark_dirty(DirtyKind_Editor, ui.layout.editor.area);
    }
    return 0;
}

LRESULT editorKeyDown_VK_RIGHT(bool ctrl, bool shiftKey) {
    FINALIZE_EDIT_IF_PENDING();
    if (editor.cursor.hasSelection && !shiftKey) {
        uint32_t smallSelectionPosition;
        uint32_t smallSelectionLine;
        uint32_t smallSelectionColumn;
        uint32_t smallSelectionColumnVisual;
        // ---------------------------------
        uint32_t largeSelectionPosition;
        uint32_t largeSelectionLine;
        uint32_t largeSelectionColumn;
        uint32_t largeSelectionColumnVisual;
        //
        bool anchorIsSmallSelectionPosition = getSelectionSmallLarge(
            &smallSelectionPosition,
            &smallSelectionLine,
            &smallSelectionColumn,
            &smallSelectionColumnVisual,
            // -------------------------
            &largeSelectionPosition,
            &largeSelectionLine,
            &largeSelectionColumn,
            &largeSelectionColumnVisual);

        editor.cursor.line = largeSelectionLine;
        editor.cursor.column = largeSelectionColumnVisual;
        editor.cursor.columnVisual = largeSelectionColumnVisual;
        editor.cursor.columnVisualSTORED = largeSelectionColumnVisual;
        cursor_CLEAR_Selection();
        mark_dirty(DirtyKind_Cursor, ui.layout.editor.area);
    }
    else {
        preKeyboardMovementSelectionLogic(shiftKey);
        uint32_t lastValidColumnIndex = getLine_lastValidColumn(editor.cursor.line);
        if (editor.cursor.column >= lastValidColumnIndex) {
            if (editor.cursor.line < editor.linesCount - 1) {
                editor.cursor.line++;
                editor.cursor.column = 0;
                editor.cursor.columnVisual = 0;
            }
            else {
                editor.cursor.columnVisualSTORED = editor.cursor.columnVisual;
                return 0;
            }
        }
        else {
            if (ctrl) {
                uint32_t cursorPosition = getPositionIndex_cursor();
                LineSpan lineSpan = getLineBoundaryPositions(editor.cursor.line);
                CharacterKind goalCharacterKind = getCharacterCurrent_KIND(editor.cursor.column, cursorPosition, lineSpan.end);
                do {
                    if (editor.text[cursorPosition] == Ascii_Tab) {
                        editor.cursor.columnVisual += (4 - (editor.cursor.columnVisual % 4));
                    }
                    else {
                        editor.cursor.columnVisual++;
                    }
                    editor.cursor.column++;
                    cursorPosition++;
                } while (getCharacterCurrent_KIND(editor.cursor.column, cursorPosition, lineSpan.end) == goalCharacterKind);
            }
            else {
                if (editor.text[getPositionIndex_cursor()] == Ascii_Tab) {
                    editor.cursor.columnVisual += (4 - (editor.cursor.columnVisual % 4));
                }
                else {
                    editor.cursor.columnVisual++;
                }
                editor.cursor.column++;
            }
        }
        editor.cursor.columnVisualSTORED = editor.cursor.columnVisual;
        postKeyboardMovementSelectionLogic(shiftKey);
        mark_dirty(DirtyKind_Cursor, ui.layout.editor.area);
    }
    return 0; // if (editor.cursor.column >= lastValidColumnIndex) has an early return.
}

void editorSaveFile(const char *path) {

    FINALIZE_EDIT_IF_PENDING();

    if (!path || path[0] == '\0' || !editor.text) {
        // throw FATAL;
        return;
        //return false;
    }

    // Convert UTF-8 path to UTF-16 for CreateFileW
    int wide_len = MultiByteToWideChar(CP_UTF8, 0, path, -1, NULL, 0);
    if (wide_len <= 0) {
        // throw FATAL;
        return;
        //return false;
    }

    WCHAR *wide_path = (WCHAR *)malloc((size_t)wide_len * sizeof(WCHAR));
    if (!wide_path) {
        // throw FATAL;
        return;
        //return false;
    }
    MultiByteToWideChar(CP_UTF8, 0, path, -1, wide_path, wide_len);

    // FileMode.Create, FileAccess.Write, FileShare.None
    HANDLE hFile = CreateFileW(
        wide_path,
        GENERIC_WRITE,
        0,
        NULL,
        CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        NULL);

    free(wide_path);

    if (hFile == INVALID_HANDLE_VALUE) {
        // throw FATAL;
        return;
        //return false;
    }

    DWORD bytesWritten = 0;

    // 1. Write UTF-8 BOM if present originally
    if (editor.hadBomMark) {
        static const uint8_t utf8_bom[3] = { 0xEF, 0xBB, 0xBF };
        if (!WriteFile(hFile, utf8_bom, sizeof(utf8_bom), &bytesWritten, NULL)) {
            CloseHandle(hFile);
            // throw FATAL;
            return;
            //return false;
        }
    }

    // 2. OPTION A: Fast path if natively LF (2) — single syscall, zero copying
    if (editor.lineEndingKind == 2) {
        if (editor.textCount > 0) {
            if (!WriteFile(hFile, editor.text, (DWORD)editor.textCount, &bytesWritten, NULL)) {
                CloseHandle(hFile);
                // throw FATAL;
                return;
                //return false;
            }
        }
    }
    // 3. OPTION B: Denormalize LF back to CRLF (3) or CR (1) using a stack buffer
    else {
        const uint8_t CR = 13;
        const uint8_t LF = 10;

        uint8_t write_buffer[4096];
        size_t write_idx = 0;

        for (size_t i = 0; i < editor.textCount; i++) {
            if (write_idx >= sizeof(write_buffer) - 2) {
                if (!WriteFile(hFile, write_buffer, (DWORD)write_idx, &bytesWritten, NULL)) {
                    CloseHandle(hFile);
                    // throw FATAL;
                    return;
                    //return false;
                }
                write_idx = 0;
            }

            uint8_t b = editor.text[i];

            if (b == LF) {
                if (editor.lineEndingKind == 3) {      // Restore CRLF
                    write_buffer[write_idx++] = CR;
                    write_buffer[write_idx++] = LF;
                }
                else if (editor.lineEndingKind == 1) { // Restore CR
                    write_buffer[write_idx++] = CR;
                }
                else {
                    write_buffer[write_idx++] = LF;
                }
            }
            else {
                write_buffer[write_idx++] = b;
            }
        }

        // Flush remaining bytes
        if (write_idx > 0) {
            if (!WriteFile(hFile, write_buffer, (DWORD)write_idx, &bytesWritten, NULL)) {
                CloseHandle(hFile);
                // throw FATAL;
                return;
                //return false;
            }
        }
    }

    CloseHandle(hFile);
    //return true;
}

void editor_goto_definition() {
    cursor_CLEAR_Selection();
    editorLButtonDown_detailRankTwo(false /*shiftKey*/, editor.cursor.line, editor.cursor.column, editor.cursor.columnVisual);

    size_t cursorPosition = getPositionIndex_cursor(); // cursorPosition is known to be large due to clear selection + LButtonDown_detailRankTwo

    if (cursorPosition - editor.cursor.anchorPosition <= 0) {
        return;
    }

    int hash = parser_calc_DJB2_arbitrary_span(editor.text, editor.cursor.anchorPosition, cursorPosition);
    //SyntaxNode* node = PUBLIC_EnvVarList_Get(hash);
    SyntaxNode* node = DeserializeContent_Definition(cursorPosition, hash);

    getLineAndColumnIndices_RESULT lineAndColumnIndices = getLineAndColumnIndices(node->position);

    cursor_CLEAR_Selection();
    editor.cursor.line = lineAndColumnIndices.line;
    editor.cursor.column = lineAndColumnIndices.column;
    
    LineSpan lineSpan = getLineBoundaryPositions(editor.cursor.line);

    getIndexFromX_Result getIndexFromX_Result = ret_getIndexFromColumn_RESET(editor.cursor.column, lineSpan.start, lineSpan.end);

    editor.cursor.columnVisual = getIndexFromX_Result.columnVisual;
    mark_dirty(DirtyKind_Cursor, ui.layout.editor.area);

    int aaa = 2;
    
    //printf("editor_goto_definition\n");
}

// Copies `byte_len` bytes of UTF-8 text from `utf8_text` to the Windows clipboard.
bool copy_utf8_to_clipboard(HWND hwnd, const uint8_t* utf8_text, uint32_t byte_len) {

    /*
    Google AI:
    ==========
    Key Win32 Rules to Watch
    - Memory Ownership: Once SetClipboardData succeeds, Windows owns hMem—never call GlobalFree(hMem) afterward, or you will cause heap corruption. Only free hMem on error paths before SetClipboardData succeeds.
    - CF_UNICODETEXT vs. CF_TEXT: Always put CF_UNICODETEXT on the clipboard; Windows automatically synthesizes CF_TEXT for legacy ANSI apps if they request it.
    - Line Endings (\n -> \r\n): Since your editor buffer normalizes newlines to \n, if you paste into older Windows apps (or want strict \r\n clipboard compatibility), convert \n to \r\n when building the buffer before calling SetClipboardData.
    */

    if (!utf8_text || byte_len == 0) {
        return false;
    }

    // 1. Measure required UTF-16 wchar_t count (excluding null terminator)
    int wide_len = MultiByteToWideChar(CP_UTF8, 0, (const char*)utf8_text, (int)byte_len, NULL, 0);
    if (wide_len <= 0) {
        return false;
    }

    // 2. Allocate moveable global memory (+1 wchar_t for null terminator)
    SIZE_T alloc_bytes = ((SIZE_T)wide_len + 1) * sizeof(wchar_t);
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, alloc_bytes);
    if (!hMem) {
        return false;
    }

    // 3. Lock memory and write UTF-16 string + null terminator
    wchar_t* dst = (wchar_t*)GlobalLock(hMem);
    if (!dst) {
        GlobalFree(hMem);
        return false;
    }
    MultiByteToWideChar(CP_UTF8, 0, (const char*)utf8_text, (int)byte_len, dst, wide_len);
    dst[wide_len] = L'\0';
    GlobalUnlock(hMem);

    // 4. Open clipboard, clear old contents, and transfer ownership of hMem
    if (!OpenClipboard(hwnd)) {
        GlobalFree(hMem); // Only free if SetClipboardData did not succeed
        return false;
    }

    EmptyClipboard();
    if (!SetClipboardData(CF_UNICODETEXT, hMem)) {
        CloseClipboard();
        GlobalFree(hMem);
        return false;
    }

    // Do NOT call GlobalFree(hMem) after SetClipboardData succeeds—Windows owns it now.
    CloseClipboard();
    return true;
}

LRESULT editorKeyDown_copy(void) {
    /*
    Google AI:
    ==========
    2. Two Important Win32 Details
    - Check ctrl vs. AltGr (Ctrl + Alt): On international keyboards, pressing AltGr sets both VK_CONTROL and VK_MENU (Alt). If you want to avoid triggering Ctrl+C on AltGr+C, check bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0; and require ctrl && !alt.
    - WM_CHAR Behavior: When Ctrl+C is pressed, TranslateMessage still generates a WM_CHAR message with wParam == 0x03 (ETX / End of Text). Make sure your WindowProc_CHAR ignores control characters (if (wParam < 32) return 0;) so it doesn't insert a garbage glyph into your text buffer.
    */
    size_t cursorPosition = getPositionIndex_cursor();

    uint32_t smallSelectionPosition;
    uint32_t smallSelectionLine;
    uint32_t smallSelectionColumn;
    uint32_t smallSelectionColumnVisual;
    // ---------------------------------
    uint32_t largeSelectionPosition;
    uint32_t largeSelectionLine;
    uint32_t largeSelectionColumn;
    uint32_t largeSelectionColumnVisual;
    //
    bool anchorIsSmallSelectionPosition = getSelectionSmallLarge(
        &smallSelectionPosition,
        &smallSelectionLine,
        &smallSelectionColumn,
        &smallSelectionColumnVisual,
        // -------------------------
        &largeSelectionPosition,
        &largeSelectionLine,
        &largeSelectionColumn,
        &largeSelectionColumnVisual);

    uint32_t byteLen = largeSelectionPosition - smallSelectionPosition;

    if (byteLen <= 0) {
        return 0;
    }

    copy_utf8_to_clipboard(ui.hwnd, editor.text + smallSelectionPosition, byteLen);
    return 0;
}

// Reads clipboard text as a newly allocated UTF-8 buffer (caller must free `*out_utf8`).
// Sets `*out_len` to the byte length (excluding the null terminator).
bool paste_utf8_from_clipboard(HWND hwnd, uint8_t** out_utf8, uint32_t* out_len) {
    /*    
    Key Win32 Rules to Watch
    - Clipboard Ownership: Never call GlobalFree(hData) on the handle returned by GetClipboardData—Windows owns that handle, and freeing it will crash your app. Only call GlobalUnlock(hData) and CloseClipboard().
    - Line Ending Normalization (\r\n -> \n): Windows clipboard text almost always uses \r\n. Since your editor normalizes line endings to \n, strip \r bytes in-place right after receiving buf (before inserting into your text buffer) so you don't end up with stray \r characters.
    - WM_CHAR on Ctrl+V: Just like Ctrl+C (0x03), pressing Ctrl+V sends wParam == 0x16 (SYN) to WM_CHAR, so make sure your WindowProc_CHAR filters out wParam < 32.
    */

    if (!out_utf8 || !out_len) {
        return false;
    }
    *out_utf8 = NULL;
    *out_len = 0;

    if (!IsClipboardFormatAvailable(CF_UNICODETEXT)) {
        return false;
    }

    if (!OpenClipboard(hwnd)) {
        return false;
    }

    HANDLE hData = GetClipboardData(CF_UNICODETEXT);
    if (!hData) {
        CloseClipboard();
        return false;
    }

    const wchar_t* wide_text = (const wchar_t*)GlobalLock(hData);
    if (!wide_text) {
        CloseClipboard();
        return false;
    }

    // 1. Measure required UTF-8 byte count (passing -1 includes the null terminator)
    int utf8_bytes_with_null = WideCharToMultiByte(CP_UTF8, 0, wide_text, -1, NULL, 0, NULL, NULL);
    if (utf8_bytes_with_null <= 1) {
        GlobalUnlock(hData);
        CloseClipboard();
        return false;
    }

    // 2. Allocate buffer and convert while hData is still locked
    uint8_t* buf = (uint8_t*)malloc((size_t)utf8_bytes_with_null);
    if (!buf) {
        GlobalUnlock(hData);
        CloseClipboard();
        return false;
    }

    WideCharToMultiByte(CP_UTF8, 0, wide_text, -1, (char*)buf, utf8_bytes_with_null, NULL, NULL);

    // 3. Unlock and close immediately—do NOT call GlobalFree(hData)
    GlobalUnlock(hData);
    CloseClipboard();

    *out_utf8 = buf;
    *out_len = (uint32_t)(utf8_bytes_with_null - 1);
    return true;
}

LRESULT editorKeyDown(WPARAM wParam, bool ctrl, bool shift) {
    switch (wParam) {
        case 'S': //case 's': > do I need case 'S' and case 's'? < No — in WM_KEYDOWN, you only need case 'S': (uppercase 0x53), because virtual-key codes for letters are always uppercase regardless of Shift or Caps Lock...
            if (ctrl) {
                editorSaveFile(editor.filePath);
            }
            return 0;
        case 'C':
            if (ctrl) {
                return editorKeyDown_copy();
            }
            else {
                return 0;
            }
        case 'V':
            if (ctrl) {
                edi_editEvent_paste();
                return 0;
            }
            else {
                return 0;
            }
        case VK_LEFT:
            return editorKeyDown_VK_LEFT(ctrl, shift);
        case VK_RIGHT:
            return editorKeyDown_VK_RIGHT(ctrl, shift);
        case VK_UP:
            return editorKeyDown_VK_UP(ctrl, shift);
        case VK_DOWN:
            return editorKeyDown_VK_DOWN(ctrl, shift);
        case VK_DELETE:
            edi_editEvent_deleteLtr(ctrl); // Or pass ctrl to your forward-delete handler
            return 0;
        case VK_BACK:
            edi_editEvent_backspaceRtl(ctrl);
            return 0;
        case VK_RETURN:
            edi_editEvent_enter(ctrl);
            return 0;
        case VK_TAB:
            edi_editEvent_tab(ctrl);
            return 0;
        case VK_F12:
            //editor_goto_definition();
            return 0;
    }
}

LRESULT editorEventChar(WPARAM wParam, bool ctrl) {
    /*
    > Is !ctrl pointless?

    <
    No, !ctrl is not pointless—it is a necessary safety guard.

    Even though standard Ctrl + Letter shortcuts (like Ctrl+A = 1 through Ctrl+Z = 26) produce ASCII control characters below 32,
    certain Ctrl combinations on Windows generate printable ASCII characters in the 32..126 range:
    ...

    
    When to refine it
    - For US-English layouts: Keeping if (!ctrl) prevents Ctrl+Space (and any unexpected Ctrl combos) from inserting stray characters into your document.
    - If you ever support international keyboards (AltGr): Change the check to bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0; if (!ctrl || alt) so AltGr (Ctrl + Alt) characters can still be typed while regular Ctrl shortcuts remain blocked.

    ...
    */

    char ch = (char)wParam;

    if (!ctrl) {
        if (ch >= 32 && ch < 127) {
            editor_editEvent_insert(ch);
        }
    }

    return 0;
}

void editorRender(void) {
    // Clear ONLY the gutter and editor text (not the header, explorer, or status bar)
    draw_rect(ui.layout.editor.gutter, settings.appColors.gutterBackgroundColor);
    draw_rect((Rect){ui.layout.editor.text.x + ui.layout.editor.gutter.w - 1, ui.layout.header.area.h, 1, ui.layout.editor.gutter.h}, 0x002B2B2B);
    draw_rect(ui.layout.editor.text, settings.appColors.editorBackgroundColor);

    // Render all visible lines & gutter numbers...
    render_scrollbars_editor(ui.layout.editor.text.x, ui.layout.header.area.h, ui.layout.editor.text.h, ui.layout.editor.text);
    render_editor();
}

void editorLayout(void) {
    int gutter_w = get_gutter_width();
    ui.layout.editor.gutter = (Rect){ui.layout.editor.x, ui.layout.app_content_y, gutter_w, ui.layout.app_content_h - SCROLLBAR_SIZE};

    ui.layout.editor.text = (Rect){ui.layout.editor.x + gutter_w, ui.layout.app_content_y, frameBuffer.width - (ui.layout.editor.x + gutter_w) - SCROLLBAR_SIZE, ui.layout.app_content_h - SCROLLBAR_SIZE};
    ui.layout.editor.verticalScroll = (Rect){frameBuffer.width - SCROLLBAR_SIZE, ui.layout.app_content_y, SCROLLBAR_SIZE, ui.layout.app_content_h - SCROLLBAR_SIZE};
    ui.layout.editor.horizontalScroll = (Rect){ui.layout.editor.x, ui.layout.app_content_y + ui.layout.app_content_h - SCROLLBAR_SIZE, frameBuffer.width - ui.layout.editor.x - SCROLLBAR_SIZE, SCROLLBAR_SIZE};

    ui.layout.editor.gutterCLIP = (Rect){ ui.layout.editor.text.x - ui.layout.editor.gutter.w, ui.layout.editor.text.y, ui.layout.editor.gutter.w - 1, ui.layout.editor.text.h };

    ui.layout.editor.area = (Rect){
        ui.layout.editor.gutter.x,
        ui.layout.editor.gutter.y,
        frameBuffer.width - ui.layout.editor.gutter.x,
        ui.layout.editor.gutter.h + ui.layout.editor.horizontalScroll.h };

    ui.layout.editor.contentHeight = editor.linesCount * font_state.line_height;
    ui.layout.editor.contentWidth = editor.maxLineLength * font_state.char_width;

    if (editor.lastSeenEditorViewH != ui.layout.editor.text.h) {
        editor.lastSeenEditorViewH = ui.layout.editor.text.h;
        free_cached_lines();
        editor.virtualCount = (ui.layout.editor.text.h + font_state.line_height - 1) / font_state.line_height;
        editor.cachedOverlays = calloc(editor.virtualCount, sizeof(CachedOverlay));
        editor.visibleGutters = calloc(editor.virtualCount, sizeof(CachedGutter));
        for (int i = 0; i < editor.virtualCount; i++) {
            int maxAmountOfDigitsInUint32 = 10;
            editor.visibleGutters[i].text = malloc(sizeof(uint8_t) * maxAmountOfDigitsInUint32 + 1);
            editor.visibleGutters[i].text[0] = '~';
            editor.visibleGutters[i].text[1] = '\0';
            editor.visibleGutters[i].textLength = 1;
            editor.visibleGutters[i].textCapacity = 11;
            editor.visibleGutters[i].num_x = (ui.layout.editor.text.x - 12) - (editor.visibleGutters->textLength * font_state.char_width);
        }
        editor.visibleLines = calloc(editor.virtualCount, sizeof(CachedLine));
        editor.editLines = calloc(editor.virtualCount, sizeof(EditLine));
    }
    
    if (ui.layout.editor.text.w != editor.lastSeenEditorViewW) {
        editor.lastSeenEditorViewW = ui.layout.editor.text.w;
        editor.visible_cols = (ui.layout.editor.text.w / font_state.char_width) + 2;
    }
}

void render_force_fullscreen_redraw(void) {
    if (font_state.line_height <= 0) {
        return; // additionally checks: division by 0 here for line_height
    }
    if (editor.scrollTop < 0) {
        return;
    }

    editor.virtualIndexLine = (int32_t)(editor.scrollTop / font_state.line_height);
    editor.virtualIndexLine = editor.virtualIndexLine + editor.virtualCount;
    scroll_determine_scrolled_into_view();
    mark_dirty(DirtyKind_Editor, ui.layout.editor.area);
}

// Yes, you can change char* text; to uint8_t* text;, and it is actually a cleaner fit for raw UTF-8 byte buffers in C because uint8_t is
// guaranteed to be unsigned (0 to 255), avoiding accidental negative values when indexing lookup tables with non-ASCII bytes.
// C treats char*, signed char*, and uint8_t* (unsigned char*) as distinct, incompatible pointer types.
// Passing a uint8_t* directly to standard C library functions will trigger -Wincompatible-pointer-types warnings (or errors in C++):
// uint8_t* text = (uint8_t*)"hello world";
// <string.h> functions (strlen, strcmp, strstr): Also require a (const char*) cast.
