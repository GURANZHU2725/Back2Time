#pragma once

#include <windows.h>
#include "trigger.h"

#define TITLE_CAP 512
struct target {
    wchar_t exe[MAX_PATH];
    wchar_t title[TITLE_CAP];
    bool foreground;
};

struct settings {
    struct target target;
    bool enabled;
    bool auto_stop;
    unsigned seconds;
};

bool valid_target(const struct target *target);
bool same_target(const struct target *a, const struct target *b);
enum match_result detect(const struct target *target);
typedef void (*window_visitor)(void *, const wchar_t *, const wchar_t *);
void list_windows(window_visitor visit, void *context);
