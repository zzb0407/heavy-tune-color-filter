# HEAVY TUNE Color Correction — OBS filter plugin

Real-time GPU color grading for OBS Studio. One fullscreen HLSL pass
(`data/color-correction.effect`, technique `ColorCorrection`) applies
exposure, white-balance temperature, contrast, saturation, hue
rotation and gamma per pixel. No CPU readback, no file I/O in the
render path.

- Filter name in OBS: **HEAVY TUNE 色彩校正** / HEAVY TUNE Color Correction
- Filter id: `heavy_tune_color_filter`
- Version: 1.0.0
- License: GPL-2.0-or-later (see LICENSE). Free software — no paid
  tiers, no license checks, no activation, no network calls.

## Settings (all sliders, all live)

| Setting | Range | Default |
|---|---|---|
| Exposure 曝光 | -2.0 … +2.0 EV | 0.0 |
| Contrast 对比度 | 0.0 … 2.0 | 1.0 |
| Saturation 饱和度 | 0.0 … 2.0 | 1.0 |
| Temperature 白平衡 | -1.0 … +1.0 (negative = cool) | 0.0 |
| Gamma 伽马 | 0.1 … 3.0 | 1.0 |
| Hue Shift 色相偏移 | -180 … +180 degrees | 0.0 |

At the defaults the shader is the identity transform: a freshly added
filter does not change the picture.

## Install (Windows)

1. Close OBS Studio.
2. Unzip `heavy-tune-color-filter-1.0.0-windows-x64.zip` into
   `%APPDATA%\obs-studio\plugins\` (so the folder
   `heavy-tune-color-filter` sits next to OBS's other plugin folders).
3. Start OBS. Add the filter **HEAVY TUNE 色彩校正** to any source.

## Build

Built from the OBS plugin template (OBS 31.1.1) with GitHub Actions;
see `.github/workflows/push.yaml`. Local Windows build:

```powershell
cmake --preset windows-x64
cmake --build --preset windows-x64 --config RelWithDebInfo
```

## How it works

`obs_source_process_filter_begin()` renders the parent source into
OBS's internal filter texture; `obs_source_process_filter_end()` draws
that texture through the color-correction effect exactly once per
frame (OBS sets the effect's `image` uniform itself). If the effect
failed to load, `end()` is called with OBS's default effect instead,
so the raw frame is shown and the screen never goes black.

`tools/check-effect-params.py` verifies on every CI run that every
C++ parameter lookup matches a uniform declared in the effect file.
