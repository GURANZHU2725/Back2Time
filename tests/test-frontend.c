// Minimal menu host for the DLL's native dialog test. This file is never
// included in the installer or in the real OBS recording tests.
#include <stdbool.h>
#include <assert.h>
#include <string.h>
#define EXPORT __declspec(dllexport)
static void (*menu)(void *);
static void (*event_cb)(int, void *);
static void *menu_ctx, *event_ctx;

EXPORT void obs_frontend_add_tools_menu_item(const char *name, void (*cb)(void *), void *ctx)
{
    assert(strstr(name, "Back2Time") && strstr(name, "自动录屏"));
    menu = cb;
    menu_ctx = ctx;
}

EXPORT void obs_frontend_add_event_callback(void (*cb)(int, void *), void *ctx)
{
    event_cb = cb;
    event_ctx = ctx;
}

EXPORT void test_event(int which) { event_cb(which, event_ctx); }
EXPORT void test_menu(void) { menu(menu_ctx); }
EXPORT void *obs_frontend_get_main_window_handle(void) { return NULL; }
EXPORT bool obs_frontend_recording_active(void) { return false; }
EXPORT void obs_frontend_recording_start(void) { assert(!"unexpected start"); }
EXPORT void obs_frontend_recording_stop(void) { assert(!"unexpected stop"); }
