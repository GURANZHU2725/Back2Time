#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <stdbool.h>
#include <strsafe.h>

static const wchar_t caption[] = L"Back2Time 1.0.0  ·  OBS 自动录屏";
static const wchar_t *folders[] = {
    L"obs-studio", L"obs-studio\\plugins",
    L"obs-studio\\plugins\\back2time",
    L"obs-studio\\plugins\\back2time\\bin",
    L"obs-studio\\plugins\\back2time\\bin\\64bit",
    L"obs-studio\\plugins\\back2time\\data",
    L"obs-studio\\plugins\\back2time\\data\\locale"
};
static const wchar_t file_name[] = L"obs-studio\\plugins\\back2time\\bin\\64bit\\back2time.dll";
static const void *payload;
static DWORD size;

static bool join(wchar_t *out, const wchar_t *root, const wchar_t *suffix)
{
    return SUCCEEDED(StringCchPrintfW(out, MAX_PATH, L"%ls\\%ls", root, suffix));
}

// Do not follow directory junctions or silently replace a different binary.
static DWORD directories(const wchar_t *root, bool create)
{
    wchar_t path[MAX_PATH];
    for (unsigned i = 0; i < ARRAYSIZE(folders); i++) {
        if (!join(path, root, folders[i]))
            return ERROR_FILENAME_EXCED_RANGE;
        DWORD attrs = GetFileAttributesW(path);
        if (attrs == INVALID_FILE_ATTRIBUTES) {
            DWORD err = GetLastError();
            if (err != ERROR_FILE_NOT_FOUND && err != ERROR_PATH_NOT_FOUND)
                return err;
            if (!create)
                continue;
            if (!CreateDirectoryW(path, NULL))
                return GetLastError();
        } else if (!(attrs & FILE_ATTRIBUTE_DIRECTORY) || (attrs & FILE_ATTRIBUTE_REPARSE_POINT)) {
            return ERROR_INVALID_NAME;
        }
    }
    return 0;
}

static DWORD verify(const wchar_t *path)
{
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL,
                              OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return GetLastError();
    LARGE_INTEGER len = {0};
    DWORD result = ERROR_FILE_EXISTS;
    if (GetFileSizeEx(file, &len) && len.QuadPart == size) {
        void *buf = HeapAlloc(GetProcessHeap(), 0, size);
        DWORD read = 0;
        if (buf && ReadFile(file, buf, size, &read, NULL) && read == size &&
            !memcmp(payload, buf, size))
            result = 0;
        if (buf)
            HeapFree(GetProcessHeap(), 0, buf);
    }
    CloseHandle(file);
    return result;
}

static DWORD deploy(const wchar_t *root, bool remove)
{
    wchar_t path[MAX_PATH], temp[MAX_PATH];
    if (!join(path, root, file_name) ||
        FAILED(StringCchPrintfW(temp, MAX_PATH, L"%ls.%lu.tmp", path, GetCurrentProcessId())))
        return ERROR_FILENAME_EXCED_RANGE;
    DWORD error = directories(root, !remove);
    if (error)
        return error;
    if (remove) {
        error = verify(path);
        if (error)
            return error;
        if (!DeleteFileW(path))
            return GetLastError();
        // Remove only empty Back2Time subfolders. Keep all user settings.
        for (int i = (int)ARRAYSIZE(folders) - 1; i >= 2; i--)
            if (join(path, root, folders[i]))
                RemoveDirectoryW(path);
        return 0;
    }

    HANDLE tmp = CreateFileW(temp, GENERIC_WRITE, 0, NULL, CREATE_NEW,
                             FILE_ATTRIBUTE_NORMAL, NULL);
    if (tmp == INVALID_HANDLE_VALUE)
        return GetLastError();
    DWORD written = 0;
    if (!WriteFile(tmp, payload, size, &written, NULL) || written != size)
        error = ERROR_WRITE_FAULT;
    CloseHandle(tmp);
    if (!error && !MoveFileW(temp, path))
        error = GetLastError();
    if (error) {
        DeleteFileW(temp);
        return error;
    }
    return verify(path);
}

