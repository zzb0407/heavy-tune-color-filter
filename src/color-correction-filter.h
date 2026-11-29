#pragma once

#include <obs-module.h>
#include <graphics/graphics.h>

struct color_correction_filter {
	obs_source_t *source;
	gs_effect_t *effect;

	// Effect parameters, looked up once at creation. A NULL entry
	// means the effect file does not declare that uniform (and the
	// filter then falls back to the raw frame — see
	// filter_video_render).
	gs_eparam_t *p_exposure;
	gs_eparam_t *p_contrast;
	gs_eparam_t *p_saturation;
	gs_eparam_t *p_temperature;
	gs_eparam_t *p_gamma;
	gs_eparam_t *p_hue_shift;

	// Parameters (from OBS properties)
	double exposure;    // -2.0 .. 2.0 EV, default 0.0
	double contrast;    // 0.0 .. 2.0, default 1.0
	double saturation;  // 0.0 .. 2.0, default 1.0
	double temperature; // -1.0 .. 1.0, default 0.0 (negative = cool)
	double gamma;       // 0.1 .. 3.0, default 1.0
	double hue_shift;   // -180 .. 180 degrees, default 0.0

	bool effect_unavailable_logged;
	uint64_t frame_counter;
};

void color_correction_filter_register(void);
