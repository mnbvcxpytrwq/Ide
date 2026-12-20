#include <windows.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h> // Required for memcmp
#include <math.h>
#include "editor.h"
#include "fonts.h"
#include "frameBuffer.h"
#include "util.h"
#include "parser.h"
#include "ui.h"
#include "settings.h"

struct EditorState editor = {0}; // Zero-initializes all fields and pointers to 0/NULL

VoidCallbackFn decode_when_opening_file_callback = NULL;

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
        &editor.text_buffer
    );
}

static inline bool edi_ensureCapacity_style(uint32_t pos, uint32_t len) {
    return ensure_capacity_uint8_t_buffer(
        pos,
        len,
        &editor.style_buffer_count,
        &editor.style_buffer_capacity,
        &editor.style_buffer
    );
}

static inline bool edi_ensureCapacity_insertion(uint32_t pos, uint32_t len) {
    return ensure_capacity_uint8_t_buffer(
        pos,
        len,
        &editor.insert_buffer_count,
        &editor.insert_buffer_capacity,
        &editor.insert_buffer
    );
}

void edi_finalizeEdit_insertLtr(void) {
    edi_ensureCapacity_text(editor.editPosition, editor.editLength);
    edi_ensureCapacity_style(editor.editPosition, editor.editLength);

    edi_throwException(ExceptionKind_Todo);
}

/// @brief TODO: make sure you keep the style buffer size in sync so you don't need bounds checks in your code itself when scrolling to determine the syntax highlighting.
/// I want to focus on extremely strict mixing of pending edits and cursor movements. So anything that can move the cursor I'll have invoke this conditionally if there is a pending edit.
/// ^ batch edit checking is extremely minimal, cuz I'm not gonna have to check cursor position given that any other movement of the cursor would have ended up finalizing the pending edit.
void edi_finalizeEdit(void) {
    switch (editor.editKind) {
        case EditKind_InsertLtr:
            edi_finalizeEdit_insertLtr();
            break;
    }

    editor.editKind = EditKind_None;
    editor.editLine = 0;
    editor.editColumn = 0;
    editor.editPosition = 0;
    editor.editLength = 0;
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
    if (editor.editKind != continuationEditKind) {
        edi_finalizeEdit();
        return false;
    }
    else {
        return true;
    }
}

/// @brief -1 (if lineIndex is NOT in view), otherwise a valid ringBuffer index.
static inline int toRingBufferIndex(int lineIndex) {
    int virtualIndex = lineIndex - editor.virtualIndexLine;
    if (virtualIndex >= editor.virtualCount || virtualIndex < 0) {
        return -1;
    }
    else {
        return (virtualIndex + editor.ringBuffer_indexZero) % editor.virtualCount;
    }
}

