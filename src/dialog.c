#include "dialog.h"
#include "resource.h"
#include <commctrl.h>
#include <stdio.h>
#include <stdlib.h>
#include <wctype.h>

static HWND dialog;
static apply_settings apply;
static const wchar_t initial[] = L"检查只验证条件，不会启动录制。";

static bool checked(HWND hwnd, int id)
{
    return IsDlgButtonChecked(hwnd, id) == BST_CHECKED;
}

static void read_field(HWND hwnd, int id, wchar_t *out, int size)
{
    int len = GetDlgItemTextW(hwnd, id, out, size);
    while (len && iswspace(out[len - 1]))
        out[--len] = 0;
    size_t start = 0;
    while (iswspace(out[start]))
        start++;
    if (start)
        memmove(out, out + start, (len - start + 1) * sizeof(*out));
}

static struct settings read_form(HWND hwnd)
{
    struct settings v = {0};
    read_field(hwnd, IDC_EXE, v.target.exe, MAX_PATH);
    read_field(hwnd, IDC_TITLE, v.target.title, TITLE_CAP);
    v.target.foreground = checked(hwnd, IDC_FOREGROUND);
    v.enabled = checked(hwnd, IDC_ENABLE);
    v.auto_stop = checked(hwnd, IDC_AUTOSTOP);
    v.seconds = GetDlgItemInt(hwnd, IDC_SECONDS, NULL, FALSE);
    if (!v.auto_stop && (v.seconds < 1 || v.seconds > 3600))
        v.seconds = 10;
    return v;
}

static void add_window(void *ctx, const wchar_t *name, const wchar_t *title)
{
    HWND combo = ctx;
    wchar_t label[MAX_PATH + TITLE_CAP + 8];
    swprintf(label, ARRAYSIZE(label), L"[%ls]  %.*ls", *name ? name : L"?", TITLE_CAP - 1, title);
    LRESULT i = SendMessageW(combo, CB_ADDSTRING, 0, (LPARAM)label);
    if (i < 0)
        return;
    struct target *entry = calloc(1, sizeof(*entry));
    if (entry) {
        lstrcpynW(entry->exe, name, MAX_PATH);
        lstrcpynW(entry->title, title, TITLE_CAP);
        SendMessageW(combo, CB_SETITEMDATA, i, (LPARAM)entry);
    }
}

static void clear_picker(HWND combo)
{
    LRESULT count = SendMessageW(combo, CB_GETCOUNT, 0, 0);
    for (LRESULT i = 1; i < count; i++) {
        LRESULT item = SendMessageW(combo, CB_GETITEMDATA, i, 0);
        if (item != CB_ERR)
            free((void *)item);
    }
    SendMessageW(combo, CB_RESETCONTENT, 0, 0);
}

static void refresh(HWND hwnd)
{
    HWND combo = GetDlgItem(hwnd, IDC_PICK);
    clear_picker(combo);
    SendMessageW(combo, CB_ADDSTRING, 0, (LPARAM)L"从打开的窗口填入进程名和标题…");
    list_windows(add_window, combo);
    SendMessageW(combo, CB_SETCURSEL, 0, 0);
}

static void select_window(HWND hwnd)
{
    HWND combo = GetDlgItem(hwnd, IDC_PICK);
    LRESULT index = SendMessageW(combo, CB_GETCURSEL, 0, 0);
    if (index <= 0)
        return;
    LRESULT data = SendMessageW(combo, CB_GETITEMDATA, index, 0);
    if (!data || data == CB_ERR)
        return;
    const struct target *item = (const struct target *)data;
    SetDlgItemTextW(hwnd, IDC_EXE, item->exe);
    SetDlgItemTextW(hwnd, IDC_TITLE, item->title);
    SendMessageW(combo, CB_SETCURSEL, 0, 0);
    SetDlgItemTextW(hwnd, IDC_RESULT, L"只想按应用触发时，清空标题即可。");
}

static void update_note(HWND hwnd)
{
    bool automatic = checked(hwnd, IDC_AUTOSTOP);
    EnableWindow(GetDlgItem(hwnd, IDC_SECONDS), automatic);
    const wchar_t *note = L"关闭此选项时，请在 OBS 里手动停止录制。";
    if (automatic)
        note = checked(hwnd, IDC_FOREGROUND) ?
            L"切换到其他窗口也会开始停录倒计时。" :
            L"倒计时结束前再次匹配，录制将继续。";
    SetDlgItemTextW(hwnd, IDC_NOTE, note);
}

