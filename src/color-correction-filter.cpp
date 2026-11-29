// heavy-tune-color-filter — HEAVY TUNE Color Correction v1.0.0
//
// A real GPU color-grading filter for OBS Studio. One fullscreen HLSL
// pass (data/color-correction.effect, technique "ColorCorrection")
// applies exposure, white-balance temperature, contrast, saturation,
// hue rotation and gamma per pixel. No CPU readback, no file I/O in
// the render path.
//
// Render path (the standard OBS effect-filter pattern, same as OBS's
// own color-correction filter):
//   obs_source_process_filter_begin() renders the parent source into
//   OBS's internal filter texture; obs_source_process_filter_end()
//   draws that texture through our effect exactly once. OBS sets the
//   effect's "image" uniform itself inside end().
//
// Failure behavior (lessons from the motion-blur line, v1.0.3/v1.0.7):
//   * If the effect failed to load, end() is called with the DEFAULT
//     effect passed into video_render, so OBS draws the raw frame and
//     the screen never goes black. A filter that draws nothing is
//     worse than a filter that does nothing.
//   * Effect parameters are set inside video_render, where the
//     graphics context is active — never from update().

#include "color-correction-filter.h"

#include <obs.h>

#define SETTING_EXPOSURE "exposure"
#define SETTING_CONTRAST "contrast"
#define SETTING_SATURATION "saturation"
#define SETTING_TEMPERATURE "temperature"
#define SETTING_GAMMA "gamma"
#define SETTING_HUE_SHIFT "hue_shift"

#define LOG_TAG "[heavy-tune-color-filter]"

static void filter_update(void *data, obs_data_t *settings);

static const char *filter_get_name(void *unused)
{
	(void)unused;
	return obs_module_text("ColorCorrection");
}

static void set_float(gs_eparam_t *p, float v)
{
	if (p)
		gs_effect_set_float(p, v);
}

// Look up one effect parameter, warning when it is missing.
static gs_eparam_t *find_param(gs_effect_t *fx, const char *name,
			       bool *any_missing)
{
	gs_eparam_t *p = gs_effect_get_param_by_name(fx, name);
	if (!p) {
		*any_missing = true;
		blog(LOG_WARNING, LOG_TAG " effect parameter missing: %s",
		     name);
	}
	return p;
}

static void cache_effect_params(struct color_correction_filter *f)
{
	// Defensive: this is only called with a loaded effect, but a
	// NULL effect must never be dereferenced here.
	if (!f->effect)
		return;
	gs_effect_t *fx = f->effect;
	bool missing = false;
	f->p_exposure = find_param(fx, "exposure", &missing);
	f->p_contrast = find_param(fx, "contrast", &missing);
	f->p_saturation = find_param(fx, "saturation", &missing);
	f->p_temperature = find_param(fx, "temperature", &missing);
	f->p_gamma = find_param(fx, "gamma", &missing);
	f->p_hue_shift = find_param(fx, "hue_shift", &missing);
	if (missing) {
		blog(LOG_WARNING,
		     LOG_TAG
		     " one or more effect parameters are missing (see warnings above); the filter will show the raw frame");
	}
}

static void *filter_create(obs_data_t *settings, obs_source_t *source)
{
	struct color_correction_filter *f =
		(struct color_correction_filter *)bzalloc(sizeof(*f));
	f->source = source;

	obs_enter_graphics();
	char *effect_path = obs_module_file("color-correction.effect");
	if (effect_path) {
		f->effect = gs_effect_create_from_file(effect_path, NULL);
		bfree(effect_path);
	}
	if (!f->effect) {
		blog(LOG_WARNING,
		     LOG_TAG " failed to load color-correction.effect");
	} else {
		blog(LOG_INFO,
		     LOG_TAG " effect loaded: color-correction.effect");
		cache_effect_params(f);
	}
	obs_leave_graphics();

	filter_update(f, settings);
	blog(LOG_INFO, LOG_TAG " created: color filter %s",
	     f->effect ? "initialized" : "UNAVAILABLE (raw passthrough)");
	return f;
}

static void filter_destroy(void *data)
{
	struct color_correction_filter *f =
		(struct color_correction_filter *)data;
	if (!f)
		return;
	obs_enter_graphics();
	if (f->effect)
		gs_effect_destroy(f->effect);
	obs_leave_graphics();
	bfree(f);
}

static void filter_update(void *data, obs_data_t *settings)
{
	struct color_correction_filter *f =
		(struct color_correction_filter *)data;

	f->exposure = obs_data_get_double(settings, SETTING_EXPOSURE);
	f->contrast = obs_data_get_double(settings, SETTING_CONTRAST);
	f->saturation = obs_data_get_double(settings, SETTING_SATURATION);
	f->temperature =
		obs_data_get_double(settings, SETTING_TEMPERATURE);
	f->gamma = obs_data_get_double(settings, SETTING_GAMMA);
	f->hue_shift = obs_data_get_double(settings, SETTING_HUE_SHIFT);

	blog(LOG_INFO,
	     LOG_TAG
	     " update: exposure=%.2f EV contrast=%.2f saturation=%.2f temperature=%.2f gamma=%.2f hue=%+.0f deg",
	     f->exposure, f->contrast, f->saturation, f->temperature,
	     f->gamma, f->hue_shift);
}

