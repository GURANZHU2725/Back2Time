#include "target.h"
#include <tlhelp32.h>
#include <dwmapi.h>
#include <shlwapi.h>

static bool equal(const wchar_t *a, const wchar_t *b)
{
    return CompareStringOrdinal(a, -1, b, -1, TRUE) == CSTR_EQUAL;
}

bool valid_target(const struct target *t)
{
    if (!*t->exe)
        return *t->title != 0;
    size_t len = wcslen(t->exe);
    return len > 4 && equal(t->exe + len - 4, L".exe") &&
           !wcspbrk(t->exe, L"\\/:*?\"<>|");
}

bool same_target(const struct target *a, const struct target *b)
{
    return a->foreground == b->foreground && equal(a->exe, b->exe) &&
           equal(a->title, b->title);
}

// Toolhelp supplies file names even for many elevated processes. No handles
// to other processes, hooks, injected code or screen captures are needed.
static enum match_result find_process(HANDLE snapshot, DWORD pid,
                                      const wchar_t *wanted, wchar_t *name)
{
    PROCESSENTRY32W p = {.dwSize = sizeof(p)};
    if (snapshot == INVALID_HANDLE_VALUE || !Process32FirstW(snapshot, &p))
        return UNKNOWN;
    do {
        if (p.th32ProcessID == GetCurrentProcessId() ||
            (pid && pid != p.th32ProcessID))
            continue;
        if (wanted && !equal(wanted, p.szExeFile))
            continue;
        if (name)
            lstrcpynW(name, p.szExeFile, MAX_PATH);
        return PRESENT;
    } while (Process32NextW(snapshot, &p));
    return GetLastError() == ERROR_NO_MORE_FILES ? ABSENT : UNKNOWN;
}

struct search {
    const struct target *target;
    HANDLE snapshot;
    enum match_result result;
    window_visitor visit;
    void *context;
};

static BOOL CALLBACK inspect_window(HWND hwnd, LPARAM param)
{
    struct search *s = (struct search *)param;
    DWORD pid = 0;
    if (!IsWindowVisible(hwnd) || !GetWindowThreadProcessId(hwnd, &pid) ||
        !pid || pid == GetCurrentProcessId())
        return TRUE;
    wchar_t title[4096] = {0};
    const struct target *t = s->target;
    if (s->visit || *t->title) {
        if (!GetWindowTextW(hwnd, title, ARRAYSIZE(title)))
            return TRUE;
        if (t && !StrStrIW(title, t->title))
            return TRUE;
    }
    BOOL cloaked = FALSE;
    if (SUCCEEDED(DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) && cloaked)
        return TRUE;

    if (s->visit) {
        wchar_t name[MAX_PATH] = {0};
        find_process(s->snapshot, pid, NULL, name);
        s->visit(s->context, name, title);
        return TRUE;
    }
    enum match_result match = *t->exe ? find_process(s->snapshot, pid, t->exe, NULL) : PRESENT;
    if (match != ABSENT) {
        s->result = match;
        return FALSE;
    }
    return TRUE;
}

enum match_result detect(const struct target *t)
{
    if (!valid_target(t))
        return UNKNOWN;
    struct search s = {.target = t, .snapshot = INVALID_HANDLE_VALUE, .result = ABSENT};
    if (*t->exe) {
        s.snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (s.snapshot == INVALID_HANDLE_VALUE)
            return UNKNOWN;
    }
    if (t->foreground) {
        HWND foreground = GetForegroundWindow();
        if (foreground)
            inspect_window(foreground, (LPARAM)&s);
        else
            s.result = UNKNOWN;
    } else if (*t->title) {
        if (!EnumWindows(inspect_window, (LPARAM)&s) && s.result == ABSENT)
            s.result = UNKNOWN;
    } else {
        s.result = find_process(s.snapshot, 0, t->exe, NULL);
    }
    if (s.snapshot != INVALID_HANDLE_VALUE)
        CloseHandle(s.snapshot);
    return s.result;
}

void list_windows(window_visitor visit, void *context)
{
    struct search s = {
        .snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0),
        .visit = visit, .context = context
    };
    EnumWindows(inspect_window, (LPARAM)&s);
    if (s.snapshot != INVALID_HANDLE_VALUE)
        CloseHandle(s.snapshot);
}
