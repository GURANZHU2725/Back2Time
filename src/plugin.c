#include "dialog.h"
#include "settings.h"

static obs_module_t *module;
static struct settings config;
static struct trigger state;
static bool ready;
extern IMAGE_DOS_HEADER __ImageBase;
#define INSTANCE ((HINSTANCE)&__ImageBase)
#define WM_SCAN (WM_APP + 1)
static const wchar_t scan_class[] = L"Back2Time.Scan";
static HWND receiver;
static HANDLE cancel, worker;
static unsigned generation;

// The worker owns no OBS objects. Its read-only inputs stay valid until joined.
// Drop stale samples instead of replaying a backlog when the UI was busy.
static DWORD WINAPI scan_loop(void *arg)
{
    (void)arg;
    do {
        enum match_result result = detect(&config.target);
        WPARAM sample = ((WPARAM)generation << 8) | result;
        PostMessageW(receiver, WM_SCAN, sample, (LPARAM)GetTickCount64());
    } while (WaitForSingleObject(cancel, 1000) == WAIT_TIMEOUT);
    return 0;
}

static void stop_worker(void)
{
    if (worker) {
        SetEvent(cancel);
        WaitForSingleObject(worker, INFINITE);
        CloseHandle(worker);
        worker = NULL;
    }
    if (cancel) {
        CloseHandle(cancel);
        cancel = NULL;
    }
    generation++;
}

static bool start_worker(void)
{
    if (!ready || !config.enabled)
        return true;
    cancel = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (cancel)
        worker = CreateThread(NULL, 0, scan_loop, NULL, 0, NULL);
    if (!worker) {
        blog(LOG_ERROR, "[Back2Time] Could not start the detector (%lu)", GetLastError());
        stop_worker();
        return false;
    }
    blog(LOG_INFO, "[Back2Time] Detector enabled.");
    return true;
}

static LRESULT CALLBACK on_message(HWND hwnd, UINT msg, WPARAM w, LPARAM l)
{
    if (msg != WM_SCAN)
        return DefWindowProcW(hwnd, msg, w, l);
    uint64_t now = GetTickCount64();
    if (!ready || !config.enabled || (w >> 8) != generation || now - (uint64_t)l > 1500)
        return 0;
    enum action action = evaluate(&state, (enum match_result)(w & 0xff),
                                  obs_frontend_recording_active(),
                                  config.auto_stop ? config.seconds : 0, now);
    if (action == START) {
        blog(LOG_INFO, "[Back2Time] Target detected. Requesting recording.");
        state.in_start_call = true;
        obs_frontend_recording_start();
        state.in_start_call = false;
        if (!state.pending_ours && !state.owned)
            blog(LOG_WARNING, "[Back2Time] OBS did not accept the recording request.");
    } else if (action == STOP) {
        blog(LOG_INFO, "[Back2Time] Target absent. Stopping plugin recording.");
        obs_frontend_recording_stop();
    }
    return 0;
}

static bool apply(const struct settings *next)
{
    if (!ready || !save_settings(module, next))
        return false;
    stop_worker();
    // Editing an unrelated rule or disabling automation relinquishes control
    // of any running recording. Never stop the recording on a settings change.
    if (!next->enabled || !config.enabled || !same_target(&config.target, &next->target))
        state = (struct trigger){0};
    else
        state.missing_since = 0;
    config = *next;
    return start_worker();
}

static void open_settings(void *arg)
{
    (void)arg;
    if (ready)
        show_settings(INSTANCE, obs_frontend_get_main_window_handle(), &config, apply);
}

static void shutdown_plugin(void)
{
    ready = false;
    stop_worker();
    close_settings();
    if (receiver) {
        DestroyWindow(receiver);
        receiver = NULL;
        UnregisterClassW(scan_class, INSTANCE);
    }
}

static void on_event(enum obs_frontend_event event, void *arg)
{
    (void)arg;
    switch (event) {
    case OBS_FRONTEND_EVENT_FINISHED_LOADING: {
        if (ready)
            break;
        WNDCLASSW cls = {.lpfnWndProc = on_message, .hInstance = INSTANCE,
                         .lpszClassName = scan_class};
        if (RegisterClassW(&cls)) {
            receiver = CreateWindowExW(0, scan_class, L"", 0, 0, 0, 0, 0,
                                       HWND_MESSAGE, NULL, INSTANCE, NULL);
            if (!receiver)
                UnregisterClassW(scan_class, INSTANCE);
        }
        if (!receiver) {
            blog(LOG_ERROR, "[Back2Time] Cannot create the UI message window.");
            break;
        }
        config = load_settings(module);
        ready = true;
        blog(LOG_INFO, "[Back2Time] Ready. Automatic recording %s.",
             config.enabled ? "on" : "off");
        start_worker();
        break;
    }
    case OBS_FRONTEND_EVENT_RECORDING_STARTING:
        recording_starting(&state, GetTickCount64());
        break;
    case OBS_FRONTEND_EVENT_RECORDING_STARTED:
        recording_started(&state);
        if (state.owned)
            blog(LOG_INFO, "[Back2Time] Plugin recording started.");
        break;
    case OBS_FRONTEND_EVENT_RECORDING_STOPPING:
        recording_stopping(&state);
        break;
    case OBS_FRONTEND_EVENT_RECORDING_STOPPED:
        recording_stopped(&state);
        break;
    case OBS_FRONTEND_EVENT_EXIT:
        shutdown_plugin();
        break;
    case OBS_FRONTEND_EVENT_SCRIPTING_SHUTDOWN:
        break;
    }
}

EXPORT void obs_module_set_pointer(obs_module_t *value) { module = value; }
EXPORT uint32_t obs_module_ver(void) { return OBS_API_VERSION; }
EXPORT const char *obs_module_name(void) { return "Back2Time"; }
EXPORT const char *obs_module_author(void) { return "Back2Time"; }
EXPORT const char *obs_module_description(void)
{
    return "按应用进程或窗口标题自动触发 OBS 录制。";
}

EXPORT bool obs_module_load(void)
{
    obs_frontend_add_tools_menu_item("Back2Time 自动录屏…", open_settings, NULL);
    obs_frontend_add_event_callback(on_event, NULL);
    return true;
}

EXPORT void obs_module_unload(void) { shutdown_plugin(); }
