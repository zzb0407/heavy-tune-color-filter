#include <obs-module.h>
#include "color-correction-filter.h"

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("heavy-tune-color-filter", "en-US")

bool obs_module_load(void)
{
	color_correction_filter_register();
	blog(LOG_INFO, "[heavy-tune-color-filter] loaded v1.0.0");
	return true;
}

void obs_module_unload(void)
{
	blog(LOG_INFO, "[heavy-tune-color-filter] unloaded");
}
