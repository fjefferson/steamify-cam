#include "cam-filter.hpp"
#include <obs-module.h>
#include <graphics/vec2.h>
#include <graphics/vec3.h>
#include <cstring>

namespace SteamifyCam {

namespace {

struct StylePreset {
    const char *id;
    const char *labelKey;
    float brightness;
    float contrast;
    float saturation;
    float temperature;
    float tint;
    float skinSmooth;
    float glow;
    float vignette;
    float grain;
    float shadowR, shadowG, shadowB;
    float highlightR, highlightG, highlightB;
    float splitTone;
};

constexpr StylePreset kPresets[] = {
    {"custom", "Preset.Custom", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
     0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.0f},
    {"natural_glow", "Preset.NaturalGlow", 0.04f, 1.06f, 1.08f, 0.08f, 0.02f, 0.45f, 0.30f, 0.15f, 0.0f,
     0.50f, 0.48f, 0.52f, 0.98f, 0.92f, 0.85f, 0.15f},
    {"golden_hour", "Preset.GoldenHour", 0.05f, 1.12f, 1.18f, 0.35f, 0.06f, 0.35f, 0.40f, 0.25f, 0.05f,
     0.55f, 0.35f, 0.22f, 1.00f, 0.85f, 0.55f, 0.45f},
    {"teal_orange", "Preset.TealOrange", 0.0f, 1.18f, 1.12f, -0.05f, -0.02f, 0.20f, 0.15f, 0.35f, 0.08f,
     0.15f, 0.55f, 0.65f, 1.00f, 0.68f, 0.35f, 0.60f},
    {"cyber_neon", "Preset.CyberNeon", 0.02f, 1.24f, 1.32f, -0.22f, 0.28f, 0.25f, 0.45f, 0.45f, 0.10f,
     0.45f, 0.18f, 0.85f, 0.25f, 0.92f, 1.00f, 0.65f},
    {"bw_drama", "Preset.BwDrama", 0.02f, 1.35f, 0.0f, 0.0f, 0.0f, 0.20f, 0.15f, 0.55f, 0.25f,
     0.50f, 0.50f, 0.50f, 0.50f, 0.50f, 0.50f, 0.0f},
    {"retro_90s", "Preset.Retro90s", 0.03f, 0.94f, 0.88f, 0.16f, -0.08f, 0.15f, 0.25f, 0.40f, 0.35f,
     0.32f, 0.45f, 0.35f, 0.95f, 0.88f, 0.72f, 0.35f},
    {"horror_cold", "Preset.HorrorCold", -0.06f, 1.28f, 0.65f, -0.35f, -0.10f, 0.0f, 0.10f, 0.70f, 0.30f,
     0.12f, 0.26f, 0.45f, 0.65f, 0.80f, 0.95f, 0.55f},
};

struct CamStyleFilter {
    obs_source_t *context = nullptr;
    gs_effect_t *effect = nullptr;

    gs_eparam_t *paramTexelSize = nullptr;
    gs_eparam_t *paramBrightness = nullptr;
    gs_eparam_t *paramContrast = nullptr;
    gs_eparam_t *paramSaturation = nullptr;
    gs_eparam_t *paramTemperature = nullptr;
    gs_eparam_t *paramTint = nullptr;
    gs_eparam_t *paramSkinSmooth = nullptr;
    gs_eparam_t *paramGlow = nullptr;
    gs_eparam_t *paramVignette = nullptr;
    gs_eparam_t *paramGrain = nullptr;
    gs_eparam_t *paramTime = nullptr;
    gs_eparam_t *paramShadowTint = nullptr;
    gs_eparam_t *paramHighlightTint = nullptr;
    gs_eparam_t *paramSplitTone = nullptr;

