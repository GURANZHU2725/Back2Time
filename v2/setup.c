#include <windows.h>
#include <commctrl.h>
#include <wincrypt.h>
#include <shlobj.h>
#include <stdbool.h>
#include <strsafe.h>
#include "login.h"
#include <compressapi.h>
#include "b2t-version.h"

static const wchar_t caption[] = L"Back2Time " BT_VERSION_W L"  ·  OBS 自动录屏";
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
static const void *legacy;
static DWORD legacy_size;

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

// Exact digests of the published 2.0.0, 2.1.0, 2.2.0, 2.3.0, 2.4.0, 2.5.0, 2.6.0 and 2.7.0 DLLs. Unknown builds are preserved.
static bool is_known_release(const BYTE *buf, DWORD bytes)
{
    const BYTE known[] = {0xE8,0x41,0x74,0x39,0x63,0x89,0x1E,0xE3,0xC5,0x7F,0x33,0xBB,0xBE,0x0C,0xED,0x20,0xF2,0xF0,0x6A,0x06,0xEC,0x98,0x1B,0xEE,0xB4,0x8E,0xD2,0x01,0x08,0xD8,0xE4,0x00};
    const BYTE previous[] = {0xCB,0xE0,0x2E,0xC0,0x00,0xEB,0x1F,0x36,0x7B,0x0E,0x78,0xA4,0xAB,0xB2,0x53,0xEE,0xD5,0xAD,0x3B,0x4B,0x2F,0xEE,0x53,0x99,0x2E,0x11,0xC7,0xD7,0x2D,0x2A,0xDF,0x06};
    const BYTE daylight[] = {0xCF,0xD7,0x2C,0x0C,0x46,0x83,0x45,0x0E,0x14,0x6C,0xA0,0x86,0x51,0x6F,0x26,0xCB,0x2A,0x2B,0xDD,0x95,0x1D,0xCD,0xF6,0x62,0xBB,0xEF,0x39,0xCF,0xD5,0x31,0xEC,0x21};
    const BYTE color[] = {0xDF,0xEE,0xDF,0xB1,0x0B,0x98,0xD5,0xD8,0xE3,0x0A,0x65,0xF6,0xD1,0x11,0xAD,0xC1,0xF5,0x6D,0x59,0xF5,0x63,0xC5,0x26,0xA7,0x83,0x08,0x6A,0x67,0x68,0x32,0xB3,0xBE};
    const BYTE folders[] = {0xC1,0x4A,0xCD,0xF3,0x7F,0x3C,0xD2,0x2D,0xE3,0x66,0x4F,0x47,0x95,0x66,0x7D,0x6C,0xB3,0xC9,0xD9,0x22,0x90,0x39,0xF5,0xAF,0x3F,0x36,0xCF,0x2C,0x63,0x62,0xBF,0x71};
    const BYTE badge[] = {0x75,0x05,0xCB,0x99,0xE4,0xC3,0x1B,0x37,0x93,0x8C,0xB8,0xCC,0x2B,0xEE,0x62,0x63,0x66,0x17,0xEC,0x68,0x29,0x0B,0x99,0x37,0x15,0x4D,0x68,0xB4,0x76,0x57,0x40,0x5C};
    const BYTE sizes[] = {0x6F,0xD1,0x52,0xB1,0x40,0x13,0x06,0xD0,0x06,0x46,0x53,0x6A,0x0B,0x4E,0xE6,0xEA,0xF1,0x74,0x21,0x1D,0xB7,0x6A,0xA1,0x17,0xB1,0x13,0xCD,0x58,0x27,0xD0,0x87,0xF4};
    const BYTE sounds[] = {0xD1,0x82,0xEA,0x80,0x77,0x39,0x6F,0x1A,0x44,0xE6,0x97,0x43,0xA2,0x59,0x99,0x36,0x1F,0xA8,0x6A,0xC5,0x63,0x6A,0x69,0x5B,0x41,0x31,0x36,0x56,0xE3,0xE1,0x05,0x0B};
    BYTE digest[32];
    DWORD len = sizeof(digest);
    return CryptHashCertificate2(L"SHA256", 0, NULL, buf, bytes, digest, &len)
        && len == sizeof(known) && ((bytes==345600 && !memcmp(known, digest, len))
                                    || (bytes==382464 && !memcmp(previous, digest, len))
                                    || (bytes==441856 && !memcmp(daylight, digest, len))
                                    || (bytes==677376 && !memcmp(color, digest, len))
                                    || (bytes==622080 && !memcmp(folders, digest, len))
                                    || (bytes==610304 && !memcmp(badge, digest, len))
                                    || (bytes==510464 && !memcmp(sizes, digest, len))
                                    || (bytes==498176 && !memcmp(sounds, digest, len)));
}

