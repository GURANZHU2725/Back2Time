#pragma once

#include "target.h"
#include "obs_api.h"

struct settings load_settings(obs_module_t *module);
bool save_settings(obs_module_t *module, const struct settings *value);