    float brightness = 0.0f;
    float contrast = 1.0f;
    float saturation = 1.0f;
    float temperature = 0.0f;
    float tint = 0.0f;
    float skinSmooth = 0.0f;
    float glow = 0.0f;
    float vignette = 0.0f;
    float grain = 0.0f;
    vec3 shadowTint = {0.5f, 0.5f, 0.5f};
    vec3 highlightTint = {0.5f, 0.5f, 0.5f};
    float splitTone = 0.0f;
    float elapsedTime = 0.0f;
};

const StylePreset *findPreset(const char *id) {
    if (!id) return nullptr;
    for (const auto &p : kPresets) {
        if (std::strcmp(p.id, id) == 0) {
            return &p;
        }
    }
    return nullptr;
}

void applyPresetToSettings(obs_data_t *settings, const StylePreset &p) {
    obs_data_set_double(settings, "brightness", p.brightness);
    obs_data_set_double(settings, "contrast", p.contrast);
    obs_data_set_double(settings, "saturation", p.saturation);
    obs_data_set_double(settings, "temperature", p.temperature);
    obs_data_set_double(settings, "tint", p.tint);
    obs_data_set_double(settings, "skin_smooth", p.skinSmooth);
    obs_data_set_double(settings, "glow_amount", p.glow);
    obs_data_set_double(settings, "vignette_amount", p.vignette);
    obs_data_set_double(settings, "grain_amount", p.grain);
    obs_data_set_double(settings, "shadow_r", p.shadowR);
    obs_data_set_double(settings, "shadow_g", p.shadowG);
    obs_data_set_double(settings, "shadow_b", p.shadowB);
    obs_data_set_double(settings, "highlight_r", p.highlightR);
    obs_data_set_double(settings, "highlight_g", p.highlightG);
    obs_data_set_double(settings, "highlight_b", p.highlightB);
    obs_data_set_double(settings, "split_tone_amount", p.splitTone);
}

bool onPresetModified(obs_properties_t *, obs_property_t *, obs_data_t *settings) {
    const char *presetId = obs_data_get_string(settings, "preset");
    const StylePreset *p = findPreset(presetId);
    if (!p || std::strcmp(p->id, "custom") == 0) {
        return false;
    }
    applyPresetToSettings(settings, *p);
    return true;
}

const char *camStyleGetName(void *) {
    return obs_module_text("Filter.StyleName");
}

void camStyleUpdate(void *data, obs_data_t *settings) {
    auto *filter = static_cast<CamStyleFilter *>(data);
    filter->brightness = static_cast<float>(obs_data_get_double(settings, "brightness"));
    filter->contrast = static_cast<float>(obs_data_get_double(settings, "contrast"));
    filter->saturation = static_cast<float>(obs_data_get_double(settings, "saturation"));
    filter->temperature = static_cast<float>(obs_data_get_double(settings, "temperature"));
    filter->tint = static_cast<float>(obs_data_get_double(settings, "tint"));
    filter->skinSmooth = static_cast<float>(obs_data_get_double(settings, "skin_smooth"));
    filter->glow = static_cast<float>(obs_data_get_double(settings, "glow_amount"));
    filter->vignette = static_cast<float>(obs_data_get_double(settings, "vignette_amount"));
    filter->grain = static_cast<float>(obs_data_get_double(settings, "grain_amount"));
    filter->shadowTint.x = static_cast<float>(obs_data_get_double(settings, "shadow_r"));
    filter->shadowTint.y = static_cast<float>(obs_data_get_double(settings, "shadow_g"));
    filter->shadowTint.z = static_cast<float>(obs_data_get_double(settings, "shadow_b"));
    filter->highlightTint.x = static_cast<float>(obs_data_get_double(settings, "highlight_r"));
    filter->highlightTint.y = static_cast<float>(obs_data_get_double(settings, "highlight_g"));
    filter->highlightTint.z = static_cast<float>(obs_data_get_double(settings, "highlight_b"));
    filter->splitTone = static_cast<float>(obs_data_get_double(settings, "split_tone_amount"));
}

void *camStyleCreate(obs_data_t *settings, obs_source_t *source) {
    auto *filter = new CamStyleFilter();
    filter->context = source;

    char *effectPath = obs_module_file("effects/steamify_cam.effect");
    if (effectPath) {
        obs_enter_graphics();
        filter->effect = gs_effect_create_from_file(effectPath, nullptr);
        obs_leave_graphics();
        bfree(effectPath);
    }

    if (filter->effect) {
        filter->paramTexelSize = gs_effect_get_param_by_name(filter->effect, "texel_size");
        filter->paramBrightness = gs_effect_get_param_by_name(filter->effect, "brightness");
        filter->paramContrast = gs_effect_get_param_by_name(filter->effect, "contrast");
        filter->paramSaturation = gs_effect_get_param_by_name(filter->effect, "saturation");
        filter->paramTemperature = gs_effect_get_param_by_name(filter->effect, "temperature");
        filter->paramTint = gs_effect_get_param_by_name(filter->effect, "tint");
        filter->paramSkinSmooth = gs_effect_get_param_by_name(filter->effect, "skin_smooth");
        filter->paramGlow = gs_effect_get_param_by_name(filter->effect, "glow_amount");
        filter->paramVignette = gs_effect_get_param_by_name(filter->effect, "vignette_amount");
        filter->paramGrain = gs_effect_get_param_by_name(filter->effect, "grain_amount");
        filter->paramTime = gs_effect_get_param_by_name(filter->effect, "time_sec");
        filter->paramShadowTint = gs_effect_get_param_by_name(filter->effect, "shadow_tint");
        filter->paramHighlightTint = gs_effect_get_param_by_name(filter->effect, "highlight_tint");
        filter->paramSplitTone = gs_effect_get_param_by_name(filter->effect, "split_tone_amount");
    } else {
        blog(LOG_ERROR, "[steamify-cam] Falha ao carregar effects/steamify_cam.effect");
    }

    camStyleUpdate(filter, settings);
    return filter;
}

void camStyleDestroy(void *data) {
    auto *filter = static_cast<CamStyleFilter *>(data);
    if (!filter) return;

    if (filter->effect) {
        obs_enter_graphics();
        gs_effect_destroy(filter->effect);
        obs_leave_graphics();
    }
    delete filter;
}

void camStyleDefaults(obs_data_t *settings) {
    obs_data_set_default_string(settings, "preset", "natural_glow");
    const StylePreset &def = kPresets[1];
    obs_data_set_default_double(settings, "brightness", def.brightness);
    obs_data_set_default_double(settings, "contrast", def.contrast);
    obs_data_set_default_double(settings, "saturation", def.saturation);
    obs_data_set_default_double(settings, "temperature", def.temperature);
    obs_data_set_default_double(settings, "tint", def.tint);
    obs_data_set_default_double(settings, "skin_smooth", def.skinSmooth);
    obs_data_set_default_double(settings, "glow_amount", def.glow);
    obs_data_set_default_double(settings, "vignette_amount", def.vignette);
    obs_data_set_default_double(settings, "grain_amount", def.grain);
    obs_data_set_default_double(settings, "shadow_r", def.shadowR);
    obs_data_set_default_double(settings, "shadow_g", def.shadowG);
    obs_data_set_default_double(settings, "shadow_b", def.shadowB);
    obs_data_set_default_double(settings, "highlight_r", def.highlightR);
    obs_data_set_default_double(settings, "highlight_g", def.highlightG);
    obs_data_set_default_double(settings, "highlight_b", def.highlightB);
    obs_data_set_default_double(settings, "split_tone_amount", def.splitTone);
}

obs_properties_t *camStyleProperties(void *) {
    obs_properties_t *props = obs_properties_create();

    obs_property_t *presetProp = obs_properties_add_list(
        props, "preset", obs_module_text("Prop.Preset"),
        OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_STRING
    );
    for (const auto &p : kPresets) {
        obs_property_list_add_string(presetProp, obs_module_text(p.labelKey), p.id);
    }
    obs_property_set_modified_callback(presetProp, onPresetModified);

    obs_properties_add_float_slider(props, "skin_smooth", obs_module_text("Prop.SkinSmooth"), 0.0, 1.0, 0.01);
    obs_properties_add_float_slider(props, "glow_amount", obs_module_text("Prop.Glow"), 0.0, 1.0, 0.01);
    obs_properties_add_float_slider(props, "brightness", obs_module_text("Prop.Brightness"), -0.5, 0.5, 0.01);
    obs_properties_add_float_slider(props, "contrast", obs_module_text("Prop.Contrast"), 0.5, 2.0, 0.01);
    obs_properties_add_float_slider(props, "saturation", obs_module_text("Prop.Saturation"), 0.0, 2.0, 0.01);
    obs_properties_add_float_slider(props, "temperature", obs_module_text("Prop.Temperature"), -1.0, 1.0, 0.01);
    obs_properties_add_float_slider(props, "tint", obs_module_text("Prop.Tint"), -1.0, 1.0, 0.01);
    obs_properties_add_float_slider(props, "vignette_amount", obs_module_text("Prop.Vignette"), 0.0, 1.0, 0.01);
    obs_properties_add_float_slider(props, "grain_amount", obs_module_text("Prop.Grain"), 0.0, 1.0, 0.01);
    obs_properties_add_float_slider(props, "split_tone_amount", obs_module_text("Prop.SplitTone"), 0.0, 1.0, 0.01);

    return props;
}

void camStyleVideoTick(void *data, float seconds) {
    auto *filter = static_cast<CamStyleFilter *>(data);
    filter->elapsedTime += seconds;
    if (filter->elapsedTime > 1000.0f) {
        filter->elapsedTime -= 1000.0f;
    }
}

void camStyleVideoRender(void *data, gs_effect_t *) {
    auto *filter = static_cast<CamStyleFilter *>(data);
    if (!filter->effect) {
        obs_source_skip_video_filter(filter->context);
        return;
    }

    obs_source_t *target = obs_filter_get_target(filter->context);
    if (!target) {
        obs_source_skip_video_filter(filter->context);
        return;
    }

    uint32_t width = obs_source_get_base_width(target);
    uint32_t height = obs_source_get_base_height(target);
    if (width == 0 || height == 0) {
        obs_source_skip_video_filter(filter->context);
        return;
    }

    if (!obs_source_process_filter_begin(filter->context, GS_RGBA, OBS_ALLOW_DIRECT_RENDERING)) {
        return;
    }

    vec2 texel = {1.0f / static_cast<float>(width), 1.0f / static_cast<float>(height)};
    if (filter->paramTexelSize) gs_effect_set_vec2(filter->paramTexelSize, &texel);
    if (filter->paramBrightness) gs_effect_set_float(filter->paramBrightness, filter->brightness);
    if (filter->paramContrast) gs_effect_set_float(filter->paramContrast, filter->contrast);
    if (filter->paramSaturation) gs_effect_set_float(filter->paramSaturation, filter->saturation);
    if (filter->paramTemperature) gs_effect_set_float(filter->paramTemperature, filter->temperature);
    if (filter->paramTint) gs_effect_set_float(filter->paramTint, filter->tint);
    if (filter->paramSkinSmooth) gs_effect_set_float(filter->paramSkinSmooth, filter->skinSmooth);
    if (filter->paramGlow) gs_effect_set_float(filter->paramGlow, filter->glow);
    if (filter->paramVignette) gs_effect_set_float(filter->paramVignette, filter->vignette);
    if (filter->paramGrain) gs_effect_set_float(filter->paramGrain, filter->grain);
    if (filter->paramTime) gs_effect_set_float(filter->paramTime, filter->elapsedTime);
    if (filter->paramShadowTint) gs_effect_set_vec3(filter->paramShadowTint, &filter->shadowTint);
    if (filter->paramHighlightTint) gs_effect_set_vec3(filter->paramHighlightTint, &filter->highlightTint);
    if (filter->paramSplitTone) gs_effect_set_float(filter->paramSplitTone, filter->splitTone);

    obs_source_process_filter_end(filter->context, filter->effect, 0, 0);
}

obs_source_info createCamStyleSourceInfo() {
    obs_source_info info = {};
    info.id = "steamify_cam_style_filter";
    info.type = OBS_SOURCE_TYPE_FILTER;
    info.output_flags = OBS_SOURCE_VIDEO;
    info.get_name = camStyleGetName;
    info.create = camStyleCreate;
    info.destroy = camStyleDestroy;
    info.get_defaults = camStyleDefaults;
    info.get_properties = camStyleProperties;
    info.update = camStyleUpdate;
    info.video_tick = camStyleVideoTick;
    info.video_render = camStyleVideoRender;
    return info;
}

} // namespace

void registerCamFilters() {
    obs_source_info styleInfo = createCamStyleSourceInfo();
    obs_register_source(&styleInfo);
}

} // namespace SteamifyCam
