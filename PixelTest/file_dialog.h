#pragma once
#include <windows.h>
#include <stdbool.h>

// Opens the native Windows folder picker.
// Writes the chosen UTF-8 path into `out_path` and returns true if selected.
bool open_folder_dialog(HWND owner, char *out_path, int out_len);
