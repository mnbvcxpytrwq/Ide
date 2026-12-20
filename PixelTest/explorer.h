#pragma once
#include <windows.h>
#include <stdbool.h>
#include "ui.h"

typedef struct {
    char name[MAX_PATH];
    char full_path[MAX_PATH];
    bool is_dir;
    bool expanded;
    int depth;
} ExplorerEntry;

typedef struct {
    char root_path[MAX_PATH];
    ExplorerEntry *entries;
    int count;
    int capacity;
    int selected_index;
    int hovered_index;
    int scroll_top;
} ExplorerState;

extern ExplorerState explorer;

void explorer_open_folder(const char *folder_path);
void explorer_render(Rect area);
void explorer_received_click(void);
void dirty_so_draw_explorer(void);
void setExplorerAsFocusContext(void);
void renderExplorerFocused(void);
void explorerLButtonDown(UINT msg);

void explorerMouseMove();

void explorerRender(void);
void explorerLayout(void);
