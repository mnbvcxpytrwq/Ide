#include <windows.h>
#include <stdio.h>
#include "editor.h"

/*void open_file_dialog(HWND hwnd) {
    char file_path[MAX_PATH] = {0};

    OPENFILENAMEA ofn = {0};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner   = hwnd;
    ofn.lpstrFilter = "All Files (*.*)\0*.*\0Text Files (*.txt;*.c;*.js)\0*.txt;*.c;*.js\0";
    ofn.lpstrFile   = file_path;
    ofn.nMaxFile    = MAX_PATH;
    ofn.Flags       = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST;

    if (!GetOpenFileNameA(&ofn)) return;

    FILE* f = fopen(file_path, "rb");
    if (!f) return;

    fseek(f, 0, SEEK_END);
    long file_size = ftell(f);
    fseek(f, 0, SEEK_SET);

    char* raw = (char*)malloc(file_size + 1);
    fread(raw, 1, file_size, f);
    raw[file_size] = 0;
    fclose(f);

    free_all_lines();
    editor.cursor_line = 0;
    editor.cursor_column = 0;
    editor.scroll_top = 0;

    ensure_line_capacity(1);
    init_line(&editor.lines[0]);
    editor.line_ends_count = 1;

    for (long i = 0; i != file_size; i++) {
        char ch = raw[i];
        if (ch == '\r') continue;
        if (ch == '\n') {
            ensure_line_capacity(editor.line_ends_count + 1);
            init_line(&editor.lines[editor.line_ends_count]);
            editor.line_ends_count++;
        } else if (ch == '\t') {
            struct Line* cur = &editor.lines[editor.line_ends_count - 1];
            for (int s = 0; s != 4; s++) editor_insert(cur, cur->length, ' ');
        } else if (ch >= 32 && ch != 127) {
            struct Line* cur = &editor.lines[editor.line_ends_count - 1];
            editor_insert(cur, cur->length, ch);
        }
    }

    free(raw);
}*/