/// @brief TODO: how do I separate edits from "FPS"? this is gonna tie them together.
void editor_editEvent_insert_rendering(char ch) {
    // I have to determine whether the line being typed on is visible or not.
    //editor.editLength
    int ringBufferIndex = toRingBufferIndex(editor.cursor_line);
    //printf("%d\n", ringBufferIndex);
    //printf("%d\n", ringBufferIndex);

    // I wanna confirm that I have the text that they're seeing on screen

    // right, there's two of these cause an empty line is null
    // although maybe there isn't in the C app cuz I don't need to group by color screen
    // but maybe I could do that how does changing color in C app work?
    CachedLine* cachedLine = &editor.cachedLines[ringBufferIndex];

    int tokenIndex = 0;
    Token* token = NULL;
    int goalColumn = editor.cursor_column;
    int runningColumn = 0;
    int relativeIndex = 0;

    for (int i = 0; i < cachedLine->tokensCount; i++) {
        Token* checkToken = &cachedLine->tokens[i];
        if (goalColumn <= runningColumn + checkToken->textLength) {
            tokenIndex = i;
            token = checkToken;
            relativeIndex = goalColumn - runningColumn;
            break;
        }
        runningColumn += checkToken->textLength;
    }

    // Yes, you can change char* text; to uint8_t* text;, and it is actually a cleaner fit for raw UTF-8 byte buffers in C because uint8_t is
    // guaranteed to be unsigned (0 to 255), avoiding accidental negative values when indexing lookup tables with non-ASCII bytes.
    // C treats char*, signed char*, and uint8_t* (unsigned char*) as distinct, incompatible pointer types.
    // Passing a uint8_t* directly to standard C library functions will trigger -Wincompatible-pointer-types warnings (or errors in C++):
    // uint8_t* text = (uint8_t*)"hello world";
    // <string.h> functions (strlen, strcmp, strstr): Also require a (const char*) cast.

    //printf("%d:%s\n", relativeIndex, token->text);

    int requiredBytes;
    if (token == NULL) {
        requiredBytes = 2;
    }
    else {
        requiredBytes = (token->textLength) + 2; // this is plus 2, plus 1 for the line end then +1 for the additional character?
    }
    
    // Reuse existing text buffer if it's big enough; otherwise grow with a small minimum (e.g., 32 bytes)
    if (requiredBytes > token->textCapacity)
    {
        int newTextCap = requiredBytes < 32 ? 32 : (requiredBytes + 32 /*holding down an insert gets 32 padding so you don't realloc over and over vs when scrolling where you'd want it to be as small as possible I imagine*/);
        char* newText = realloc(token->text, (size_t)newTextCap);
        if (!newText) {
            FATAL();
            return; // Out of memory
        }
        token->text = newText;
        token->textCapacity = newTextCap;
    }

    // Use memmove instead of memcpy, because the source and destination ranges overlap within the same token->text buffer—using memcpy on overlapping memory causes undefined behavior and can overwrite characters before they are copied.
    // 1. Shift existing bytes right by 1 starting at insertIndex
    // (If token->text is null-terminated, add + 1 to the byte count to move '\0' too)
    memmove(
        token->text + relativeIndex + 1,   // destination: 1 byte to the right
        token->text + relativeIndex,       // source: starting at the insertion point
        token->textLength - relativeIndex  // number of bytes to shift
    );

    // 2. Write the new character into the opened slot
    token->text[relativeIndex] = ch;

    // 3. Update the token's length
    token->textLength++;

    //edi_ensureCapacity_insertion(editor.cursor_column, 1);
    //editor.insert_buffer[editor.insert_buffer_count] = ch;
    //editor.insert_buffer_count++;

    mark_dirty(DirtyKind_Editor, ui.layout.editor_area);

    // k I gotta go anyway I gotta get ready
}

void editor_editEvent_insert(char ch) {

    if (!TRY_BATCH_CONTINUE_WITH(EditKind_InsertLtr)) {
        editor.editKind = EditKind_InsertLtr;
        editor.editLine = editor.cursor_line;
        editor.editColumn = editor.cursor_column;
        editor.editPosition = getPositionIndex_cursor();
    }

    edi_ensureCapacity_insertion(editor.insert_buffer_count, 1);
    editor.insert_buffer[editor.insert_buffer_count] = ch;
    editor.insert_buffer_count++;
    char* str = malloc(editor.insert_buffer_count + 1);
    // assume it is ASCII for debugging here
    //snprintf(str, editor.insert_buffer_count, "%s", dir_path);
    memmove(str, editor.insert_buffer, editor.insert_buffer_count);
    str[editor.insert_buffer_count] = '\0';
    printf("%s\n", str);
    free(str);

    editor_editEvent_insert_rendering(ch);
}