// For CI and portable inspection, these modes use only the working directory.
static DWORD test_package(bool extract)
{
    wchar_t cwd[MAX_PATH], root[MAX_PATH], path[MAX_PATH];
    DWORD len = GetCurrentDirectoryW(MAX_PATH, cwd);
    if (!len || len >= MAX_PATH)
        return ERROR_INVALID_NAME;
    if (extract)
        return deploy(cwd, false);
    if (FAILED(StringCchPrintfW(root, MAX_PATH, L"%ls\\check-%lu", cwd, GetCurrentProcessId())) ||
        !join(path, root, file_name))
        return ERROR_FILENAME_EXCED_RANGE;
    if (!CreateDirectoryW(root, NULL))
        return GetLastError();
    DWORD err = deploy(root, false);
    if (!err && !deploy(root, false))
        err = ERROR_ALREADY_EXISTS; // a second install must not overwrite
    if (!err)
        err = deploy(root, true);
    if (!err && GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES)
        err = ERROR_CANNOT_MAKE;
    for (int i = 1; i >= 0; i--)
        if (join(path, root, folders[i]))
            RemoveDirectoryW(path);
    if (!RemoveDirectoryW(root) && !err)
        err = GetLastError();
    return err;
}

static int failure(DWORD code)
{
    const wchar_t *hint = L"请关闭 OBS 后重试，并检查目标文件夹是否可写。";
    if (code == ERROR_ACCESS_DENIED)
        hint = L"请先退出 OBS。如果没有写入权限，可右键安装包并选择“以管理员身份运行”。";
    else if (code == ERROR_FILE_EXISTS || code == ERROR_ALREADY_EXISTS)
        hint = L"目标目录已有不同的插件文件。为保护原文件，安装程序没有替换它。";
    else if (code == ERROR_INVALID_NAME)
        hint = L"安装目录无效或含重定向链接，请检查目录。";
    wchar_t message[360];
    StringCchPrintfW(message, ARRAYSIZE(message), L"操作未完成（Windows 错误 %lu）。\n\n%ls", code, hint);
    MessageBoxW(NULL, message, caption, MB_ICONERROR);
    return 1;
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE prev, PWSTR args, int show)
{
    (void)prev;
    (void)show;
    HRSRC res = FindResourceW(instance, MAKEINTRESOURCEW(101), RT_RCDATA);
    if (!res || !(size = SizeofResource(instance, res)) ||
        !(payload = LockResource(LoadResource(instance, res))))
        return ERROR_RESOURCE_DATA_NOT_FOUND;
    if (!wcscmp(args, L"--extract") || !wcscmp(args, L"--self-test"))
        return (int)test_package(!wcscmp(args, L"--extract"));
    if (*args)
        return ERROR_INVALID_PARAMETER;

    wchar_t root[MAX_PATH], path[MAX_PATH], message[600];
    if (FAILED(SHGetFolderPathW(NULL, CSIDL_COMMON_APPDATA, NULL, SHGFP_TYPE_CURRENT, root)) ||
        !join(path, root, file_name))
        return failure(ERROR_PATH_NOT_FOUND);
    DWORD err = directories(root, false);
    if (err)
        return failure(err);
    err = verify(path);
    bool installed = err == 0;
    if (!installed && err != ERROR_FILE_NOT_FOUND && err != ERROR_PATH_NOT_FOUND)
        return failure(err);
    StringCchPrintfW(message, ARRAYSIZE(message), L"%ls\n\n%ls",
        installed ? L"仅移除下方插件文件，保留设置和录像。请先退出 OBS。" :
                    L"适用于 OBS Studio 32.0.2 · Windows x64。首次安装默认关闭自动录屏。请先退出 OBS。",
        path);
    TASKDIALOG_BUTTON button = {101, installed ? L"卸载 Back2Time" : L"安装 Back2Time"};
    TASKDIALOGCONFIG dialog = {
        .cbSize = sizeof(dialog), .dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_USE_COMMAND_LINKS,
        .dwCommonButtons = TDCBF_CANCEL_BUTTON, .pszWindowTitle = caption,
        .pszMainInstruction = installed ? L"已安装 Back2Time" : L"为本机的 OBS 添加自动录屏功能",
        .pszContent = message, .cButtons = 1, .pButtons = &button,
        .nDefaultButton = IDCANCEL, .cxWidth = 298
    };
    int choice = IDCANCEL;
    if (FAILED(TaskDialogIndirect(&dialog, &choice, NULL, NULL)))
        return failure(ERROR_INVALID_WINDOW_HANDLE);
    if (choice != button.nButtonID)
        return 0;
    err = deploy(root, installed);
    if (err)
        return failure(err);
    MessageBoxW(NULL, installed ? L"已卸载 Back2Time。配置和录像已保留。" :
        L"安装完成。重新打开 OBS，选择“工具 → Back2Time 自动录屏…”，设置目标并启用。",
        caption, MB_OK | MB_ICONINFORMATION);
    return 0;
}
