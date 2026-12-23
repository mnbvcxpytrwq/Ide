#include <windows.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h> // Required for memcmp
#include "editor.h"
#include "fonts.h"
#include "frameBuffer.h"
#include "util.h"
#include "parser.h"
#include "ui.h"
#include "settings.h"

struct EditorState editor = {.cursor.editId = 1}; // Zero-initializes all fields and pointers to 0/NULL

void forPurposeOfEditing_decodeLineTokens(int new_lowerBound, int loopLimit_argument, int view_startLineIndex, int scrollLeft, int viewportWidth);
void edi_finalizeEdit(void);

// Helper to verify the exact bytes after a hash match (handles hash collisions safely)
static inline bool span_equals(const uint8_t* ptr, size_t len, const char* literal, size_t literal_len)
{
    return (len == literal_len) && (memcmp(ptr, literal, literal_len) == 0);
}

static inline bool edi_ensureCapacity_text(uint32_t pos, uint32_t len) {
    return ensure_capacity_uint8_t_buffer(
        pos,
        len,
        &editor.text_buffer_count,
        &editor.text_buffer_capacity,
        &editor.text_buffer);
}

static inline bool edi_ensureCapacity_style(uint32_t pos, uint32_t len) {
    return ensure_capacity_uint8_t_buffer(
        pos,
        len,
        &editor.style_buffer_count,
        &editor.style_buffer_capacity,
        &editor.style_buffer);
}

static inline bool edi_ensureCapacity_insertion(uint32_t pos, uint32_t len) {
    return ensure_capacity_uint8_t_buffer(
        pos,
        len,
        &editor.cursor.insert_buffer_count,
        &editor.cursor.insert_buffer_capacity,
        &editor.cursor.insert_buffer);
}

void textByteList_insertBytes(int index, const uint8_t* bytes, int offset, int length) {
    // 1. Validate that the source parameters are valid
    if (offset < 0 || length < 0 || (length > 0 && bytes == NULL)) {
        FATAL();
    }

    // 2. Validate that the target insertion index makes sense
    if (index < 0 || index > editor.text_buffer_count) {
        FATAL();
    }

    edi_ensureCapacity_text(index, length);

    if (index != editor.text_buffer_count) {
        memmove(editor.text_buffer + index + length,
                editor.text_buffer + index,
                editor.text_buffer_count - index);
    }

    if (length > 0) {
        memcpy(editor.text_buffer + index, bytes + offset, length);
    }

    editor.text_buffer_count += length;
}

void styleBuffer_insertBytes(int index, uint8_t byte, int offset, int length) {
    // 1. Validate that the source parameters are within the actual bounds of incomingBs
    if (offset < 0 || length < 0 || offset + length > 1 /*incomingBs.length*/) {
        FATAL();
    }

    // 2. Validate that the target insertion index makes sense
    if (index < 0 || index > editor.style_buffer_count) {
        FATAL();
    }

    edi_ensureCapacity_style(index, length);

    if (index != editor.style_buffer_count) {
        memmove(editor.style_buffer + index + length,
                editor.style_buffer + index,
                editor.style_buffer_count - index);
    }

    memset(editor.style_buffer + index, byte, length);

    editor.style_buffer_count += length;
}

int get_gutter_width(void)
{
    int lines = max_int(1, editor.line_ends_count);
    int digits = 1;
    while (lines >= 10)
    {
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
        return false;
    }
    else {
        return true;
    }
}

/// @brief -1 (if lineIndex is NOT in text), otherwise a valid ringBuffer index.
static inline int toRingBufferIndex(int lineIndex) {
    int virtualIndex = lineIndex - editor.virtualIndexLine;
    if (virtualIndex >= editor.virtualCount || virtualIndex < 0) {
        return -1;
    }
    else {
        return (virtualIndex + editor.ringBuffer_indexZero) % editor.virtualCount;
    }
}

void edi_finalizeEdit_insertLtr(void) {
    // given the current state of the following for loop, you do indeed need this set to 0 otherwise the 0th line will not track visual length properly cause it'll try to update a line index of '-1' in the heap.
    int indexLine_editOccurredOn = 0;
    for (int i = editor.line_ends_count - 1; i >= 0; i--) {
        if (editor.cursor.editPosition <= editor.line_ends[i]) {
            editor.line_ends[i] += editor.cursor.editLength;
        }
        else {
            if (i == editor.line_ends_count - 1) {
                indexLine_editOccurredOn = i;
            }
            else {
                indexLine_editOccurredOn = i + 1;
            }
            break;
        }
    }
    textByteList_insertBytes(editor.cursor.editPosition, editor.cursor.insert_buffer, /*offset*/ 0, /*length*/ editor.cursor.insert_buffer_count);
    styleBuffer_insertBytes(editor.cursor.editPosition, 0, 0, editor.cursor.insert_buffer_count);

    edi_throwException(ExceptionKind_Todo);
}

