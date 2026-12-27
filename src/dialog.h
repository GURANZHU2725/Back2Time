#pragma once

#include "target.h"

typedef bool (*apply_settings)(const struct settings *);
void show_settings(HINSTANCE instance, HWND owner, const struct settings *cfg,
                   apply_settings apply);
void close_settings(void);