static DWORD compare_file(const wchar_t *path, const void *expected, DWORD bytes)
{
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL,
                              OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return GetLastError();
    LARGE_INTEGER len = {0};
    DWORD result = ERROR_FILE_EXISTS;
    if (GetFileSizeEx(file, &len) && len.QuadPart == bytes) {
        void *buf = HeapAlloc(GetProcessHeap(), 0, bytes);
        DWORD read = 0;
        if (buf && ReadFile(file, buf, bytes, &read, NULL) && read == bytes &&
            (expected ? !memcmp(expected, buf, bytes) : is_known_release(buf,bytes)))
            result = 0;
        if (buf)
            HeapFree(GetProcessHeap(), 0, buf);
    }
    CloseHandle(file);
    return result;
}
static bool upgradeable(const wchar_t *path)
{
    return !compare_file(path, legacy, legacy_size) || !compare_file(path, NULL, 345600) || !compare_file(path, NULL, 382464) || !compare_file(path,NULL,441856) || !compare_file(path,NULL,498176) || !compare_file(path,NULL,510464) || !compare_file(path,NULL,610304) || !compare_file(path,NULL,622080) || !compare_file(path,NULL,677376);
}
static DWORD verify(const wchar_t *path) { return compare_file(path, payload, size); }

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
    if (!error && !MoveFileW(temp, path)) {
        error = GetLastError();
        if ((error == ERROR_ALREADY_EXISTS || error == ERROR_FILE_EXISTS) &&
            upgradeable(path)) {
            if (MoveFileExW(temp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                error = 0;
            else
                error = GetLastError();
        }
    }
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
    if (!err) {
        const void *latest = payload;
        DWORD latest_size = size;
        payload = legacy;
        size = legacy_size;
        err = deploy(root, false);
        payload = latest;
        size = latest_size;
        if (!err) err = deploy(root, false);
        if (!err) err = verify(path);
        if (!err) err = deploy(root, true);
    }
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

static void *unpack(HINSTANCE instance,int id,DWORD *length)
{
    HRSRC res=FindResourceW(instance,MAKEINTRESOURCEW(id),RT_RCDATA);
    if(!res)return NULL;
    DWORD bytes=SizeofResource(instance,res);
    BYTE *data=(BYTE*)LockResource(LoadResource(instance,res));
    if(bytes<=sizeof(DWORD)||!data)return NULL;
    memcpy(length,data,sizeof(DWORD));
    if(*length<1024||*length>8*1024*1024)return NULL;
    DECOMPRESSOR_HANDLE dec=NULL;
    if(!CreateDecompressor(COMPRESS_ALGORITHM_LZMS,NULL,&dec))return NULL;
    BYTE *out=(BYTE*)HeapAlloc(GetProcessHeap(),0,*length);
    SIZE_T written=0;
    if(out&&(!Decompress(dec,data+4,bytes-4,out,*length,&written)||written!=*length||out[0]!='M'||out[1]!='Z')){
        HeapFree(GetProcessHeap(),0,out);out=NULL;
    }
    CloseDecompressor(dec);
    return out;
}

static int run_setup(HINSTANCE instance,PWSTR args)
{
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
    bool upgrade = err == ERROR_FILE_EXISTS && upgradeable(path);
    if (!installed && !upgrade && err != ERROR_FILE_NOT_FOUND && err != ERROR_PATH_NOT_FOUND)
        return failure(err);
    StringCchPrintfW(message, ARRAYSIZE(message), L"%ls\n\n%ls",
        installed ? L"请先退出 OBS。卸载会移除本用户的 Back2Time 启动快捷方式，保留配置、加密的密钥和录像。" :
        upgrade ? L"请先退出 OBS。旧版规则将保留，重新打开 OBS 后生效。" :
                  L"适用于 OBS Studio 32.0.2 · Windows x64。\n首次使用时，开机启动、录屏、回放和 AI 均关闭，无需单独安装 Qt。",
        path);
    TASKDIALOG_BUTTON button = {101, installed ? L"卸载 Back2Time" : upgrade ? L"升级到 Back2Time " BT_SERIES_W : L"安装 Back2Time\n安装后重新打开 OBS，在“工具”中添加应用。"};
    TASKDIALOGCONFIG dialog = {
        .cbSize = sizeof(dialog), .hInstance = instance, .pszMainIcon = MAKEINTRESOURCEW(103),
        .dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_USE_COMMAND_LINKS,
        .dwCommonButtons = TDCBF_CANCEL_BUTTON, .pszWindowTitle = caption,
        .pszMainInstruction = installed ? L"已安装 Back2Time " BT_SERIES_W : upgrade ? L"发现旧版 Back2Time" : L"为 OBS 添加自动录屏",
        .pszContent = message, .cButtons = 1, .pButtons = &button,
        .nDefaultButton = installed ? IDCANCEL : 101, .cxWidth = 325
    };
    int choice = IDCANCEL;
    if (FAILED(TaskDialogIndirect(&dialog, &choice, NULL, NULL)))
        return failure(ERROR_INVALID_WINDOW_HANDLE);
    if (choice != button.nButtonID)
        return 0;
    err = deploy(root, installed);
    if (err)
        return failure(err);
    if (installed && bt_login(NULL,NULL,0,BT_DISABLE)==BT_FAILED) {
        MessageBoxW(NULL,L"已卸载插件，无法检查启动项。请在 Windows 启动文件夹里确认 OBS Studio - Back2Time 快捷方式。",caption,MB_OK|MB_ICONWARNING);
        return 0;
    }
    MessageBoxW(NULL, installed ? L"已卸载 Back2Time。配置和录像已保留。" :
        L"安装完成！\n\n1. 重新打开 OBS，确认预览画面。\n2. 选择“工具 → Back2Time 自动录屏…”。\n3. 添加应用，打开右上角的自动录屏开关并保存。",
        caption, MB_OK | MB_ICONINFORMATION);
    return 0;
}
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE prev, PWSTR args, int show)
{
    (void)prev;(void)show;
    payload=unpack(instance,101,&size);
    legacy=unpack(instance,102,&legacy_size);
    int result=payload&&legacy?run_setup(instance,args):ERROR_RESOURCE_DATA_NOT_FOUND;
    if(payload)HeapFree(GetProcessHeap(),0,(LPVOID)payload);
    if(legacy)HeapFree(GetProcessHeap(),0,(LPVOID)legacy);
    return result;
}