/// @brief TODO: how do I separate edits from "FPS"? this is gonna tie them together.
void editor_editEvent_insert_rendering(char ch) {
    if (editor.scroll_left > 0) { TODO(); }
    
    int ringBufferIndex = toRingBufferIndex(editor.cursor.editLine);

    if (ringBufferIndex < 0) {
        TODO(); // The line of text is not vertically within view.
    }

    CachedLine* line = &editor.visibleLines[ringBufferIndex];
    EditLine* editLine = &editor.editLines[ringBufferIndex];
    if (editLine->editId != editor.cursor.editId) {
        // TODO: This feels "slightly" awkward cause it felt like I shoulda gotten the right side syntax highlighting but I know the underlying decode result so it makes sense that I got the left. But since the left is a whitespace it's just awkward feeling.
        // TODO: Type 2 characters at the end of a line causes segmentation fault question mark?
        // TODO: Empty line

        forPurposeOfEditing_decodeLineTokens(editor.cursor.editLine, editor.cursor.editLine + 1, editor.virtualIndexLine, editor.scroll_left, editor.lastSeenEditorViewW);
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
            FATAL();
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
    if (!TRY_BATCH_CONTINUE_WITH(EditKind_InsertLtr)) {
        editor.cursor.editKind = EditKind_InsertLtr;
        editor.cursor.editLine = editor.cursor.line;
        editor.cursor.editColumn = editor.cursor.column;
        editor.cursor.editPosition = getPositionIndex_cursor();
    }

    editor.cursor.insert_buffer[editor.cursor.insert_buffer_count] = ch;
    editor.cursor.insert_buffer_count++;

    editor.cursor.column++;
    editor.cursor.columnVisual++;
    editor.cursor.editEventCountOccurred++;
    editor.cursor.editLength++;
    
    editor_editEvent_insert_rendering(ch);
}

void edi_finalizeEdit_deleteLtr(void) {
    TODO();
}

void editor_editEvent_deleteLtr_rendering() {
    TODO();
}

void edi_editEvent_deleteLtr(void) {
    if (!TRY_BATCH_CONTINUE_WITH(EditKind_DeleteLtr)) {
        editor.cursor.editKind = EditKind_DeleteLtr;
        editor.cursor.editLine = editor.cursor.line;
        editor.cursor.editColumn = editor.cursor.column;
        editor.cursor.editPosition = getPositionIndex_cursor();
    }
    
    TODO();

    editor_editEvent_deleteLtr_rendering();
}

void edi_finalizeEdit_backspaceLtr(void) {
    TODO();
}

void editor_editEvent_backspaceRtl_rendering() {
    TODO();
}

void edi_editEvent_backspaceRtl(void) {
    if (!TRY_BATCH_CONTINUE_WITH(EditKind_BackspaceRtl)) {
        editor.cursor.editKind = EditKind_BackspaceRtl;
        editor.cursor.editLine = editor.cursor.line;
        editor.cursor.editColumn = editor.cursor.column;
        editor.cursor.editPosition = getPositionIndex_cursor();
    }
    
    TODO();

    editor_editEvent_backspaceRtl_rendering();
}

void edi_finalizeEdit_removeTextNoBatching(void) {
    TODO();
}

void editor_editEvent_removeTextNoBatching_rendering() {
    TODO();
}

void edi_editEvent_removeTextNoBatching(void) {
    if (!TRY_BATCH_CONTINUE_WITH(EditKind_RemoveTextNoBatching)) {
        editor.cursor.editKind = EditKind_RemoveTextNoBatching;
        editor.cursor.editLine = editor.cursor.line;
        editor.cursor.editColumn = editor.cursor.column;
        editor.cursor.editPosition = getPositionIndex_cursor();
    }
    
    TODO();

    editor_editEvent_removeTextNoBatching_rendering();
}

void edi_finalizeEdit_tab(void) {
    TODO();
}

void editor_editEvent_tab_rendering() {
    TODO();
}

void edi_editEvent_tab(void) {
    if (!TRY_BATCH_CONTINUE_WITH(EditKind_Tab)) {
        editor.cursor.editKind = EditKind_Tab;
        editor.cursor.editLine = editor.cursor.line;
        editor.cursor.editColumn = editor.cursor.column;
        editor.cursor.editPosition = getPositionIndex_cursor();
    }
    
    TODO();

    editor_editEvent_tab_rendering();
}

void edi_finalizeEdit_indentMore(void) {
    TODO();
}

void editor_editEvent_indentMore_rendering() {
    TODO();
}

void edi_editEvent_indentMore(void) {
    if (!TRY_BATCH_CONTINUE_WITH(EditKind_IndentMore)) {
        editor.cursor.editKind = EditKind_IndentMore;
        editor.cursor.editLine = editor.cursor.line;
        editor.cursor.editColumn = editor.cursor.column;
        editor.cursor.editPosition = getPositionIndex_cursor();
    }
    
    TODO();

    editor_editEvent_indentMore_rendering();
}

void edi_finalizeEdit_indentLess(void) {
    TODO();
}

void editor_editEvent_indentLess_rendering() {
    TODO();
}

void edi_editEvent_indentLess(void) {
    if (!TRY_BATCH_CONTINUE_WITH(EditKind_IndentLess)) {
        editor.cursor.editKind = EditKind_IndentLess;
        editor.cursor.editLine = editor.cursor.line;
        editor.cursor.editColumn = editor.cursor.column;
        editor.cursor.editPosition = getPositionIndex_cursor();
    }
    
    TODO();

    editor_editEvent_indentLess_rendering();
}

void edi_finalizeEdit_enter(void) {
    TODO();
}

void editor_editEvent_enter_rendering() {
    TODO();
}

void edi_editEvent_enter(void) {
    if (!TRY_BATCH_CONTINUE_WITH(EditKind_Enter)) {
        editor.cursor.editKind = EditKind_Enter;
        editor.cursor.editLine = editor.cursor.line;
        editor.cursor.editColumn = editor.cursor.column;
        editor.cursor.editPosition = getPositionIndex_cursor();
    }
    
    TODO();

    editor_editEvent_enter_rendering();
}

void edi_finalizeEdit_paste(void) {
    TODO();
}

void editor_editEvent_paste_rendering() {
    TODO();
}

void edi_editEvent_paste(void) {
    if (!TRY_BATCH_CONTINUE_WITH(EditKind_Paste)) {
        editor.cursor.editKind = EditKind_Paste;
        editor.cursor.editLine = editor.cursor.line;
        editor.cursor.editColumn = editor.cursor.column;
        editor.cursor.editPosition = getPositionIndex_cursor();
    }
    
    TODO();

    editor_editEvent_paste_rendering();
}

void edi_finalizeEdit_duplicate(void) {
    TODO();
}

void editor_editEvent_duplicate_rendering() {
    TODO();
}

void edi_editEvent_duplicate(void) {
    if (!TRY_BATCH_CONTINUE_WITH(EditKind_Duplicate)) {
        editor.cursor.editKind = EditKind_Duplicate;
        editor.cursor.editLine = editor.cursor.line;
        editor.cursor.editColumn = editor.cursor.column;
        editor.cursor.editPosition = getPositionIndex_cursor();
    }
    
    TODO();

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
    editor.cursor.insert_buffer_count = 0;
}

void draw_char(int cell_x, int cell_y, char ch, uint32_t fg_color)
{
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

    for (int row = 0; row < g->height; row++)
    {
        int py = start_y + row;
        if (py < 0 || py >= frameBuffer.height)
            continue;

        uint32_t *fb_row = frameBuffer.pixels + (py * frameBuffer.width);
        uint8_t *src_row = g->bitmap + (row * g->pitch);

        for (int col = 0; col < g->width; col++)
        {
            uint32_t alpha = src_row[col];
            if (alpha == 0)
                continue;

            int px = start_x + col;
            if (px < 0 || px >= frameBuffer.width)
                continue;

            if (alpha >= 64)
            {
                fb_row[px] = fg_color;
            }
            else
            {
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

bool editor_load_file(const char *path)
{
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
        NULL
    );
    free(wide_path);

    if (hFile == INVALID_HANDLE_VALUE) {
        return false;
    }

    LARGE_INTEGER file_size_li;
    if (!GetFileSizeEx(hFile, &file_size_li)) {
        CloseHandle(hFile);
        return false;
    }

    // Guard against files > 4GB (since line_ends uses uint32_t)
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
    LineEndingKind line_ending_kind = LineEndingKind_Lf;

    for (size_t i = data_start_index; i < file_size; i++) {
        if (raw_buffer[i] == CR) {
            if (i + 1 < file_size && raw_buffer[i + 1] == LF) {
                line_ending_kind = LineEndingKind_Crlf;
            } else {
                line_ending_kind = LineEndingKind_Cr;
            }
            break;
        } else if (raw_buffer[i] == LF) {
            line_ending_kind = LineEndingKind_Lf;
            break;
        }
    }

    // Prepare line_ends array (start with a reasonable initial capacity)
    size_t line_ends_capacity = 256;
    uint32_t *line_ends = (uint32_t *)malloc(line_ends_capacity * sizeof(uint32_t));
    if (!line_ends) {
        free(raw_buffer);
        return false;
    }

    // 6. In-place normalization loop + record every line_end position
    size_t target_index = 0;
    size_t line_ends_count = 0;
    size_t current_line_start = 0;
    int max_line_length = 0;

    for (size_t i = data_start_index; i < file_size; i++) {
        uint8_t b = raw_buffer[i];

        if (b == CR) {
            if (i + 1 < file_size && raw_buffer[i + 1] == LF) {
                // CRLF pair: skip the CR; the next iteration will process LF
                continue;
            } else {
                // Isolated CR: normalize into LF in-place
                b = LF;
            }
        }

        if (b == LF) {
            // Grow line_ends if full
            if (line_ends_count >= line_ends_capacity) {
                size_t new_cap = line_ends_capacity * 2;
                uint32_t *new_lines = (uint32_t *)realloc(line_ends, new_cap * sizeof(uint32_t));
                if (!new_lines) {
                    free(line_ends);
                    free(raw_buffer);
                    return false;
                }
                line_ends = new_lines;
                line_ends_capacity = new_cap;
            }

            // Record the byte index of this '\n'
            line_ends[line_ends_count++] = (uint32_t)target_index;

            int line_len = (int)(target_index - current_line_start);
            if (line_len > max_line_length) {
                max_line_length = line_len;
            }
            current_line_start = target_index + 1;
        }

        raw_buffer[target_index++] = b;
    }

    // Record the final line end (from after the last '\n' to target_index)
    if (line_ends_count >= line_ends_capacity) {
        uint32_t *new_lines = (uint32_t *)realloc(line_ends, (line_ends_capacity + 1) * sizeof(uint32_t));
        if (!new_lines) {
            free(line_ends);
            free(raw_buffer);
            return false;
        }
        line_ends = new_lines;
        line_ends_capacity += 1;
    }
    line_ends[line_ends_count++] = (uint32_t)target_index;

    int final_line_len = (int)(target_index - current_line_start);
    if (final_line_len > max_line_length) {
        max_line_length = final_line_len;
    }

    // 7. Zero out the 1024-byte padding tail (also overwrites leftover shrunk CRLF bytes)
    const size_t text_byte_length = target_index;
    const size_t padded_length = text_byte_length + padding_length;
    memset(raw_buffer + text_byte_length, 0, padding_length);

    // 8. Swap new allocations into global editor state (freeing any previous file's buffers)
    char *new_path = _strdup(path);
    if (!new_path) {
        free(raw_buffer);
        free(line_ends);
        return false;
    }

    free(editor.text_buffer);
    free(editor.line_ends);
    free(editor.file_path);

    editor.file_path            = new_path;
    editor.text_buffer          = raw_buffer;
    editor.text_buffer_count    = text_byte_length;
    editor.text_buffer_capacity = padded_length;

    editor.line_ends            = line_ends;
    editor.line_ends_count      = line_ends_count;
    editor.line_ends_capacity   = line_ends_capacity;

    editor.had_bom              = had_bom_mark;
    editor.line_ending_kind     = line_ending_kind;
    editor.max_line_length      = max_line_length;

    ui.layout.editor.contentHeight = editor.line_ends_count * font_state.line_height;
    ui.layout.editor.contentWidth = editor.max_line_length * font_state.char_width;

    // Reset cursor and scroll
    editor.cursor.line          = 0;
    editor.cursor.column        = 0;
    editor.scroll_top           = 0;
    editor.scroll_left          = 0;

    parse();

    editor.virtualIndexLine = editor.virtualCount;
    scroll_determine_scrolled_into_view();

    return true;
}

LineSpan getLineBoundaryPositions(size_t indexLine)
{
    if (indexLine < editor.line_ends_count) {
        if (indexLine == 0) {
            return (LineSpan){ 0, editor.line_ends[0] };
        }
        return (LineSpan){
            editor.line_ends[indexLine - 1] + 1,
            editor.line_ends[indexLine]
        };
    }

    return (LineSpan){ 0, 0 };
}

size_t getLineStart_pos(size_t indexLine)
{
    if (indexLine < editor.line_ends_count) {
        if (indexLine == 0) {
            return 0;
        }
        return editor.line_ends[indexLine - 1] + 1;
    }

    return 0;
}

size_t getLine_lastValidColumn(size_t indexLine)
{
    if (indexLine < editor.line_ends_count) {
        if (indexLine == 0) {
            return editor.line_ends[indexLine];
        }
        else {
            return editor.line_ends[indexLine] - (editor.line_ends[indexLine - 1] + 1);
        }
    }
    return 0;
}

size_t getPositionIndex_cursor() {
    return getLineStart_pos(editor.cursor.line) + editor.cursor.column;
}

void init_editor(void)
{
    ensure_capacity_uint8_t_buffer(
        0,
        16,
        &editor.text_buffer_count,
        &editor.text_buffer_capacity,
        &editor.text_buffer
    );
    
    ensure_capacity_uint8_t_buffer(
        0,
        16,
        &editor.style_buffer_count,
        &editor.style_buffer_capacity,
        &editor.style_buffer
    );
    editor.style_buffer[0] = 1;
    editor.style_buffer[1] = 1;
    editor.style_buffer[2] = 1;
    editor.style_buffer_count = 3;

    ensure_capacity_uint32_t_buffer(
        0,
        16,
        &editor.line_ends_count,
        &editor.line_ends_capacity,
        &editor.line_ends
    );
}

void render_scrollbars_editor(int x, int app_content_y, int app_content_h, Rect editorView)
{
    // 2. Editor right scrollbar (uses ui.layout.verticalScroll directly)
    int prev_scroll_top = editor.scroll_top;
    ui_vscrollbar(DragKind_Editor_VerticalScroll, ui.layout.editor.verticalScroll, ui.layout.editor.contentHeight, editorView.h, editor.scroll_top);
    if (editor.scroll_top != prev_scroll_top)
    {
        scroll_determine_scrolled_into_view();
    }

    // Bottom horizontal scrollbar (uses ui.layout.horizontalScroll directly)
    ui_hscrollbar(3, ui.layout.editor.horizontalScroll, ui.layout.editor.contentWidth, editorView.w, &editor.scroll_left);

    // Bottom-right corner dead-zone square between vertical & horizontal scrollbars
    draw_rect((Rect){ ui.layout.editor.verticalScroll.x, ui.layout.editor.horizontalScroll.y, SCROLLBAR_SIZE, SCROLLBAR_SIZE }, 0x00252526);
}

static void free_cached_lines(void)
{
    if (!editor.visibleLines) {
        return;
    }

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

void render_editor(Rect editorView, int gutter_w)
{
    if (editorView.w <= 0 || editorView.h <= 0) return;

    if (ui.mouseClicked &&
        ui.mouseX >= editorView.x && ui.mouseX < editorView.x + editorView.w &&
        ui.mouseY >= editorView.y && ui.mouseY < editorView.y + editorView.h)
    {
        if (editor.line_ends_count > 0)
        {
            // 1. Convert mouse Y to line index and clamp to [0, line_ends_count - 1]
            int rel_y = (ui.mouseY - editorView.y) + editor.scroll_top;
            int clicked_line = clamp_int(rel_y / font_state.line_height, 0, editor.line_ends_count - 1);

            // 2. Convert mouse X to columnVisual index (add half char_width to snap to nearest edge)
            int rel_x = (ui.mouseX - editorView.x) + editor.scroll_left + (font_state.char_width / 2);
            int max_col =  getLine_lastValidColumn(clicked_line);
            int clicked_col = clamp_int(rel_x / font_state.char_width, 0, max_col);

            editor.cursor.line = clicked_line;
            editor.cursor.column = clicked_col;
        }
    }

    Rect gutter_clip = { editorView.x - gutter_w, editorView.y, gutter_w - 1, editorView.h };

    // 2. Calculate visible line and columnVisual ranges inside `editorView`
    int first_visible_line = max_int(0, editor.scroll_top / font_state.line_height);
    int visible_cols       = (editorView.w / font_state.char_width) + 2;
    int start_col          = max_int(0, editor.scroll_left / font_state.char_width);
    int max_col            = start_col + visible_cols;

    int ringBufferIndex = editor.ringBuffer_indexZero - 1;
    int lineIndex = editor.virtualIndexLine - 1;

    for (int i = 0; i < editor.virtualCount; i++)
    {
        lineIndex++;
        ringBufferIndex++;
        if (ringBufferIndex >= editor.virtualCount)
        {
            ringBufferIndex = 0;
        }

        int y = editorView.y + (lineIndex * font_state.line_height) - editor.scroll_top;

        // Format 1-based line number and right-align it inside the gutter
        char num_buf[16];
        int len = snprintf(num_buf, sizeof(num_buf), "%d", lineIndex + 1);
        int num_x = (editorView.x - 12) - (len * font_state.char_width);

        uint32_t num_color = (lineIndex == editor.cursor.line) ? 0x00CCCCCC : 0x006E7681;
        draw_text_clipped(num_x, y, num_buf, num_color, gutter_clip);

        CachedLine* line = &editor.visibleLines[ringBufferIndex];

        int x = editorView.x + (0/*col*/ * font_state.char_width) - editor.scroll_left;

        for (int j = 0; j < line->tokensCount; j++)
        {
            Token* token = &line->tokens[j];
            draw_text((token->columnVisual/*col*/ * font_state.char_width) + x, y, token->text, token->colorId);
        }
    }

    // 3. Render cursor inside `editorView`
    int cx = editorView.x + (editor.cursor.column * font_state.char_width) - editor.scroll_left;
    int cy = editorView.y + (editor.cursor.line * font_state.line_height) - editor.scroll_top;

    Rect cursor_rect = { cx, cy, 2, font_state.line_height };
    draw_rect_clipped(cursor_rect, 0x0089B4FA, editorView);
}

static inline void append_cached_token(CachedLine* line, const char* charBuf, int bufLen, int columnVisual, uint8_t styleId)
{
    int idx = line->tokensCount;

    if (idx >= line->tokensCapacity)
    {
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

    Token* token = &line->tokens[idx];
    int requiredBytes = bufLen + 1;

    // Reuse existing text buffer if it's big enough; otherwise grow with a small minimum (e.g., 32 bytes)
    if (requiredBytes > token->textCapacity)
    {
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

void new_decodeLineTokens(int new_lowerBound, int loopLimit_argument, int view_startLineIndex, int scrollLeft, int viewportWidth)
{
    int new_lineStart = 0;
    int new_lineEnd = -1;
    if (new_lowerBound < editor.line_ends_count && new_lowerBound != 0) {
        new_lineEnd = editor.line_ends[new_lowerBound - 1];
    }

    char local_charBuffer[2048];

    int ringBufferIndex = (editor.ringBuffer_indexZero - 1) + (new_lowerBound - view_startLineIndex);
    if (ringBufferIndex >= editor.virtualCount) {
        ringBufferIndex -= editor.virtualCount;
    }

    const int local_characterWidth = font_state.char_width;

    int firstVisibleCol = (scrollLeft / local_characterWidth) - 1;
    if (firstVisibleCol < 0) {
        firstVisibleCol = 0;
    }
    const int lastVisibleCol = ((scrollLeft + viewportWidth + local_characterWidth - 1) / local_characterWidth) + 1;

    for (int indexLine = new_lowerBound; indexLine < loopLimit_argument; indexLine++)
    {
        ringBufferIndex++;
        if (ringBufferIndex >= editor.virtualCount) {
            ringBufferIndex = 0;
        }

        CachedLine* line = &editor.visibleLines[ringBufferIndex];
        line->tokensCount = 0; // Keep allocated token text buffers alive for reuse

        new_lineStart = new_lineEnd + 1;
        if (indexLine < editor.line_ends_count) {
            new_lineEnd = editor.line_ends[indexLine];
        } else {
            new_lineEnd = new_lineStart;
        }

        if (new_lineStart != new_lineEnd)
        {
            const int safeLineEnd = new_lineEnd < editor.style_buffer_count ? new_lineEnd : editor.style_buffer_count;

            int innerI = new_lineStart;
            int col = 0;

            // Fast-skip leading indentation AND everything left of firstVisibleCol
            while (innerI < safeLineEnd)
            {
                const uint8_t byte = editor.text_buffer[innerI];

                if (byte == 0x20) {
                    col++;
                    innerI++;
                } else if (byte == 0x09) {
                    col += 4 - (col & 3);
                    innerI++;
                } else if (col < firstVisibleCol) {
                    col++;
                    innerI++;
                    while (innerI < safeLineEnd && (editor.text_buffer[innerI] & 0xC0) == 0x80) {
                        innerI++;
                    }
                } else {
                    break;
                }
            }

            if (innerI >= safeLineEnd || col >= lastVisibleCol) {
                continue;
            }

            int countDrawnCharacters = col;

            while (innerI < safeLineEnd && col < lastVisibleCol)
            {
                int bufIdx = 0;
                const uint8_t initialStyleId = editor.style_buffer[innerI];

                while (innerI < safeLineEnd && bufIdx < 2044 && col < lastVisibleCol)
                {
                    const uint8_t byte = editor.text_buffer[innerI];

                    if (editor.style_buffer[innerI] != initialStyleId && byte != 0x20 && byte != 0x09) {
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
                        while (innerI < safeLineEnd && (editor.text_buffer[innerI] & 0xC0) == 0x80) {
                            local_charBuffer[bufIdx++] = (char)editor.text_buffer[innerI++];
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
                        initialStyleId
                    );
                }

                countDrawnCharacters = col;
            }
        }
        else {
            /*

TODO: this isn't working?

Two Details to Watch For

• Check append_cached_token for len == 0: Make sure append_cached_token handles len == 0 cleanly (e.g., malloc(1) or ensuring token->text != NULL and writing token->text[0] = '\0'). If append_cached_token calls malloc(len) directly without + 1, malloc(0) can return NULL on some C runtimes, which would still leave token->text == NULL when you later call memmove or realloc on it.
• Whitespace-only lines: Notice that lines containing only spaces or tabs (new_lineStart != new_lineEnd) hit the if branch, skip all whitespace in the first while loop, and hit if (innerI >= safeLineEnd) continue;—leaving line->tokensCount == 0 just like an empty line. If your text insertion logic expects every line to have at least 1 token, add the same empty token fallback right after the inner while loops when line->tokensCount == 0:

            */
            char emptyBuf[1] = { '\0' };
            append_cached_token(
                line,
                emptyBuf,
                0,
                0,
                0 // default style ID
            );
        }
    }
}

void forPurposeOfEditing_decodeLineTokens(int new_lowerBound, int loopLimit_argument, int view_startLineIndex, int scrollLeft, int viewportWidth) {
    int new_lineStart = 0;
    int new_lineEnd = -1;
    if (new_lowerBound < editor.line_ends_count && new_lowerBound != 0) {
        new_lineEnd = editor.line_ends[new_lowerBound - 1];
    }

    char local_charBuffer[2048];

    int ringBufferIndex = (editor.ringBuffer_indexZero - 1) + (new_lowerBound - view_startLineIndex);
    if (ringBufferIndex >= editor.virtualCount) {
        ringBufferIndex -= editor.virtualCount;
    }

    const int local_characterWidth = font_state.char_width;

    int firstVisibleCol = (scrollLeft / local_characterWidth) - 1;
    if (firstVisibleCol < 0) {
        firstVisibleCol = 0;
    }
    const int lastVisibleCol = ((scrollLeft + viewportWidth + local_characterWidth - 1) / local_characterWidth) + 1;

    for (int indexLine = new_lowerBound; indexLine < loopLimit_argument; indexLine++)
    {
        ringBufferIndex++;
        if (ringBufferIndex >= editor.virtualCount) {
            ringBufferIndex = 0;
        }

        CachedLine* line = &editor.visibleLines[ringBufferIndex];
        line->tokensCount = 0; // Keep allocated token text buffers alive for reuse

        new_lineStart = new_lineEnd + 1;
        if (indexLine < editor.line_ends_count) {
            new_lineEnd = editor.line_ends[indexLine];
        } else {
            new_lineEnd = new_lineStart;
        }

        if (new_lineStart != new_lineEnd)
        {
            const int safeLineEnd = new_lineEnd < editor.style_buffer_count ? new_lineEnd : editor.style_buffer_count;

            int innerI = new_lineStart;
            int col = 0;

            // 1. Only skip characters strictly to the LEFT of firstVisibleCol (keep visible indentation!)
            while (innerI < safeLineEnd && col < firstVisibleCol)
            {
                const uint8_t byte = editor.text_buffer[innerI];

                if (byte == 0x20) {
                    col++;
                    innerI++;
                } else if (byte == 0x09) {
                    const int nextCol = col + (4 - (col & 3));
                    // If a tab crosses firstVisibleCol, stop here so its visible spaces are emitted
                    if (nextCol > firstVisibleCol) {
                        break;
                    }
                    col = nextCol;
                    innerI++;
                } else {
                    col++;
                    innerI++;
                    while (innerI < safeLineEnd && (editor.text_buffer[innerI] & 0xC0) == 0x80) {
                        innerI++;
                    }
                }
            }

            if (innerI < safeLineEnd && col < lastVisibleCol)
            {
                int countDrawnCharacters = col;

                while (innerI < safeLineEnd && col < lastVisibleCol)
                {
                    int bufIdx = 0;
                    const uint8_t initialStyleId = editor.style_buffer[innerI];

                    while (innerI < safeLineEnd && bufIdx < 2044 && col < lastVisibleCol)
                    {
                        const uint8_t byte = editor.text_buffer[innerI];

                        if (editor.style_buffer[innerI] != initialStyleId && byte != 0x20 && byte != 0x09) {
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
                            while (innerI < safeLineEnd && (editor.text_buffer[innerI] & 0xC0) == 0x80) {
                                local_charBuffer[bufIdx++] = (char)editor.text_buffer[innerI++];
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
                            initialStyleId
                        );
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
                0 // default style ID
            );
        }
    }
}

void scroll_determine_scrolled_into_view(void) {
    int local_prevVli = editor.virtualIndexLine;
    int local_currVli = editor.scroll_top / font_state.line_height | 0;
    editor.virtualIndexLine = local_currVli;

    int diff = local_currVli - local_prevVli;

    int new_lowerBound = 0;

    if (diff != 0) {
        //if (cursor_editKind !== 0 /*EditKind.None*/) {
        //    finalizeEdit();
        //}

        if (diff >= editor.virtualCount || diff <= -editor.virtualCount) {
            new_lowerBound = local_currVli;
            diff = editor.virtualCount; // Bound the loop run to the size of your screen viewport
        }
        else if (diff > 0) {
            new_lowerBound = local_prevVli + editor.virtualCount;
            editor.ringBuffer_indexZero = (editor.ringBuffer_indexZero + diff) % editor.virtualCount;
        }
        else {
            new_lowerBound = local_currVli;
            diff *= -1;
            editor.ringBuffer_indexZero = (editor.ringBuffer_indexZero - diff + editor.virtualCount) % editor.virtualCount;
        }

        new_decodeLineTokens(new_lowerBound, new_lowerBound + diff, local_currVli, editor.scroll_left, editor.lastSeenEditorViewW);
    }
    else {
        // If diff is 0 (like a pure horizontal scroll), no newly visible lines need decoding
        new_lowerBound = 0;
        diff = 0;
    }
}

void setEditorAsFocusContext(void)
{
    if (ui.focus.focusContextKind == FocusContextKind_Editor)
        return;
    
    ui.focus.focusContextKind = FocusContextKind_Editor;
    ui.focus.focusTarget = 0;
    mark_dirty(DirtyKind_Focus, ui.layout.app_area);
}

void editorRender_explicitlyFocused(void)
{
    draw_rect_outline(ui.layout.editor.area, 0x00D946EF, 2);
}

void editorLButtonDown(HWND hwnd, UINT msg)
{
    FINALIZE_EDIT_IF_PENDING();

    if (point_in_rect_aaa(ui.layout.editor.text))
    {
        if (editor.line_ends_count > 0)
        {
            int rel_y = (ui.mouseY - ui.layout.editor.text.y) + editor.scroll_top;
            int clicked_line = clamp_int(rel_y / font_state.line_height, 0, editor.line_ends_count - 1);

            int rel_x = (ui.mouseX - ui.layout.editor.text.x) + editor.scroll_left + (font_state.char_width / 2);
            int max_col = getLine_lastValidColumn(clicked_line);
            int clicked_col = clamp_int(rel_x / font_state.char_width, 0, max_col);

            editor.cursor.line   = clicked_line;
            editor.cursor.column = clicked_col;
            mark_dirty(DirtyKind_Cursor, ui.layout.editor.area);
            mark_dirty(DirtyKind_Status, ui.layout.footer.area);
        }
    }
    else if (point_in_rect_aaa(ui.layout.editor.verticalScroll))
    {
        if (vscrollbar_handle_mouse(DragKind_Editor_VerticalScroll, msg, ui.layout.editor.verticalScroll, ui.layout.editor.contentHeight, ui.layout.editor.text.h, &editor.scroll_top, DirtyKind_Editor, ui.layout.editor.area, hwnd))
        {
            scroll_determine_scrolled_into_view();
        }
        // Update editor.scroll_top & set ui.dirty_flags |= DirtyKind_Editor
    }
    else if (hscrollbar_handle_mouse(DragKind_Editor_HorizontalScroll, msg, ui.layout.editor.horizontalScroll, ui.layout.editor.contentWidth, ui.layout.editor.text.w, &editor.scroll_left, DirtyKind_Editor, ui.layout.editor.area, hwnd))
    {

    }
}

void editorMouseMove(void) {
    
}

LRESULT editorMouseWheel(WPARAM wParam)
{
    FINALIZE_EDIT_IF_PENDING();

    int wheel_delta = GET_WHEEL_DELTA_WPARAM(wParam);
    int scroll_step = (wheel_delta / WHEEL_DELTA) * (font_state.line_height * 3);
    int viewport_h  = frameBuffer.height - 70; // Subtract header (34) + status bar (24) + bottom scrollbar (12)

    editor.scroll_top -= scroll_step;

    int max_scroll = (editor.line_ends_count * font_state.line_height) - viewport_h + font_state.line_height;
    if (max_scroll < 0) max_scroll = 0;
    if (editor.scroll_top < 0) editor.scroll_top = 0;
    if (editor.scroll_top > max_scroll) editor.scroll_top = max_scroll;

    mark_dirty(DirtyKind_Editor, ui.layout.editor.area);

    scroll_determine_scrolled_into_view();

    return 0;
}

LRESULT editorKeyDown_VK_LEFT(bool ctrl) {
    FINALIZE_EDIT_IF_PENDING();
    if (editor.cursor.column > 0) {
        editor.cursor.column--;
        mark_dirty(DirtyKind_Cursor, ui.layout.editor.area);
    }
    else if (editor.cursor.line) {
        editor.cursor.line--;
        editor.cursor.column = getLine_lastValidColumn(editor.cursor.line);
        mark_dirty(DirtyKind_Cursor, ui.layout.editor.area);
    }
    return 0;
}

LRESULT editorKeyDown_VK_RIGHT(bool ctrl) {
    FINALIZE_EDIT_IF_PENDING();
    if (editor.cursor.column < getLine_lastValidColumn(editor.cursor.line)) {
        editor.cursor.column++;
        mark_dirty(DirtyKind_Cursor, ui.layout.editor.area);
    }
    else if (editor.cursor.line < editor.line_ends_count - 1) {
        editor.cursor.line++;
        editor.cursor.column = 0;
        mark_dirty(DirtyKind_Cursor, ui.layout.editor.area);
    }
    return 0;
}

LRESULT editorKeyDown_VK_UP(bool ctrl) {
    FINALIZE_EDIT_IF_PENDING();
    if (ctrl) {
        int next_scroll_top = max_int(0, editor.scroll_top - font_state.line_height);
        if (next_scroll_top != editor.scroll_top) {
            editor.scroll_top = next_scroll_top;
            mark_dirty(DirtyKind_Editor, ui.layout.editor.area);
            scroll_determine_scrolled_into_view();
        }
    }
    return 0;
}

LRESULT editorKeyDown_VK_DOWN(bool ctrl) {
    FINALIZE_EDIT_IF_PENDING();
    if (ctrl) {
        int total_content_h = editor.line_ends_count * font_state.line_height;
        int max_scroll_top  = max_int(0, total_content_h - ui.layout.editor.text.h);
        int next_scroll_top = min_int(max_scroll_top, editor.scroll_top + font_state.line_height);
        if (next_scroll_top != editor.scroll_top) {
            editor.scroll_top = next_scroll_top;
            mark_dirty(DirtyKind_Editor, ui.layout.editor.area);
            scroll_determine_scrolled_into_view();
        }
    }
    else {
        // TODO: this
    }
    return 0;
}

void editorSaveFile(const char *path) {

    FINALIZE_EDIT_IF_PENDING();

    if (!path || path[0] == '\0' || !editor.text_buffer) {
        FATAL();
        return;
        //return false;
    }

    // Convert UTF-8 path to UTF-16 for CreateFileW
    int wide_len = MultiByteToWideChar(CP_UTF8, 0, path, -1, NULL, 0);
    if (wide_len <= 0) {
        FATAL();
        return;
        //return false;
    }

    WCHAR *wide_path = (WCHAR *)malloc((size_t)wide_len * sizeof(WCHAR));
    if (!wide_path) {
        FATAL();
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
        NULL
    );

    free(wide_path);

    if (hFile == INVALID_HANDLE_VALUE) {
        FATAL();
        return;
        //return false;
    }

    DWORD bytesWritten = 0;

    // 1. Write UTF-8 BOM if present originally
    if (editor.had_bom) {
        static const uint8_t utf8_bom[3] = { 0xEF, 0xBB, 0xBF };
        if (!WriteFile(hFile, utf8_bom, sizeof(utf8_bom), &bytesWritten, NULL)) {
            CloseHandle(hFile);
            FATAL();
            return;
            //return false;
        }
    }

    // 2. OPTION A: Fast path if natively LF (2) — single syscall, zero copying
    if (editor.line_ending_kind == 2) {
        if (editor.text_buffer_count > 0) {
            if (!WriteFile(hFile, editor.text_buffer, (DWORD)editor.text_buffer_count, &bytesWritten, NULL)) {
                CloseHandle(hFile);
                FATAL();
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

        for (size_t i = 0; i < editor.text_buffer_count; i++) {
            if (write_idx >= sizeof(write_buffer) - 2) {
                if (!WriteFile(hFile, write_buffer, (DWORD)write_idx, &bytesWritten, NULL)) {
                    CloseHandle(hFile);
                    FATAL();
                    return;
                    //return false;
                }
                write_idx = 0;
            }

            uint8_t b = editor.text_buffer[i];

            if (b == LF) {
                if (editor.line_ending_kind == 3) {      // Restore CRLF
                    write_buffer[write_idx++] = CR;
                    write_buffer[write_idx++] = LF;
                }
                else if (editor.line_ending_kind == 1) { // Restore CR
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
                FATAL();
                return;
                //return false;
            }
        }
    }

    CloseHandle(hFile);
    //return true;
}

LRESULT editorKeyDown(WPARAM wParam, bool ctrl)
{
    //if (ctrl && wParam == 'S') {
    //    editorSaveFile(editor.file_path);
    //    return 0;
    //}

    switch (wParam)
    {
        case 'S':
        //case 's': > do I need case 'S' and case 's'? < No — in WM_KEYDOWN, you only need case 'S': (uppercase 0x53), because virtual-key codes for letters are always uppercase regardless of Shift or Caps Lock...
            if (ctrl) {
                editorSaveFile(editor.file_path);
            }
            return 0;
        case VK_LEFT:
            return editorKeyDown_VK_LEFT(ctrl);
        case VK_RIGHT:
            return editorKeyDown_VK_RIGHT(ctrl);
        case VK_UP:
            return editorKeyDown_VK_UP(ctrl);
        case VK_DOWN:
            return editorKeyDown_VK_DOWN(ctrl);
    }
}

LRESULT editorEventChar(WPARAM wParam, bool ctrl) {
    char ch = (char)wParam;

    if (!ctrl) {
        if (ch == '\b') {
            //line_delete_char(&editor.lines[editor.cursor_line], --editor.cursor_column);
            // TODO: this
        }
        else if (ch == '\r') {
            //// TODO: Enter
            //if (editor.cursor_line < editor.line_ends_count)
            //{
            //    editor.cursor_line++;
            //    editor.cursor_column = 0;
            //}
            // TODO: this
        }
        else if (ch >= 32 && ch < 127) {
            editor_editEvent_insert(ch);
        }
    }
    //else {
    //    if (ch == 's') {
    //        editorSaveFile(editor.file_path);
    //    }
    //}

    return 0;
}

void editorRender(void) {
    // Clear ONLY the gutter and editor text (not the header, explorer, or status bar)
    draw_rect(ui.layout.editor.gutter, settings.appColors.gutterBackgroundColor);
    draw_rect((Rect){ui.layout.editor.text.x + ui.layout.editor.gutter.w - 1, ui.layout.header.area.h, 1, ui.layout.editor.gutter.h}, 0x002B2B2B);
    draw_rect(ui.layout.editor.text, settings.appColors.editorBackgroundColor);

    // Render all visible lines & gutter numbers...
    render_scrollbars_editor(ui.layout.editor.text.x, ui.layout.header.area.h, ui.layout.editor.text.h, ui.layout.editor.text);
    render_editor(ui.layout.editor.text, ui.layout.editor.gutter.w);
}

void editorLayout(void) {
    int gutter_w = get_gutter_width();
    ui.layout.editor.gutter = (Rect){ui.layout.editor.x, ui.layout.app_content_y, gutter_w, ui.layout.app_content_h - SCROLLBAR_SIZE};
    ui.layout.editor.text = (Rect){ui.layout.editor.x + gutter_w, ui.layout.app_content_y, frameBuffer.width - (ui.layout.editor.x + gutter_w) - SCROLLBAR_SIZE, ui.layout.app_content_h - SCROLLBAR_SIZE};
    ui.layout.editor.verticalScroll = (Rect){frameBuffer.width - SCROLLBAR_SIZE, ui.layout.app_content_y, SCROLLBAR_SIZE, ui.layout.app_content_h - SCROLLBAR_SIZE};
    ui.layout.editor.horizontalScroll = (Rect){ui.layout.editor.x, ui.layout.app_content_y + ui.layout.app_content_h - SCROLLBAR_SIZE, frameBuffer.width - ui.layout.editor.x - SCROLLBAR_SIZE, SCROLLBAR_SIZE};

    ui.layout.editor.area = (Rect){
        ui.layout.editor.gutter.x,
        ui.layout.editor.gutter.y,
        frameBuffer.width - ui.layout.editor.gutter.x,
        ui.layout.editor.gutter.h + ui.layout.editor.horizontalScroll.h};

    ui.layout.editor.contentHeight = editor.line_ends_count * font_state.line_height;
    ui.layout.editor.contentWidth = editor.max_line_length * font_state.char_width;

    if (editor.lastSeenEditorViewH != ui.layout.editor.text.h) {
        editor.lastSeenEditorViewH = ui.layout.editor.text.h;
        free_cached_lines();
        editor.virtualCount = (ui.layout.editor.text.h + font_state.line_height - 1) / font_state.line_height;
        editor.visibleLines = calloc(editor.virtualCount, sizeof(CachedLine));
        editor.editLines = calloc(editor.virtualCount, sizeof(EditLine));
    }
    
    if (ui.layout.editor.text.w != editor.lastSeenEditorViewW) {
        editor.lastSeenEditorViewW = ui.layout.editor.text.w;
        editor.visible_cols = (ui.layout.editor.text.w / font_state.char_width) + 2;
    }
}

// Yes, you can change char* text; to uint8_t* text;, and it is actually a cleaner fit for raw UTF-8 byte buffers in C because uint8_t is
// guaranteed to be unsigned (0 to 255), avoiding accidental negative values when indexing lookup tables with non-ASCII bytes.
// C treats char*, signed char*, and uint8_t* (unsigned char*) as distinct, incompatible pointer types.
// Passing a uint8_t* directly to standard C library functions will trigger -Wincompatible-pointer-types warnings (or errors in C++):
// uint8_t* text = (uint8_t*)"hello world";
// <string.h> functions (strlen, strcmp, strstr): Also require a (const char*) cast.