static void initialize(HWND hwnd, const struct settings *cfg)
{
    SendDlgItemMessageW(hwnd, IDC_EXE, EM_SETLIMITTEXT, MAX_PATH - 1, 0);
    SendDlgItemMessageW(hwnd, IDC_TITLE, EM_SETLIMITTEXT, TITLE_CAP - 1, 0);
    SendDlgItemMessageW(hwnd, IDC_SECONDS, EM_SETLIMITTEXT, 4, 0);
    SendDlgItemMessageW(hwnd, IDC_EXE, EM_SETCUEBANNER, TRUE, (LPARAM)L"例如 notepad.exe");
    SendDlgItemMessageW(hwnd, IDC_TITLE, EM_SETCUEBANNER, TRUE, (LPARAM)L"例如 记事本");
    CheckDlgButton(hwnd, IDC_ENABLE, cfg->enabled);
    CheckDlgButton(hwnd, IDC_FOREGROUND, cfg->target.foreground);
    CheckDlgButton(hwnd, IDC_AUTOSTOP, cfg->auto_stop);
    SetDlgItemTextW(hwnd, IDC_EXE, cfg->target.exe);
    SetDlgItemTextW(hwnd, IDC_TITLE, cfg->target.title);
    SetDlgItemInt(hwnd, IDC_SECONDS, cfg->seconds, FALSE);
    update_note(hwnd);
    refresh(hwnd);
}

static void test_or_save(HWND hwnd, bool save)
{
    struct settings v = read_form(hwnd);
    const wchar_t *error = NULL;
    if ((!save || v.enabled) && !valid_target(&v.target))
        error = *v.target.exe ? L"请填写带 .exe 后缀的进程名，不含路径。" :
                               L"请填写进程名或窗口标题。";
    else if (save && (v.seconds < 1 || v.seconds > 3600))
        error = L"停录延时须在 1 到 3600 秒之间。";
    if (error) {
        SetDlgItemTextW(hwnd, IDC_RESULT, error);
    } else if (!save) {
        bool foreground = v.target.foreground;
        v.target.foreground = false;
        enum match_result result = detect(&v.target);
        const wchar_t *status = result == UNKNOWN ? L"检测失败，请稍后重试。" :
            result == ABSENT ? L"当前未匹配到目标。" :
            foreground ? L"已找到目标，切到目标前台才会匹配。" : L"当前已匹配到目标。";
        SetDlgItemTextW(hwnd, IDC_RESULT, status);
    } else if (apply(&v)) {
        DestroyWindow(hwnd);
    } else {
        MessageBoxW(hwnd, L"设置未能生效，请检查 OBS 日志和配置目录的写入权限。",
                    L"Back2Time", MB_ICONERROR);
    }
}

static INT_PTR CALLBACK dialog_proc(HWND hwnd, UINT msg, WPARAM w, LPARAM l)
{
    switch (msg) {
    case WM_INITDIALOG:
        initialize(hwnd, (const struct settings *)l);
        return TRUE;
    case WM_COMMAND:
        switch (LOWORD(w)) {
        case IDC_PICK:
            if (HIWORD(w) == CBN_SELCHANGE)
                select_window(hwnd);
            return TRUE;
        case IDC_REFRESH:
            refresh(hwnd);
            return TRUE;
        case IDC_CLEAR_EXE: case IDC_CLEAR_TITLE:
            SetDlgItemTextW(hwnd, LOWORD(w) == IDC_CLEAR_EXE ? IDC_EXE : IDC_TITLE, L"");
            return TRUE;
        case IDC_AUTOSTOP: case IDC_FOREGROUND:
            update_note(hwnd);
            SetDlgItemTextW(hwnd, IDC_RESULT, initial);
            return TRUE;
        case IDC_EXE: case IDC_TITLE: case IDC_SECONDS:
            if (HIWORD(w) == EN_CHANGE)
                SetDlgItemTextW(hwnd, IDC_RESULT, initial);
            return TRUE;
        case IDC_CHECK: case IDOK:
            test_or_save(hwnd, LOWORD(w) == IDOK);
            return TRUE;
        case IDCANCEL:
            DestroyWindow(hwnd);
            return TRUE;
        }
        break;
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return TRUE;
    case WM_DESTROY:
        clear_picker(GetDlgItem(hwnd, IDC_PICK));
        dialog = NULL;
        return TRUE;
    }
    return FALSE;
}

void show_settings(HINSTANCE instance, HWND owner, const struct settings *cfg,
                   apply_settings callback)
{
    apply = callback;
    if (!dialog)
        dialog = CreateDialogParamW(instance, MAKEINTRESOURCEW(IDD_SETTINGS), owner,
                                    dialog_proc, (LPARAM)cfg);
    if (dialog) {
        ShowWindow(dialog, SW_SHOWNORMAL);
        SetForegroundWindow(dialog);
    } else {
        MessageBoxW(owner, L"无法创建设置窗口。", L"Back2Time", MB_ICONERROR);
    }
}

void close_settings(void)
{
    if (dialog)
        DestroyWindow(dialog);
}
