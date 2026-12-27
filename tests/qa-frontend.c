// Test-only second OBS client of the same public API. A single scripted
// stop/start/stop sequence exercises independent user controls in portable OBS.
#include "obs_api.h"
#include <windows.h>

static UINT_PTR timer;
static unsigned step;

static void CALLBACK tick(HWND hwnd, UINT msg, UINT_PTR id, DWORD now)
{
    (void)hwnd;
    (void)msg;
    (void)id;
    (void)now;
    if (GetFileAttributesW(L"qa-quit") != INVALID_FILE_ATTRIBUTES) {
        KillTimer(NULL, timer);
        timer = 0;
        PostMessageW(obs_frontend_get_main_window_handle(), WM_CLOSE, 0, 0);
        return;
    }
    static const wchar_t *markers[] = {
        L"qa-step-1", L"qa-step-2", L"qa-step-3"
    };
    if (step == 3 || GetFileAttributesW(markers[step]) == INVALID_FILE_ATTRIBUTES)
        return;
    step++;
    blog(LOG_INFO, "[B2T-QA] Independent recording control step %u", step);
    if (step == 2)
        obs_frontend_recording_start();
    else
        obs_frontend_recording_stop();
}

static void event(enum obs_frontend_event e, void *arg)
{
    (void)arg;
    if (e == OBS_FRONTEND_EVENT_FINISHED_LOADING &&
        GetFileAttributesW(L"qa-portable-only") != INVALID_FILE_ATTRIBUTES)
        timer = SetTimer(NULL, 0, 200, tick);
    else if (e == OBS_FRONTEND_EVENT_EXIT && timer)
        KillTimer(NULL, timer);
}

EXPORT void obs_module_set_pointer(obs_module_t *p) { (void)p; }
EXPORT uint32_t obs_module_ver(void) { return OBS_API_VERSION; }
EXPORT bool obs_module_load(void)
{
    obs_frontend_add_event_callback(event, NULL);
    return true;
}
