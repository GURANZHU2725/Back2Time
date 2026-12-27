#pragma once

// Public C ABI subset for OBS Studio 32.0.2 (Windows x64). Link directly
// against the installed obs.dll and obs-frontend-api.dll with MinGW-w64.
// See libobs/obs-config.h, obs-data.h and frontend/api/obs-frontend-api.h.
#include <stdbool.h>
#include <stdint.h>

#define OBS_API_VERSION ((32u << 24) | 2u)
#define EXPORT __declspec(dllexport)
#define IMPORT __declspec(dllimport)

typedef struct obs_module obs_module_t;
typedef struct obs_data obs_data_t;
enum obs_frontend_event {
    OBS_FRONTEND_EVENT_RECORDING_STARTING = 4,
    OBS_FRONTEND_EVENT_RECORDING_STARTED = 5,
    OBS_FRONTEND_EVENT_RECORDING_STOPPING = 6,
    OBS_FRONTEND_EVENT_RECORDING_STOPPED = 7,
#ifdef B2T_V1_REFERENCE
    // Only for the installer's byte comparison with the original 1.0.0 DLL.
    OBS_FRONTEND_EVENT_EXIT = 16,
#else
    OBS_FRONTEND_EVENT_EXIT = 17,
#endif
    OBS_FRONTEND_EVENT_FINISHED_LOADING = 26,
    OBS_FRONTEND_EVENT_SCRIPTING_SHUTDOWN = 36
};
enum { LOG_ERROR = 100, LOG_WARNING = 200, LOG_INFO = 300 };

IMPORT void obs_frontend_add_tools_menu_item(const char *, void (*)(void *), void *);
IMPORT void obs_frontend_add_event_callback(void (*)(enum obs_frontend_event, void *), void *);
IMPORT void *obs_frontend_get_main_window_handle(void);
IMPORT bool obs_frontend_recording_active(void);
IMPORT void obs_frontend_recording_start(void);
IMPORT void obs_frontend_recording_stop(void);

IMPORT void blog(int, const char *, ...);
IMPORT void bfree(void *);
IMPORT int os_mkdirs(const char *);
IMPORT char *obs_module_get_config_path(obs_module_t *, const char *);
IMPORT obs_data_t *obs_data_create(void);
IMPORT obs_data_t *obs_data_create_from_json_file(const char *);
IMPORT void obs_data_release(obs_data_t *);
IMPORT bool obs_data_save_json_safe(obs_data_t *, const char *, const char *, const char *);
IMPORT bool obs_data_get_bool(obs_data_t *, const char *);
IMPORT long long obs_data_get_int(obs_data_t *, const char *);
IMPORT const char *obs_data_get_string(obs_data_t *, const char *);
IMPORT void obs_data_set_bool(obs_data_t *, const char *, bool);
IMPORT void obs_data_set_int(obs_data_t *, const char *, long long);
IMPORT void obs_data_set_string(obs_data_t *, const char *, const char *);
