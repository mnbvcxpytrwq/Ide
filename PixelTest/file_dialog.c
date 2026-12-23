// file_dialog.c

#define _WIN32_WINNT 0x0601
#define INITGUID
#define COBJMACROS
#include <windows.h>
#include <shobjidl.h>
#include <stdbool.h>
#include "file_dialog.h"

bool open_folder_dialog(HWND owner, char *out_path, int out_len) {
    if (!out_path || out_len <= 0) return false;
    out_path[0] = '\0';

    bool success = false;
    HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    bool com_inited = SUCCEEDED(hr);

    IFileOpenDialog *pfd = NULL;
    hr = CoCreateInstance(&CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER,
                          &IID_IFileOpenDialog, (void **)&pfd);

    if (SUCCEEDED(hr) && pfd) {
        DWORD options = 0;
        IFileOpenDialog_GetOptions(pfd, &options);
        IFileOpenDialog_SetOptions(pfd, options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
        IFileOpenDialog_SetTitle(pfd, L"Open Folder or Workspace");

        if (SUCCEEDED(IFileOpenDialog_Show(pfd, owner))) {
            IShellItem *psi = NULL;
            if (SUCCEEDED(IFileOpenDialog_GetResult(pfd, &psi)) && psi) {
                PWSTR pszPath = NULL;
                if (SUCCEEDED(IShellItem_GetDisplayName(psi, SIGDN_FILESYSPATH, &pszPath)) && pszPath) {
                    int written = WideCharToMultiByte(CP_UTF8, 0, pszPath, -1, out_path, out_len, NULL, NULL);
                    success = (written > 0);
                    CoTaskMemFree(pszPath);
                }
                IShellItem_Release(psi);
            }
        }
        IFileOpenDialog_Release(pfd);
    }

    if (com_inited)
        CoUninitialize();

    return success;
}