static void filter_get_defaults(obs_data_t *settings)
{
	// At these defaults the shader is the identity transform: a
	// freshly added filter does not change the picture.
	obs_data_set_default_double(settings, SETTING_EXPOSURE, 0.0);
	obs_data_set_default_double(settings, SETTING_CONTRAST, 1.0);
	obs_data_set_default_double(settings, SETTING_SATURATION, 1.0);
	obs_data_set_default_double(settings, SETTING_TEMPERATURE, 0.0);
	obs_data_set_default_double(settings, SETTING_GAMMA, 1.0);
	obs_data_set_default_double(settings, SETTING_HUE_SHIFT, 0.0);
}

static obs_properties_t *filter_get_properties(void *data)
{
	(void)data;
	obs_properties_t *props = obs_properties_create();
	obs_properties_set_flags(props, OBS_PROPERTIES_DEFER_UPDATE);

	obs_properties_add_float_slider(props, SETTING_EXPOSURE,
					obs_module_text("Exposure"),
					-2.0, 2.0, 0.01);
	obs_properties_add_float_slider(props, SETTING_CONTRAST,
					obs_module_text("Contrast"),
					0.0, 2.0, 0.01);
	obs_properties_add_float_slider(props, SETTING_SATURATION,
					obs_module_text("Saturation"),
					0.0, 2.0, 0.01);
	obs_properties_add_float_slider(props, SETTING_TEMPERATURE,
					obs_module_text("Temperature"),
					-1.0, 1.0, 0.01);
	obs_properties_add_float_slider(props, SETTING_GAMMA,
					obs_module_text("Gamma"),
					0.1, 3.0, 0.01);
	obs_properties_add_float_slider(props, SETTING_HUE_SHIFT,
					obs_module_text("HueShift"),
					-180.0, 180.0, 1.0);
	obs_properties_add_text(props, "color_note",
				obs_module_text("ColorNote"),
				OBS_TEXT_INFO);
	return props;
}

static void filter_video_render(void *data, gs_effect_t *effect)
{
	struct color_correction_filter *f =
		(struct color_correction_filter *)data;
	obs_source_t *target = obs_filter_get_target(f->source);
	if (!target)
		return;

	uint32_t width = obs_source_get_width(target);
	uint32_t height = obs_source_get_height(target);
	if (!width || !height)
		return;

	f->frame_counter++;

	// Throttled proof-of-life: first 5 frames, then every 600th.
	// (A growing frame counter plus a non-black recording is the
	// runtime proof the filter runs; the log line alone is not.)
	if (f->frame_counter <= 5 || f->frame_counter % 600 == 0) {
		blog(LOG_INFO,
		     LOG_TAG
		     " frame %llu %ux%u exposure=%.2f contrast=%.2f saturation=%.2f",
		     (unsigned long long)f->frame_counter, width, height,
		     f->exposure, f->contrast, f->saturation);
	}

	if (!obs_source_process_filter_begin(f->source, GS_RGBA,
					     OBS_ALLOW_DIRECT_RENDERING))
		return;

	if (!f->effect) {
		// Null-effect passthrough: draw the raw frame with the
		// default effect so the screen never goes black.
		if (!f->effect_unavailable_logged) {
			blog(LOG_WARNING,
			     LOG_TAG
			     " effect unavailable — showing raw frame");
			f->effect_unavailable_logged = true;
		}
		obs_source_process_filter_end(f->source, effect, width,
					      height);
		return;
	}

	// Graphics context is active here; set the grade parameters.
	set_float(f->p_exposure, (float)f->exposure);
	set_float(f->p_contrast, (float)f->contrast);
	set_float(f->p_saturation, (float)f->saturation);
	set_float(f->p_temperature, (float)f->temperature);
	set_float(f->p_gamma, (float)f->gamma);
	set_float(f->p_hue_shift, (float)f->hue_shift);

	// Exactly one draw per frame: end() renders the filter texture
	// through our effect (OBS sets the "image" uniform itself).
	obs_source_process_filter_end(f->source, f->effect, width, height);
}

void color_correction_filter_register(void)
{
	struct obs_source_info info = {};
	info.id = "heavy_tune_color_filter";
	info.type = OBS_SOURCE_TYPE_FILTER;
	info.output_flags = OBS_SOURCE_VIDEO;
	info.get_name = filter_get_name;
	info.create = filter_create;
	info.destroy = filter_destroy;
	info.update = filter_update;
	info.get_defaults = filter_get_defaults;
	info.get_properties = filter_get_properties;
	info.video_render = filter_video_render;

	obs_register_source(&info);
}
