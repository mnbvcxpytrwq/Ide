// file_dialog.c









#define _WIN32_WINNT 0x0601
#define INITGUID
#define COBJMACROS
#include <windows.h>
#include <shobjidl.h>
#include <stdbool.h>


#include "file_dialog.h"

bool open_folder_dialog(HWND owner, char *out_path, int out_len)
{
    if (!out_path || out_len <= 0) return false;
    out_path[0] = '\0';

    bool success = false;
    HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    bool com_inited = SUCCEEDED(hr);

    IFileOpenDialog *pfd = NULL;
    hr = CoCreateInstance(&CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER,
                          &IID_IFileOpenDialog, (void **)&pfd);

    if (SUCCEEDED(hr) && pfd)
    {
        DWORD options = 0;
        IFileOpenDialog_GetOptions(pfd, &options);
        IFileOpenDialog_SetOptions(pfd, options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
        IFileOpenDialog_SetTitle(pfd, L"Open Folder or Workspace");

        if (SUCCEEDED(IFileOpenDialog_Show(pfd, owner)))
        {
            IShellItem *psi = NULL;
            if (SUCCEEDED(IFileOpenDialog_GetResult(pfd, &psi)) && psi)
            {
                PWSTR pszPath = NULL;
                if (SUCCEEDED(IShellItem_GetDisplayName(psi, SIGDN_FILESYSPATH, &pszPath)) && pszPath)
                {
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


/*bool open_folder_dialog(HWND owner, wchar_t *out_path, DWORD out_len)
{
    bool success = false;
    HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    bool com_inited = SUCCEEDED(hr);

    IFileOpenDialog *pfd = NULL;
    hr = CoCreateInstance(&CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER,
                          &IID_IFileOpenDialog, (void **)&pfd);

    if (SUCCEEDED(hr) && pfd)
    {
        DWORD options = 0;
        IFileOpenDialog_GetOptions(pfd, &options);
        IFileOpenDialog_SetOptions(pfd, options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
        IFileOpenDialog_SetTitle(pfd, L"Open Folder or Workspace");

        if (SUCCEEDED(IFileOpenDialog_Show(pfd, owner)))
        {
            IShellItem *psi = NULL;
            if (SUCCEEDED(IFileOpenDialog_GetResult(pfd, &psi)) && psi)
            {
                PWSTR pszPath = NULL;
                if (SUCCEEDED(IShellItem_GetDisplayName(psi, SIGDN_FILESYSPATH, &pszPath)) && pszPath)
                {
                    wcsncpy(out_path, pszPath, out_len - 1);
                    out_path[out_len - 1] = L'\0';
                    CoTaskMemFree(pszPath);
                    success = true;
                }
                IShellItem_Release(psi);
            }
        }
        IFileOpenDialog_Release(pfd);
    }

    if (com_inited)
        CoUninitialize();

    return success;
}*/







//#include <shlobj.h>

/*bool open_folder_dialog(HWND owner, char *out_path, int out_size)
{
    bool success = false;
    HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    bool com_initialized = SUCCEEDED(hr);

    BROWSEINFOW bi = {0};
    bi.hwndOwner = owner;
    bi.lpszTitle = L"Open Folder or Workspace";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE | BIF_NONEWFOLDERBUTTON;

    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
    if (pidl != NULL)
    {
        WCHAR wide_path[MAX_PATH];
        if (SHGetPathFromIDListW(pidl, wide_path))
        {
            WideCharToMultiByte(CP_UTF8, 0, wide_path, -1, out_path, out_size, NULL, NULL);
            success = true;
        }
        CoTaskMemFree(pidl);
    }

    if (com_initialized)
        CoUninitialize();

    return success;
}*/