void editor_delete(void) {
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
        if (py < 0 || py >= fb.height)
            continue;

        uint32_t *fb_row = fb.pixels + (py * fb.width);
        uint8_t *src_row = g->bitmap + (row * g->pitch);

        for (int col = 0; col < g->width; col++)
        {
            uint32_t alpha = src_row[col];
            if (alpha == 0)
                continue;

            int px = start_x + col;
            if (px < 0 || px >= fb.width)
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
    free(editor.text_buffer);
    free(editor.line_ends);

    editor.text_buffer          = raw_buffer;
    editor.text_buffer_count    = text_byte_length;
    editor.text_buffer_capacity = padded_length;

    editor.line_ends            = line_ends;
    editor.line_ends_count      = line_ends_count;
    editor.line_ends_capacity   = line_ends_capacity;

    editor.had_bom              = had_bom_mark;
    editor.line_ending_kind     = line_ending_kind;
    editor.max_line_length      = max_line_length;

    ui.layout.ed_content_h = editor.line_ends_count * font_state.line_height;
    ui.layout.ed_content_w = editor.max_line_length * font_state.char_width;

    // Reset cursor and scroll
    editor.cursor_line          = 0;
    editor.cursor_column        = 0;
    editor.scroll_top           = 0;
    editor.scroll_left          = 0;

    parse();

    editor.virtualIndexLine = editor.virtualCount;
    decode_when_opening_file_callback();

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
    return getLineStart_pos(editor.cursor_line) + editor.cursor_column;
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

void render_scrollbars_editor(int editor_x, int content_y, int content_h, Rect editorView)
{
    // 2. Editor right scrollbar (uses ui.layout.editor_vscroll directly)
    int prev_scroll_top = editor.scroll_top;
    ui_vscrollbar(DragKind_Editor_VerticalScroll, ui.layout.editor_vscroll, ui.layout.ed_content_h, editorView.h, editor.scroll_top);
    if (editor.scroll_top != prev_scroll_top)
    {
        decode_when_opening_file_callback();
    }

    // Bottom horizontal scrollbar (uses ui.layout.editor_hscroll directly)
    ui_hscrollbar(3, ui.layout.editor_hscroll, ui.layout.ed_content_w, editorView.w, &editor.scroll_left);

    // Bottom-right corner dead-zone square between vertical & horizontal scrollbars
    draw_rect((Rect){ ui.layout.editor_vscroll.x, ui.layout.editor_hscroll.y, SCROLLBAR_SIZE, SCROLLBAR_SIZE }, 0x00252526);
}

void drawStatusText(int status_h)
{
    // 5. Bottom Status Bar
    Rect status_rect = {0, fb.height - status_h, fb.width, status_h};
    draw_rect(status_rect, 0x00181818);
    char status_text[128];
    snprintf(status_text, sizeof(status_text), "(%d, %d) | (%d) | (0) | (0)",
            editor.cursor_line + 1, editor.cursor_column + 1, editor.line_ends_count);
    draw_text(status_rect.x + 8, status_rect.y + 3, status_text, 0x00CCCCCC);
}

static void free_cached_lines(void)
{
    if (!editor.cachedLines) {
        return;
    }

    for (int i = 0; i < editor.virtualCount; i++)
    {
        CachedLine* line = &editor.cachedLines[i];
        if (line->tokens)
        {
            // Loop up to tokensCapacity (not tokensCount) so pooled buffers from earlier frames are freed
            for (int j = 0; j < line->tokensCapacity; j++)
            {
                free(line->tokens[j].text);
            }
            free(line->tokens);
        }
    }

    free(editor.cachedLines);
    editor.cachedLines = NULL;
}

void render_editor_and_status(Rect editorView, int gutter_w, int status_h)
{
    // 6. Status Bar (only when cursor moved, line count changed, or resize)
    Rect status_rect = {0, fb.height - status_h, fb.width, status_h};
    draw_rect(status_rect, 0x00181818);
    drawStatusText(status_h);

    if (editorView.w <= 0 || editorView.h <= 0) return;

    if (ui.mouse_clicked &&
        ui.mouse_x >= editorView.x && ui.mouse_x < editorView.x + editorView.w &&
        ui.mouse_y >= editorView.y && ui.mouse_y < editorView.y + editorView.h)
    {
        if (editor.line_ends_count > 0)
        {
            // 1. Convert mouse Y to line index and clamp to [0, line_ends_count - 1]
            int rel_y = (ui.mouse_y - editorView.y) + editor.scroll_top;
            int clicked_line = clamp_int(rel_y / font_state.line_height, 0, editor.line_ends_count - 1);

            // 2. Convert mouse X to column index (add half char_width to snap to nearest edge)
            int rel_x = (ui.mouse_x - editorView.x) + editor.scroll_left + (font_state.char_width / 2);
            int max_col =  getLine_lastValidColumn(clicked_line);
            int clicked_col = clamp_int(rel_x / font_state.char_width, 0, max_col);

            editor.cursor_line = clicked_line;
            editor.cursor_column = clicked_col;
        }
    }

    Rect gutter_clip = { editorView.x - gutter_w, editorView.y, gutter_w - 1, editorView.h };

    // 2. Calculate visible line and column ranges inside `editorView`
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

        uint32_t num_color = (lineIndex == editor.cursor_line) ? 0x00CCCCCC : 0x006E7681;
        draw_text_clipped(num_x, y, num_buf, num_color, gutter_clip);

        CachedLine* cachedLine = &editor.cachedLines[ringBufferIndex];

        int x = editorView.x + (0/*col*/ * font_state.char_width) - editor.scroll_left;

        for (int j = 0; j < cachedLine->tokensCount; j++)
        {
            Token* token = &cachedLine->tokens[j];
            draw_text((token->column/*col*/ * font_state.char_width) + x, y, token->text, token->colorId);
        }
    }

    // 3. Render cursor inside `editorView`
    int cx = editorView.x + (editor.cursor_column * font_state.char_width) - editor.scroll_left;
    int cy = editorView.y + (editor.cursor_line * font_state.line_height) - editor.scroll_top;

    Rect cursor_rect = { cx, cy, 2, font_state.line_height };
    draw_rect_clipped(cursor_rect, 0x0089B4FA, editorView);
}

static inline void append_cached_token(CachedLine* cachedLine, const char* charBuf, int bufLen, int column, uint8_t styleId)
{
    int idx = cachedLine->tokensCount;

    if (idx >= cachedLine->tokensCapacity)
    {
        int oldCapacity = cachedLine->tokensCapacity;
        int newCapacity = (oldCapacity == 0) ? 8 : oldCapacity * 2;
        void* newTokens = realloc(cachedLine->tokens, (size_t)newCapacity * sizeof(cachedLine->tokens[0]));
        if (!newTokens) {
            return; // Out of memory
        }
        cachedLine->tokens = newTokens;
        cachedLine->tokensCapacity = newCapacity;

        // Zero-initialize newly added token slots so text == NULL and textCapacity == 0
        memset(&cachedLine->tokens[oldCapacity], 0, (size_t)(newCapacity - oldCapacity) * sizeof(cachedLine->tokens[0]));
    }

    Token* token = &cachedLine->tokens[idx];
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
    token->column = column;
    token->textLength = bufLen;
    token->colorId = settings.tokenColors[styleId];

    cachedLine->tokensCount++;
}

void new_decodeLineTokens(int new_lowerBound, int loopLimit_argument, int view_startLineIndex, int scrollLeft, int viewportWidth)
{
    const int* local_lineEndPositionList_data = editor.line_ends;
    const int local_lineEndPositionList_count = editor.line_ends_count;

    int new_lineStart = 0;
    int new_lineEnd = -1;
    if (new_lowerBound < local_lineEndPositionList_count && new_lowerBound != 0) {
        new_lineEnd = local_lineEndPositionList_data[new_lowerBound - 1];
    }

    const int new_loopLimit = loopLimit_argument;
    const int local_virtualCount = editor.virtualCount;
    const uint8_t* local_bytes = (const uint8_t*)editor.text_buffer;
    const uint8_t* local_styles = (const uint8_t*)editor.style_buffer;
    const int maxStyleLen = editor.style_buffer_count;

    char local_charBuffer[2048];

    int ringBufferIndex = (editor.ringBuffer_indexZero - 1) + (new_lowerBound - view_startLineIndex);
    if (ringBufferIndex >= local_virtualCount) {
        ringBufferIndex -= local_virtualCount;
    }

    const int local_characterWidth = font_state.char_width;

    int firstVisibleCol = (scrollLeft / local_characterWidth) - 1;
    if (firstVisibleCol < 0) {
        firstVisibleCol = 0;
    }
    const int lastVisibleCol = ((scrollLeft + viewportWidth + local_characterWidth - 1) / local_characterWidth) + 1;

    for (int indexLine = new_lowerBound; indexLine < new_loopLimit; indexLine++)
    {
        ringBufferIndex++;
        if (ringBufferIndex >= local_virtualCount) {
            ringBufferIndex = 0;
        }

        CachedLine* cachedLine = &editor.cachedLines[ringBufferIndex];
        cachedLine->tokensCount = 0; // Keep allocated token text buffers alive for reuse

        new_lineStart = new_lineEnd + 1;
        if (indexLine < local_lineEndPositionList_count) {
            new_lineEnd = local_lineEndPositionList_data[indexLine];
        } else {
            new_lineEnd = new_lineStart;
        }

        if (new_lineStart != new_lineEnd)
        {
            const int safeLineEnd = new_lineEnd < maxStyleLen ? new_lineEnd : maxStyleLen;

            int innerI = new_lineStart;
            int col = 0;

            // Fast-skip leading indentation AND everything left of firstVisibleCol
            while (innerI < safeLineEnd)
            {
                const uint8_t byte = local_bytes[innerI];

                if (byte == 0x20) {
                    col++;
                    innerI++;
                } else if (byte == 0x09) {
                    col += 4 - (col & 3);
                    innerI++;
                } else if (col < firstVisibleCol) {
                    col++;
                    innerI++;
                    while (innerI < safeLineEnd && (local_bytes[innerI] & 0xC0) == 0x80) {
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
                const uint8_t initialStyleId = local_styles[innerI];

                while (innerI < safeLineEnd && bufIdx < 2044 && col < lastVisibleCol)
                {
                    const uint8_t byte = local_bytes[innerI];

                    if (local_styles[innerI] != initialStyleId && byte != 0x20 && byte != 0x09) {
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
                        while (innerI < safeLineEnd && (local_bytes[innerI] & 0xC0) == 0x80) {
                            local_charBuffer[bufIdx++] = (char)local_bytes[innerI++];
                        }
                    }

                    col++;
                }

                while (bufIdx > 0 && local_charBuffer[bufIdx - 1] == ' ') {
                    bufIdx--;
                }

                if (bufIdx > 0) {
                    append_cached_token(
                        cachedLine,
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
• Whitespace-only lines: Notice that lines containing only spaces or tabs (new_lineStart != new_lineEnd) hit the if branch, skip all whitespace in the first while loop, and hit if (innerI >= safeLineEnd) continue;—leaving cachedLine->tokensCount == 0 just like an empty line. If your text insertion logic expects every line to have at least 1 token, add the same empty token fallback right after the inner while loops when cachedLine->tokensCount == 0:

            */
            char emptyBuf[1] = { '\0' };
            append_cached_token(
                cachedLine,
                emptyBuf,
                0,
                0,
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
    if (ui.focus.focusContext == FocusContextKind_Editor)
        return;
    
    ui.focus.focusContext = FocusContextKind_Editor;
    ui.focus.focusTarget = 0;
    mark_dirty(DirtyKind_Focus, (Rect){0, 0, fb.width, fb.height});
}

void editorRender_explicitlyFocused(void)
{
    draw_rect_outline(ui.layout.editor_area, 0x00D946EF, 2);
}

void editorLButtonDown(HWND hwnd, UINT msg)
{
    FINALIZE_EDIT_IF_PENDING();

    if (point_in_rect_aaa(ui.layout.editor_view))
    {
        if (editor.line_ends_count > 0)
        {
            int rel_y = (ui.mouse_y - ui.layout.editor_view.y) + editor.scroll_top;
            int clicked_line = clamp_int(rel_y / font_state.line_height, 0, editor.line_ends_count - 1);

            int rel_x = (ui.mouse_x - ui.layout.editor_view.x) + editor.scroll_left + (font_state.char_width / 2);
            int max_col = getLine_lastValidColumn(clicked_line);
            int clicked_col = clamp_int(rel_x / font_state.char_width, 0, max_col);

            editor.cursor_line   = clicked_line;
            editor.cursor_column = clicked_col;
            mark_dirty(DirtyKind_Cursor, ui.layout.editor_area);
            mark_dirty(DirtyKind_Status, ui.layout.status_bar);
        }
    }
    else if (point_in_rect_aaa(ui.layout.editor_vscroll))
    {
        if (vscrollbar_handle_mouse(DragKind_Editor_VerticalScroll, msg, ui.mouse_x, ui.mouse_y, ui.layout.editor_vscroll, ui.layout.ed_content_h, ui.layout.editor_view.h, &editor.scroll_top, DirtyKind_Editor, ui.layout.editor_area, hwnd))
        {
            scroll_determine_scrolled_into_view();
        }
        // Update editor.scroll_top & set ui.dirty_flags |= DirtyKind_Editor
    }
    else if (hscrollbar_handle_mouse(DragKind_Editor_HorizontalScroll, msg, ui.mouse_x, ui.mouse_y, ui.layout.editor_hscroll, ui.layout.ed_content_w, ui.layout.editor_view.w, &editor.scroll_left, DirtyKind_Editor, ui.layout.editor_area, hwnd))
    {

    }
}

void editorMouseMove(void)
{
    
}

LRESULT editorKeyDown(WPARAM wParam, bool ctrl)
{
    switch (wParam)
    {
        case VK_LEFT:
            if (editor.cursor_column > 0) {
                editor.cursor_column--;
                mark_dirty(DirtyKind_Cursor, ui.layout.editor_area);
            }
            else if (editor.cursor_line) {
                editor.cursor_line--;
                editor.cursor_column = getLine_lastValidColumn(editor.cursor_line);
                mark_dirty(DirtyKind_Cursor, ui.layout.editor_area);
            }
            break;
        case VK_RIGHT:
            if (editor.cursor_column < getLine_lastValidColumn(editor.cursor_line)) {
                editor.cursor_column++;
                mark_dirty(DirtyKind_Cursor, ui.layout.editor_area);
            }
            else if (editor.cursor_line < editor.line_ends_count - 1) {
                editor.cursor_line++;
                editor.cursor_column = 0;
                mark_dirty(DirtyKind_Cursor, ui.layout.editor_area);
            }
            break;
        case VK_UP:
            if (ctrl) {
                int next_scroll_top = max_int(0, editor.scroll_top - font_state.line_height);

                if (next_scroll_top != editor.scroll_top) {
                    editor.scroll_top = next_scroll_top;
                    mark_dirty(DirtyKind_Editor, ui.layout.editor_area);
                    decode_when_opening_file_callback();
                }
            }
            break;
        case VK_DOWN:
            if (ctrl) {
                int total_content_h = editor.line_ends_count * font_state.line_height;
                int max_scroll_top  = max_int(0, total_content_h - ui.layout.editor_view.h);
                int next_scroll_top = min_int(max_scroll_top, editor.scroll_top + font_state.line_height);

                if (next_scroll_top != editor.scroll_top) {
                    editor.scroll_top = next_scroll_top;
                    mark_dirty(DirtyKind_Editor, ui.layout.editor_area);
                    decode_when_opening_file_callback();
                }
            }
            // TODO: this
            break;
    }

    return 0;
}

LRESULT editorEventChar(WPARAM wParam) {
    char ch = (char)wParam;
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
        // TODO: this
    }
}

void editorRender(void) {
    // Clear ONLY the gutter and editor view (not the toolbar, explorer, or status bar)
    draw_rect(ui.layout.gutter, settings.appColors.gutterBackgroundColor);
    draw_rect((Rect){ui.layout.editor_view.x + ui.layout.gutter.w - 1, ui.layout.toolbar.h, 1, ui.layout.gutter.h}, 0x002B2B2B);
    draw_rect(ui.layout.editor_view, settings.appColors.editorBackgroundColor);

    // Render all visible lines & gutter numbers...
    render_scrollbars_editor(ui.layout.editor_view.x, ui.layout.toolbar.h, ui.layout.editor_view.h, ui.layout.editor_view);
    render_editor_and_status(ui.layout.editor_view, ui.layout.gutter.w, ui.layout.status_bar.h);
}

void editorLayout(void) {
    int gutter_w = get_gutter_width();
    ui.layout.gutter         = (Rect){ui.layout.editor_x, ui.layout.content_y, gutter_w, ui.layout.content_h - SCROLLBAR_SIZE};
    ui.layout.editor_view    = (Rect){ui.layout.editor_x + gutter_w, ui.layout.content_y, fb.width - (ui.layout.editor_x + gutter_w) - SCROLLBAR_SIZE, ui.layout.content_h - SCROLLBAR_SIZE};
    ui.layout.editor_vscroll = (Rect){fb.width - SCROLLBAR_SIZE, ui.layout.content_y, SCROLLBAR_SIZE, ui.layout.content_h - SCROLLBAR_SIZE};
    ui.layout.editor_hscroll = (Rect){ui.layout.editor_x, ui.layout.content_y + ui.layout.content_h - SCROLLBAR_SIZE, fb.width - ui.layout.editor_x - SCROLLBAR_SIZE, SCROLLBAR_SIZE};
    ui.layout.status_bar     = (Rect){0, fb.height - STATUS_HEIGHT, fb.width, STATUS_HEIGHT};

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
}
