#include <string.h>
#include <stdio.h>
#include "explorer.h"
#include "fonts.h"
#include "util.h"
#include "editor.h"
#include "frameBuffer.h"

ExplorerState explorer = {
    .selected_index = -1,
    .hovered_index = -1
};

static int compare_entries(const void *a, const void *b)
{
    const ExplorerEntry *ea = (const ExplorerEntry *)a;
    const ExplorerEntry *eb = (const ExplorerEntry *)b;

    // Folders first, then alphabetical (case-insensitive)
    if (ea->is_dir != eb->is_dir)
        return ea->is_dir ? -1 : 1;
    return _stricmp(ea->name, eb->name);
}

// Scans `dir_path` into a temporary sorted array of ExplorerEntry items
static int explorer_scan_dir(const char *dir_path, int depth, ExplorerEntry **out_items)
{
    *out_items = NULL;
    int count = 0;
    int capacity = 0;

    char search_pattern[MAX_PATH];
    snprintf(search_pattern, sizeof(search_pattern), "%s\\*", dir_path);

    WCHAR wide_pattern[MAX_PATH];
    MultiByteToWideChar(CP_UTF8, 0, search_pattern, -1, wide_pattern, MAX_PATH);

    WIN32_FIND_DATAW ffd;
    HANDLE hFind = FindFirstFileW(wide_pattern, &ffd);
    if (hFind == INVALID_HANDLE_VALUE)
        return 0;

    do
    {
        if (wcscmp(ffd.cFileName, L".") == 0 || wcscmp(ffd.cFileName, L"..") == 0)
            continue;

        if (count >= capacity)
        {
            int new_cap = (capacity == 0) ? 32 : capacity * 2;
            ExplorerEntry *tmp = (ExplorerEntry *)realloc(*out_items, new_cap * sizeof(ExplorerEntry));
            if (!tmp) break;
            *out_items = tmp;
            capacity = new_cap;
        }

        ExplorerEntry *e = &(*out_items)[count++];
        WideCharToMultiByte(CP_UTF8, 0, ffd.cFileName, -1, e->name, MAX_PATH, NULL, NULL);
        snprintf(e->full_path, sizeof(e->full_path), "%s\\%s", dir_path, e->name);
        e->is_dir = (ffd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        e->expanded = false;
        e->depth = depth;

    } while (FindNextFileW(hFind, &ffd));

    FindClose(hFind);

    if (count > 1)
        qsort(*out_items, count, sizeof(ExplorerEntry), compare_entries);

    return count;
}

static void explorer_expand_dir(int index)
{
    ExplorerEntry *dir = &explorer.entries[index];
    if (!dir->is_dir || dir->expanded)
        return;

    ExplorerEntry *children = NULL;
    int child_count = explorer_scan_dir(dir->full_path, dir->depth + 1, &children);
    dir->expanded = true;

    if (child_count == 0)
        return;

    // Ensure enough capacity in explorer.entries
    int required = explorer.count + child_count;
    if (required > explorer.capacity)
    {
        int new_cap = max_int(explorer.capacity * 2, required);
        ExplorerEntry *new_arr = (ExplorerEntry *)realloc(explorer.entries, new_cap * sizeof(ExplorerEntry));
        if (!new_arr)
        {
            free(children);
            return;
        }
        explorer.entries = new_arr;
        explorer.capacity = new_cap;
    }

    // Shift existing entries after `index` to the right to make room
    int tail_count = explorer.count - (index + 1);
    if (tail_count > 0)
    {
        memmove(&explorer.entries[index + 1 + child_count],
                &explorer.entries[index + 1],
                tail_count * sizeof(ExplorerEntry));
    }

    // Copy sorted children into the gap
    memcpy(&explorer.entries[index + 1], children, child_count * sizeof(ExplorerEntry));
    explorer.count += child_count;
    ui.layout.explorer.contentHeight = explorer.count * font_state.line_height;
    free(children);
}

// Helper to map a mouse Y coordinate to an explorer row index (-1 if none)
static int explorer_hit_test_row(int mx, int my)
{
    if (!ui.showExplorer || explorer.root_path[0] == '\0')
        return -1;

    int header_h = font_state.line_height + 4;
    Rect list_area = {
        ui.layout.explorer.listRect.x,
        ui.layout.explorer.listRect.y + header_h,
        ui.layout.explorer.listRect.w,
        ui.layout.explorer.listRect.h - header_h
    };

    if (!point_in_rect(mx, my, list_area))
        return -1;

    int row = ((my - list_area.y) + explorer.scroll_top) / font_state.line_height;
    return (row >= 0 && row < explorer.count) ? row : -1;
}

static void explorer_collapse_dir(int index)
{
    ExplorerEntry *dir = &explorer.entries[index];
    if (!dir->is_dir || !dir->expanded)
        return;

    int parent_depth = dir->depth;
    int remove_end = index + 1;

    // Find all contiguous descendants (including nested open subfolders)
    while (remove_end < explorer.count && explorer.entries[remove_end].depth > parent_depth)
    {
        remove_end++;
    }

    int remove_count = remove_end - (index + 1);
    if (remove_count > 0)
    {
        int tail_count = explorer.count - remove_end;
        if (tail_count > 0)
        {
            memmove(&explorer.entries[index + 1],
                    &explorer.entries[remove_end],
                    tail_count * sizeof(ExplorerEntry));
        }
        explorer.count -= remove_count;
        ui.layout.explorer.contentHeight = explorer.count * font_state.line_height;
    }

    explorer.entries[index].expanded = false;

    // Clamp scroll_top so collapsing a large folder doesn't leave us scrolled past the end
    int viewport_h = frameBuffer.height - 70; // Toolbar (34) + status bar (24) + scrollbar (12)
    int list_h     = viewport_h - (font_state.line_height + 4); // Subtract "+Folder" header
    int max_scroll = (explorer.count * font_state.line_height) - list_h + font_state.line_height;

    if (max_scroll < 0)
        max_scroll = 0;
    if (explorer.scroll_top > max_scroll)
        explorer.scroll_top = max_scroll;
}

static void explorer_clear(void)
{
    free(explorer.entries);
    explorer.entries = NULL;
    explorer.count = 0;
    explorer.capacity = 0;
    explorer.selected_index = -1;
    explorer.scroll_top = 0;

    ui.layout.explorer.contentHeight = explorer.count * font_state.line_height;
}

static void explorer_add_entry(const char *name, const char *full_path, bool is_dir, int depth)
{
    if (explorer.count >= explorer.capacity)
    {
        int new_cap = (explorer.capacity == 0) ? 64 : explorer.capacity * 2;
        ExplorerEntry *new_arr = (ExplorerEntry *)realloc(explorer.entries, new_cap * sizeof(ExplorerEntry));
        if (!new_arr) return;
        explorer.entries = new_arr;
        explorer.capacity = new_cap;
    }

    ExplorerEntry *e = &explorer.entries[explorer.count++];
    snprintf(e->name, sizeof(e->name), "%s", name);
    snprintf(e->full_path, sizeof(e->full_path), "%s", full_path);
    e->is_dir = is_dir;
    e->expanded = false;
    e->depth = depth;

    ui.layout.explorer.contentHeight = explorer.count * font_state.line_height;
}

void explorer_open_folder(const char *folder_path)
{
    explorer_clear();
    snprintf(explorer.root_path, sizeof(explorer.root_path), "%s", folder_path);

    ExplorerEntry *root_items = NULL;
    int count = explorer_scan_dir(folder_path, 0, &root_items);
    if (count > 0)
    {
        explorer.entries = root_items;
        explorer.count = count;
        explorer.capacity = count;
    }

    ui.layout.explorer.contentHeight = explorer.count * font_state.line_height;
}

void explorer_render(Rect area)
{
    // Always clear the explorer panel background (including before a folder is opened,
    // and when collapsing folders reduces explorer.count)
    Rect full_panel = { area.x, area.y, ui.explorerWidth, area.h };
    draw_rect(full_panel, 0x001E1E1E);
    draw_rect((Rect){ full_panel.x + full_panel.w - 1, full_panel.y, 1, full_panel.h }, 0x002B2B2B);

    // Don't draw the +Editor header or file listRect until a folder is chosen
    if (explorer.root_path[0] == '\0')
        return;

    int row_h = font_state.line_height;

    const char *folder_name = strrchr(explorer.root_path, '\\');
    if (!folder_name)
        folder_name = strrchr(explorer.root_path, '/');
    folder_name = (folder_name && *(folder_name + 1) != '\0') ? (folder_name + 1) : explorer.root_path;

    char header_label[MAX_PATH + 2];
    snprintf(header_label, sizeof(header_label), "+%s", folder_name);

    // 1. Top header bar
    Rect header = { area.x, area.y, area.w, row_h + 4 };
    draw_rect(header, 0x00252526);
    draw_text_clipped(area.x + 6, area.y + 2, header_label, 0x004FC1FF, header);

    // 2. File & folder rows below the header
    Rect list_area = { area.x, area.y + header.h, area.w, area.h - header.h };
    if (list_area.h <= 0)
        return;

    int first_row = max_int(0, explorer.scroll_top / row_h);

    for (int i = first_row; i < explorer.count; i++)
    {
        int y = list_area.y + (i * row_h) - explorer.scroll_top;
        if (y >= list_area.y + list_area.h)
            break;

        Rect row_rect = { list_area.x, y, list_area.w, row_h };

        if (i == explorer.selected_index)
            draw_rect_clipped(row_rect, 0x0037373D, list_area);
        else if (i == explorer.hovered_index)
            draw_rect_clipped(row_rect, 0x002A2D2E, list_area);

        const char *prefix = "  ";
        if (explorer.entries[i].is_dir)
            prefix = explorer.entries[i].expanded ? "v " : "> ";

        char label[MAX_PATH + 8];
        int indent = explorer.entries[i].depth * 14;
        snprintf(label, sizeof(label), "%s%s", prefix, explorer.entries[i].name);

        uint32_t text_color = explorer.entries[i].is_dir ? 0x00E0E0E0 : 0x00CCCCCC;
        draw_text_clipped(list_area.x + 6 + indent, y, label, text_color, list_area);
    }
}

void explorer_received_click(void)
{
    int row = explorer_hit_test_row(ui.mouseX, ui.mouseY);
    if (row >= 0)
    {
        explorer.selected_index = row;
        if (explorer.entries[row].is_dir)
        {
            if (explorer.entries[row].expanded)
                explorer_collapse_dir(row);
            else
                explorer_expand_dir(row);
            mark_dirty(DirtyKind_Explorer, ui.layout.explorer.area);
        }
        else
        {
            editor_load_file(explorer.entries[row].full_path);
            mark_dirty(DirtyKind_Explorer, ui.layout.explorer.area);
            mark_dirty(DirtyKind_Editor, ui.layout.editor.area);
            mark_dirty(DirtyKind_Status, ui.layout.footer.area);
        }
    }
}

void setExplorerAsFocusContext(void)
{
    if (ui.focus.focusContextKind == FocusContextKind_Explorer)
        return;
    
    ui.focus.focusContextKind = FocusContextKind_Explorer;
    ui.focus.focusTarget = 0;
    mark_dirty(DirtyKind_Focus, ui.layout.app_area);
}

void explorerRender_explicitlyFocused(void)
{
    draw_rect_outline(ui.layout.explorer.area, 0x00D946EF, 2);
}

void explorerLButtonDown(UINT msg)
{
    if (point_in_rect_aaa(ui.layout.explorer.listRect))
    {
        explorer_received_click();
    }
    else if (ui.showExplorer)
    {
        vscrollbar_handle_mouse(DragKind_Explorer_VerticalScroll, msg, ui.mouseX, ui.mouseY, ui.layout.explorer.verticalScroll, ui.layout.explorer.contentHeight, ui.layout.explorer.listHeight, &explorer.scroll_top, DirtyKind_Explorer, ui.layout.explorer.area, NULL /*hwnd*/);
    }
}

void explorerMouseMove()
{

}

LRESULT explorerMouseWheel(WPARAM wParam)
{
    int wheel_delta = GET_WHEEL_DELTA_WPARAM(wParam);
    int scroll_step = (wheel_delta / WHEEL_DELTA) * (font_state.line_height * 3);
    int viewport_h  = frameBuffer.height - 70; // Subtract header (34) + status bar (24) + bottom scrollbar (12)

    explorer.scroll_top -= scroll_step;

    int explorer_list_h = viewport_h - (font_state.line_height + 4); // Subtract "+Folder" header
    int max_scroll = (explorer.count * font_state.line_height) - explorer_list_h + font_state.line_height;
    if (max_scroll < 0) max_scroll = 0;
    if (explorer.scroll_top < 0) explorer.scroll_top = 0;
    if (explorer.scroll_top > max_scroll) explorer.scroll_top = max_scroll;

    mark_dirty(DirtyKind_Explorer, ui.layout.explorer.area);

    return 0;
}

void explorerRender(void) {
    explorer_render(ui.layout.explorer.listRect);
    ui_vscrollbar(1, ui.layout.explorer.verticalScroll, ui.layout.explorer.contentHeight, ui.layout.explorer.listHeight, explorer.scroll_top);
}

void explorerLayout(void) {
    if (ui.showExplorer) {
        ui.layout.explorer.listRect = (Rect){0, ui.layout.app_content_y, ui.explorerWidth - SCROLLBAR_SIZE, ui.layout.app_content_h};
        ui.layout.explorer.verticalScroll = (Rect){ui.explorerWidth - SCROLLBAR_SIZE, ui.layout.app_content_y, SCROLLBAR_SIZE, ui.layout.app_content_h - SCROLLBAR_SIZE};
        ui.layout.editor.x = ui.explorerWidth;
    }
    else {
        ui.layout.explorer.listRect = (Rect){0};
        ui.layout.explorer.verticalScroll = (Rect){0};
        ui.layout.editor.x = 0;
    }

    ui.layout.explorer.area = (Rect){
        0,
        ui.layout.explorer.listRect.y,
        ui.explorerWidth,
        ui.layout.explorer.listRect.h};

    ui.layout.explorer.listHeight = ui.layout.explorer.verticalScroll.h - (font_state.line_height + 4);
    ui.layout.explorer.contentHeight = explorer.count * font_state.line_height;
}
