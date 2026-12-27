#include "settings.h"

static bool read_text(obs_data_t *data, const char *key, wchar_t *out, int cap)
{
    const char *value = obs_data_get_string(data, key);
    if (value && MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value, -1, out, cap))
        return true;
    *out = 0;
    return false;
}

static bool write_text(obs_data_t *data, const char *key, const wchar_t *value)
{
    char utf8[TITLE_CAP * 4];
    if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value, -1,
                             utf8, sizeof(utf8), NULL, NULL))
        return false;
    obs_data_set_string(data, key, utf8);
    return true;
}

struct settings load_settings(obs_module_t *module)
{
    struct settings cfg = {.seconds = 10};
    char *path = obs_module_get_config_path(module, "settings.json");
    if (!path)
        return cfg;
    obs_data_t *data = obs_data_create_from_json_file(path);
    bfree(path);
    if (!data)
        return cfg;
    bool ok = read_text(data, "exe", cfg.target.exe, MAX_PATH);
    ok = read_text(data, "title", cfg.target.title, TITLE_CAP) && ok;
    cfg.target.foreground = obs_data_get_bool(data, "foreground");
    long long delay = obs_data_get_int(data, "stop_seconds");
    if (delay >= 1 && delay <= 3600) {
        cfg.seconds = (unsigned)delay;
        cfg.auto_stop = obs_data_get_bool(data, "auto_stop");
    }
    cfg.enabled = ok && valid_target(&cfg.target) && obs_data_get_bool(data, "enabled");
    obs_data_release(data);
    return cfg;
}

bool save_settings(obs_module_t *module, const struct settings *value)
{
    char *dir = obs_module_get_config_path(module, NULL);
    if (!dir)
        return false;
    os_mkdirs(dir);
    bfree(dir);

    char *path = obs_module_get_config_path(module, "settings.json");
    if (!path)
        return false;
    obs_data_t *data = obs_data_create();
    obs_data_set_bool(data, "enabled", value->enabled);
    obs_data_set_bool(data, "foreground", value->target.foreground);
    obs_data_set_bool(data, "auto_stop", value->auto_stop);
    obs_data_set_int(data, "stop_seconds", value->seconds);
    bool ok = write_text(data, "exe", value->target.exe) &&
              write_text(data, "title", value->target.title) &&
              obs_data_save_json_safe(data, path, "tmp", "bak");
    obs_data_release(data);
    bfree(path);
    return ok;
}
