#include "cam-filter.hpp"
#include "cube-lut.hpp"
#include <obs-module.h>
#include <obs-frontend-api.h>
#include <util/platform.h>
#include <graphics/vec2.h>
#include <graphics/vec3.h>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QWidget>
#include <mutex>
#include <vector>
#include <algorithm>
#include <cstring>

namespace SteamifyCam {

namespace {

constexpr int kTimerRingSize = 4;
constexpr int kSampleEveryFrames = 10;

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
    gs_eparam_t *paramLutTexture = nullptr;
    gs_eparam_t *paramLutSize = nullptr;
    gs_eparam_t *paramLutIntensity = nullptr;

    gs_texture_t *lutTexture = nullptr;
    float lutSize = 0.0f;
    float lutIntensity = 0.75f;
    QString loadedLutPath;

    // Hardware GPU timer ring (non-blocking across frames)
    gs_timer_t *gpuTimers[kTimerRingSize] = {};
    gs_timer_range_t *gpuRanges[kTimerRingSize] = {};
    bool timerArmed[kTimerRingSize] = {};
    int timerSlot = 0;
    int frameCounter = 0;
    double smoothedGpuMs = 0.0;
    double smoothedCpuMs = 0.0;

    QString presetId = "natural_glow";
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

std::mutex g_filtersMutex;
std::vector<CamStyleFilter *> g_activeFilters;
std::function<void(obs_source_t *)> g_openStudioCb;

void applyPresetToObsData(obs_data_t *settings, const CamStyleParams &p) {
    obs_data_set_string(settings, "preset", p.id.toUtf8().constData());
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
    obs_data_set_string(settings, "lut_path", p.lutPath.toUtf8().constData());
    obs_data_set_double(settings, "lut_intensity", p.lutIntensity);
}

bool onPresetModified(obs_properties_t *, obs_property_t *, obs_data_t *settings) {
    const char *presetId = obs_data_get_string(settings, "preset");
    if (!presetId || std::strcmp(presetId, "custom") == 0) {
        return false;
    }
    const CamStyleParams *p = CamPresetManager::instance().findById(QString::fromUtf8(presetId));
    if (!p) return false;
    applyPresetToObsData(settings, *p);
    return true;
}

bool onLutPathModified(obs_properties_t *, obs_property_t *, obs_data_t *settings) {
    // Callback para garantir que mudanças no LUT sejam persistidas
    // A mudança é automaticamente salva pelo OBS quando este callback retorna true
    return true;
}

bool onOpenStudioButtonClicked(obs_properties_t *, obs_property_t *, void *data) {
    auto *filter = static_cast<CamStyleFilter *>(data);
    openStudioForFilter(filter ? filter->context : nullptr);
    return false;
}

static void populateLutPropertyList(obs_property_t *lutProp, const QString &currentPath) {
    if (!lutProp) return;
    obs_property_list_clear(lutProp);
    obs_property_list_add_string(lutProp, obs_module_text("Prop.LutNone"), "");

    bool foundCurrent = currentPath.isEmpty();
    const auto luts = listAvailableCubeLuts();
    for (const auto &lut : luts) {
        QString label;
        if (!lut.isBuiltIn) {
            label = QString("[Importada] %1").arg(lut.name);
        } else if (lut.name.contains(" / ")) {
            int sep = lut.name.indexOf(" / ");
            label = QString("[%1] %2").arg(lut.name.left(sep), lut.name.mid(sep + 3));
        } else {
            label = QString("[Padrão] %1").arg(lut.name);
        }
        obs_property_list_add_string(lutProp, label.toUtf8().constData(), lut.filePath.toUtf8().constData());
        if (!currentPath.isEmpty() && QString::compare(lut.filePath, currentPath, Qt::CaseInsensitive) == 0) {
            foundCurrent = true;
        }
    }

    if (!foundCurrent && !currentPath.isEmpty()) {
        QFileInfo fi(currentPath);
        QString label = QString("[Externa] %1").arg(fi.completeBaseName());
        obs_property_list_add_string(lutProp, label.toUtf8().constData(), currentPath.toUtf8().constData());
    }
}

bool onImportLutButtonClicked(obs_properties_t *props, obs_property_t *, void *data) {
    auto *filter = static_cast<CamStyleFilter *>(data);
    if (!filter || !filter->context) return false;

    QWidget *parent = static_cast<QWidget *>(obs_frontend_get_main_window());
    QString path = QFileDialog::getOpenFileName(
        parent,
        "Importar LUT 3D (.cube)",
        QString(),
        "LUT 3D (*.cube)"
    );
    if (path.isEmpty()) return false;

    QString destPath;
    QString err;
    if (!importCubeLutFile(path, destPath, err)) {
        QMessageBox::warning(parent, "Erro ao importar LUT", err);
        return false;
    }

    // Salvar o novo caminho do LUT nos settings
    obs_data_t *settings = obs_source_get_settings(filter->context);
    if (settings) {
        obs_data_set_string(settings, "lut_path", destPath.toUtf8().constData());
        obs_source_update(filter->context, settings);
        obs_data_release(settings);
        
        // Força o OBS a salvar os settings para persistência
        obs_source_update_properties(filter->context);
    }

    obs_property_t *lutProp = obs_properties_get(props, "lut_path");
    populateLutPropertyList(lutProp, destPath);
    return true;
}

const char *camStyleGetName(void *) {
    return obs_module_text("Filter.StyleName");
}

void camStyleUpdate(void *data, obs_data_t *settings) {
    auto *filter = static_cast<CamStyleFilter *>(data);
    QString newLutPath = QString::fromUtf8(obs_data_get_string(settings, "lut_path")).trimmed();
    bool lutChanged = false;
    {
        std::lock_guard<std::mutex> lock(g_filtersMutex);
        filter->presetId = QString::fromUtf8(obs_data_get_string(settings, "preset"));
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
        filter->lutIntensity = static_cast<float>(obs_data_get_double(settings, "lut_intensity"));
        if (newLutPath != filter->loadedLutPath) {
            filter->loadedLutPath = newLutPath;
            lutChanged = true;
        }
    }

    if (lutChanged) {
        CubeLutData lutData;
        QString err;
        bool hasValidLut = !newLutPath.isEmpty() && parseCubeLutFile(newLutPath, lutData, &err);
        if (!newLutPath.isEmpty() && !hasValidLut) {
            blog(LOG_WARNING, "[steamify-cam] Falha ao carregar LUT '%s': %s",
                 newLutPath.toUtf8().constData(), err.toUtf8().constData());
        }

        obs_enter_graphics();
        if (filter->lutTexture) {
            gs_texture_destroy(filter->lutTexture);
            filter->lutTexture = nullptr;
        }
        if (hasValidLut && lutData.isValid()) {
            const uint8_t *planes[1] = {lutData.rgbaPixels.data()};
            filter->lutTexture = gs_texture_create(
                static_cast<uint32_t>(lutData.size * lutData.size),
                static_cast<uint32_t>(lutData.size),
                GS_RGBA, 1, planes, 0
            );
            filter->lutSize = static_cast<float>(lutData.size);
        } else {
            filter->lutSize = 0.0f;
        }
        obs_leave_graphics();
    }
}

void *camStyleCreate(obs_data_t *settings, obs_source_t *source) {
    auto *filter = new CamStyleFilter();
    filter->context = source;

    char *effectPath = obs_module_file("effects/steamify_cam.effect");
    if (effectPath) {
        obs_enter_graphics();
        filter->effect = gs_effect_create_from_file(effectPath, nullptr);
        for (int i = 0; i < kTimerRingSize; ++i) {
            filter->gpuTimers[i] = gs_timer_create();
            filter->gpuRanges[i] = gs_timer_range_create();
            filter->timerArmed[i] = false;
        }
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
        filter->paramLutTexture = gs_effect_get_param_by_name(filter->effect, "lut_texture");
        filter->paramLutSize = gs_effect_get_param_by_name(filter->effect, "lut_size");
        filter->paramLutIntensity = gs_effect_get_param_by_name(filter->effect, "lut_intensity");
    } else {
        blog(LOG_ERROR, "[steamify-cam] Falha ao carregar effects/steamify_cam.effect");
    }

    {
        std::lock_guard<std::mutex> lock(g_filtersMutex);
        g_activeFilters.push_back(filter);
    }

    camStyleUpdate(filter, settings);
    return filter;
}

void camStyleDestroy(void *data) {
    auto *filter = static_cast<CamStyleFilter *>(data);
    if (!filter) return;

    {
        std::lock_guard<std::mutex> lock(g_filtersMutex);
        g_activeFilters.erase(std::remove(g_activeFilters.begin(), g_activeFilters.end(), filter), g_activeFilters.end());
    }

    obs_enter_graphics();
    if (filter->lutTexture) {
        gs_texture_destroy(filter->lutTexture);
        filter->lutTexture = nullptr;
    }
    if (filter->effect) {
        gs_effect_destroy(filter->effect);
    }
    for (int i = 0; i < kTimerRingSize; ++i) {
        if (filter->gpuTimers[i]) gs_timer_destroy(filter->gpuTimers[i]);
        if (filter->gpuRanges[i]) gs_timer_range_destroy(filter->gpuRanges[i]);
    }
    obs_leave_graphics();

    delete filter;
}

void camStyleDefaults(obs_data_t *settings) {
    const auto builtIns = CamPresetManager::instance().getBuiltInPresets();
    if (!builtIns.isEmpty()) {
        applyPresetToObsData(settings, builtIns.first());
    } else {
        obs_data_set_default_string(settings, "preset", "natural_glow");
        obs_data_set_default_double(settings, "contrast", 1.0);
        obs_data_set_default_double(settings, "saturation", 1.0);
    }

    obs_data_set_default_string(settings, "preset", "natural_glow");
    obs_data_set_default_double(settings, "brightness", 0.04);
    obs_data_set_default_double(settings, "contrast", 1.06);
    obs_data_set_default_double(settings, "saturation", 1.08);
    obs_data_set_default_double(settings, "temperature", 0.08);
    obs_data_set_default_double(settings, "tint", 0.02);
    obs_data_set_default_double(settings, "skin_smooth", 0.45);
    obs_data_set_default_double(settings, "glow_amount", 0.30);
    obs_data_set_default_double(settings, "vignette_amount", 0.15);
    obs_data_set_default_double(settings, "grain_amount", 0.0);
    obs_data_set_default_double(settings, "shadow_r", 0.50);
    obs_data_set_default_double(settings, "shadow_g", 0.48);
    obs_data_set_default_double(settings, "shadow_b", 0.52);
    obs_data_set_default_double(settings, "highlight_r", 0.98);
    obs_data_set_default_double(settings, "highlight_g", 0.92);
    obs_data_set_default_double(settings, "highlight_b", 0.85);
    obs_data_set_default_double(settings, "split_tone_amount", 0.15);
    obs_data_set_default_string(settings, "lut_path", "");
    obs_data_set_default_double(settings, "lut_intensity", 0.75);
}

obs_properties_t *camStyleProperties(void *data) {
    auto *filter = static_cast<CamStyleFilter *>(data);
    obs_properties_t *props = obs_properties_create();

    obs_properties_add_button(
        props, "open_studio_btn",
        obs_module_text("Prop.OpenStudio"),
        onOpenStudioButtonClicked
    );

    if (filter) {
        double gpuMs = 0.0;
        double cpuMs = 0.0;
        {
            std::lock_guard<std::mutex> lock(g_filtersMutex);
            gpuMs = filter->smoothedGpuMs;
            cpuMs = filter->smoothedCpuMs;
        }
        QString perfText = QString("GPU: %1 ms/frame  |  CPU: %2 ms/frame")
                               .arg(QString::number(gpuMs, 'f', 2), QString::number(cpuMs, 'f', 2));
        obs_data_t *curSettings = obs_source_get_settings(filter->context);
        if (curSettings) {
            obs_data_set_string(curSettings, "perf_info", perfText.toUtf8().constData());
            obs_data_release(curSettings);
        }
        obs_properties_add_text(props, "perf_info", obs_module_text("Prop.PerfInfo"), OBS_TEXT_INFO);
    }

    obs_property_t *presetProp = obs_properties_add_list(
        props, "preset", obs_module_text("Prop.Preset"),
        OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_STRING
    );
    obs_property_list_add_string(presetProp, obs_module_text("Preset.Custom"), "custom");
    for (const auto &p : CamPresetManager::instance().getAllPresets()) {
        QString label = p.isAiGenerated ? QString("[IA] %1").arg(p.name) : p.name;
        obs_property_list_add_string(presetProp, label.toUtf8().constData(), p.id.toUtf8().constData());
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

    QString curLutPath;
    if (filter && filter->context) {
        obs_data_t *s = obs_source_get_settings(filter->context);
        if (s) {
            curLutPath = QString::fromUtf8(obs_data_get_string(s, "lut_path")).trimmed();
            obs_data_release(s);
        }
    }
    obs_property_t *lutProp = obs_properties_add_list(
        props, "lut_path", obs_module_text("Prop.LutPath"),
        OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_STRING
    );
    populateLutPropertyList(lutProp, curLutPath);
    obs_property_set_modified_callback(lutProp, onLutPathModified);
    obs_properties_add_button(props, "import_lut_btn", obs_module_text("Prop.ImportLut"), onImportLutButtonClicked);
    obs_properties_add_float_slider(props, "lut_intensity", obs_module_text("Prop.LutIntensity"), 0.0, 1.0, 0.01);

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

    uint64_t cpuStartNs = os_gettime_ns();

    filter->frameCounter++;
    bool sampleThisFrame = (filter->frameCounter % kSampleEveryFrames) == 0;
    int writeSlot = filter->timerSlot;
    int readSlot = (filter->timerSlot + 1) % kTimerRingSize;

    // Read GPU timer result from 30+ frames ago (already retired by GPU, zero stall)
    if (sampleThisFrame && filter->timerArmed[readSlot] && filter->gpuTimers[readSlot] && filter->gpuRanges[readSlot]) {
        bool disjoint = true;
        uint64_t freq = 0;
        uint64_t ticks = 0;
        if (gs_timer_range_get_data(filter->gpuRanges[readSlot], &disjoint, &freq) && !disjoint && freq > 0) {
            if (gs_timer_get_data(filter->gpuTimers[readSlot], &ticks)) {
                double ms = (static_cast<double>(ticks) * 1000.0) / static_cast<double>(freq);
                std::lock_guard<std::mutex> lock(g_filtersMutex);
                filter->smoothedGpuMs = (filter->smoothedGpuMs <= 0.0001)
                    ? ms
                    : (filter->smoothedGpuMs * 0.8 + ms * 0.2);
            }
        }
        filter->timerArmed[readSlot] = false;
    }

    if (sampleThisFrame && filter->gpuTimers[writeSlot] && filter->gpuRanges[writeSlot]) {
        gs_timer_range_begin(filter->gpuRanges[writeSlot]);
        gs_timer_begin(filter->gpuTimers[writeSlot]);
    }

    if (!obs_source_process_filter_begin(filter->context, GS_RGBA, OBS_ALLOW_DIRECT_RENDERING)) {
        if (sampleThisFrame && filter->gpuTimers[writeSlot] && filter->gpuRanges[writeSlot]) {
            gs_timer_end(filter->gpuTimers[writeSlot]);
            gs_timer_range_end(filter->gpuRanges[writeSlot]);
        }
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
    if (filter->paramLutTexture && filter->lutTexture) gs_effect_set_texture(filter->paramLutTexture, filter->lutTexture);
    if (filter->paramLutSize) gs_effect_set_float(filter->paramLutSize, filter->lutTexture ? filter->lutSize : 0.0f);
    if (filter->paramLutIntensity) gs_effect_set_float(filter->paramLutIntensity, filter->lutIntensity);

    obs_source_process_filter_end(filter->context, filter->effect, 0, 0);

    if (sampleThisFrame && filter->gpuTimers[writeSlot] && filter->gpuRanges[writeSlot]) {
        gs_timer_end(filter->gpuTimers[writeSlot]);
        gs_timer_range_end(filter->gpuRanges[writeSlot]);
        filter->timerArmed[writeSlot] = true;
        filter->timerSlot = (writeSlot + 1) % kTimerRingSize;
    }

    uint64_t cpuElapsedNs = os_gettime_ns() - cpuStartNs;
    double cpuMs = static_cast<double>(cpuElapsedNs) / 1000000.0;
    {
        std::lock_guard<std::mutex> lock(g_filtersMutex);
        filter->smoothedCpuMs = (filter->smoothedCpuMs <= 0.0001)
            ? cpuMs
            : (filter->smoothedCpuMs * 0.9 + cpuMs * 0.1);
    }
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

// ============================================================================
// Google Meet Beauty Filter Implementation
// ============================================================================

struct GoogleMeetBeautyFilter {
    obs_source_t *context = nullptr;
    gs_effect_t *effect = nullptr;

    gs_eparam_t *paramTexelSize = nullptr;
    gs_eparam_t *paramSkinSmoothing = nullptr;
    gs_eparam_t *paramFaceRelight = nullptr;
    gs_eparam_t *paramEyeEnhance = nullptr;
    gs_eparam_t *paramSkinUniformity = nullptr;
    gs_eparam_t *paramBackgroundBlur = nullptr;

    gs_timer_t *gpuTimers[kTimerRingSize] = {};
    gs_timer_range_t *gpuRanges[kTimerRingSize] = {};
    bool timerArmed[kTimerRingSize] = {};
    int timerSlot = 0;
    int frameCounter = 0;
    double smoothedGpuMs = 0.0;
    double smoothedCpuMs = 0.0;

    float skinSmoothing = 0.42f;
    float faceRelight = 0.35f;
    float eyeEnhance = 0.25f;
    float skinUniformity = 0.30f;
    float backgroundBlur = 0.12f;
};

std::vector<GoogleMeetBeautyFilter *> g_gmb_activeFilters;

const char *googleMeetBeautyGetName(void *) {
    return obs_module_text("Filter.GoogleMeetBeautyName");
}

void googleMeetBeautyUpdate(void *data, obs_data_t *settings) {
    auto *filter = static_cast<GoogleMeetBeautyFilter *>(data);
    std::lock_guard<std::mutex> lock(g_filtersMutex);
    filter->skinSmoothing = static_cast<float>(obs_data_get_double(settings, "skin_smoothing"));
    filter->faceRelight = static_cast<float>(obs_data_get_double(settings, "face_relight"));
    filter->eyeEnhance = static_cast<float>(obs_data_get_double(settings, "eye_enhance"));
    filter->skinUniformity = static_cast<float>(obs_data_get_double(settings, "skin_uniformity"));
    filter->backgroundBlur = static_cast<float>(obs_data_get_double(settings, "background_blur"));
}

void *googleMeetBeautyCreate(obs_data_t *settings, obs_source_t *source) {
    auto *filter = new GoogleMeetBeautyFilter();
    filter->context = source;

    char *effectPath = obs_module_file("effects/steamify_cam_google_meet_beauty.effect");
    if (effectPath) {
        obs_enter_graphics();
        filter->effect = gs_effect_create_from_file(effectPath, nullptr);
        for (int i = 0; i < kTimerRingSize; ++i) {
            filter->gpuTimers[i] = gs_timer_create();
            filter->gpuRanges[i] = gs_timer_range_create();
            filter->timerArmed[i] = false;
        }
        obs_leave_graphics();
        bfree(effectPath);
    }

    if (filter->effect) {
        filter->paramTexelSize = gs_effect_get_param_by_name(filter->effect, "texel_size");
        filter->paramSkinSmoothing = gs_effect_get_param_by_name(filter->effect, "skin_smoothing");
        filter->paramFaceRelight = gs_effect_get_param_by_name(filter->effect, "face_relight");
        filter->paramEyeEnhance = gs_effect_get_param_by_name(filter->effect, "eye_enhance");
        filter->paramSkinUniformity = gs_effect_get_param_by_name(filter->effect, "skin_uniformity");
        filter->paramBackgroundBlur = gs_effect_get_param_by_name(filter->effect, "background_blur");
    } else {
        blog(LOG_ERROR, "[steamify-cam] Failed to load effects/steamify_cam_google_meet_beauty.effect");
    }

    {
        std::lock_guard<std::mutex> lock(g_filtersMutex);
        g_gmb_activeFilters.push_back(filter);
    }

    googleMeetBeautyUpdate(filter, settings);
    return filter;
}

void googleMeetBeautyDestroy(void *data) {
    auto *filter = static_cast<GoogleMeetBeautyFilter *>(data);
    if (!filter) return;

    {
        std::lock_guard<std::mutex> lock(g_filtersMutex);
        g_gmb_activeFilters.erase(
            std::remove(g_gmb_activeFilters.begin(), g_gmb_activeFilters.end(), filter),
            g_gmb_activeFilters.end()
        );
    }

    obs_enter_graphics();
    if (filter->effect) {
        gs_effect_destroy(filter->effect);
    }
    for (int i = 0; i < kTimerRingSize; ++i) {
        if (filter->gpuTimers[i]) gs_timer_destroy(filter->gpuTimers[i]);
        if (filter->gpuRanges[i]) gs_timer_range_destroy(filter->gpuRanges[i]);
    }
    obs_leave_graphics();

    delete filter;
}

void googleMeetBeautyDefaults(obs_data_t *settings) {
    obs_data_set_default_double(settings, "skin_smoothing", 0.42);
    obs_data_set_default_double(settings, "face_relight", 0.35);
    obs_data_set_default_double(settings, "eye_enhance", 0.25);
    obs_data_set_default_double(settings, "skin_uniformity", 0.30);
    obs_data_set_default_double(settings, "background_blur", 0.12);
}

obs_properties_t *googleMeetBeautyProperties(void *data) {
    auto *filter = static_cast<GoogleMeetBeautyFilter *>(data);
    obs_properties_t *props = obs_properties_create();

    if (filter) {
        double gpuMs = 0.0;
        double cpuMs = 0.0;
        {
            std::lock_guard<std::mutex> lock(g_filtersMutex);
            gpuMs = filter->smoothedGpuMs;
            cpuMs = filter->smoothedCpuMs;
        }
        QString perfText = QString("GPU: %1 ms/frame  |  CPU: %2 ms/frame")
                               .arg(QString::number(gpuMs, 'f', 2), QString::number(cpuMs, 'f', 2));
        obs_data_t *curSettings = obs_source_get_settings(filter->context);
        if (curSettings) {
            obs_data_set_string(curSettings, "perf_info", perfText.toUtf8().constData());
            obs_data_release(curSettings);
        }
        obs_properties_add_text(props, "perf_info", obs_module_text("Prop.PerfInfo"), OBS_TEXT_INFO);
    }

    obs_properties_add_float_slider(props, "skin_smoothing", obs_module_text("Prop.SkinSmoothing"), 0.0, 1.0, 0.01);
    obs_properties_add_float_slider(props, "face_relight", obs_module_text("Prop.FaceRelight"), 0.0, 1.0, 0.01);
    obs_properties_add_float_slider(props, "eye_enhance", obs_module_text("Prop.EyeEnhance"), 0.0, 1.0, 0.01);
    obs_properties_add_float_slider(props, "skin_uniformity", obs_module_text("Prop.SkinUniformity"), 0.0, 1.0, 0.01);
    obs_properties_add_float_slider(props, "background_blur", obs_module_text("Prop.BackgroundBlur"), 0.0, 1.0, 0.01);

    return props;
}

void googleMeetBeautyVideoRender(void *data, gs_effect_t *) {
    auto *filter = static_cast<GoogleMeetBeautyFilter *>(data);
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

    uint64_t cpuStartNs = os_gettime_ns();

    filter->frameCounter++;
    bool sampleThisFrame = (filter->frameCounter % kSampleEveryFrames) == 0;
    int writeSlot = filter->timerSlot;
    int readSlot = (filter->timerSlot + 1) % kTimerRingSize;

    if (sampleThisFrame && filter->timerArmed[readSlot] && filter->gpuTimers[readSlot] && filter->gpuRanges[readSlot]) {
        bool disjoint = true;
        uint64_t freq = 0;
        uint64_t ticks = 0;
        if (gs_timer_range_get_data(filter->gpuRanges[readSlot], &disjoint, &freq) && !disjoint && freq > 0) {
            if (gs_timer_get_data(filter->gpuTimers[readSlot], &ticks)) {
                double ms = (static_cast<double>(ticks) * 1000.0) / static_cast<double>(freq);
                std::lock_guard<std::mutex> lock(g_filtersMutex);
                filter->smoothedGpuMs = (filter->smoothedGpuMs <= 0.0001)
                    ? ms
                    : (filter->smoothedGpuMs * 0.8 + ms * 0.2);
            }
        }
        filter->timerArmed[readSlot] = false;
    }

    if (sampleThisFrame && filter->gpuTimers[writeSlot] && filter->gpuRanges[writeSlot]) {
        gs_timer_range_begin(filter->gpuRanges[writeSlot]);
        gs_timer_begin(filter->gpuTimers[writeSlot]);
    }

    if (!obs_source_process_filter_begin(filter->context, GS_RGBA, OBS_ALLOW_DIRECT_RENDERING)) {
        if (sampleThisFrame && filter->gpuTimers[writeSlot] && filter->gpuRanges[writeSlot]) {
            gs_timer_end(filter->gpuTimers[writeSlot]);
            gs_timer_range_end(filter->gpuRanges[writeSlot]);
        }
        return;
    }

    vec2 texel = {1.0f / static_cast<float>(width), 1.0f / static_cast<float>(height)};
    if (filter->paramTexelSize) gs_effect_set_vec2(filter->paramTexelSize, &texel);
    if (filter->paramSkinSmoothing) gs_effect_set_float(filter->paramSkinSmoothing, filter->skinSmoothing);
    if (filter->paramFaceRelight) gs_effect_set_float(filter->paramFaceRelight, filter->faceRelight);
    if (filter->paramEyeEnhance) gs_effect_set_float(filter->paramEyeEnhance, filter->eyeEnhance);
    if (filter->paramSkinUniformity) gs_effect_set_float(filter->paramSkinUniformity, filter->skinUniformity);
    if (filter->paramBackgroundBlur) gs_effect_set_float(filter->paramBackgroundBlur, filter->backgroundBlur);

    obs_source_process_filter_end(filter->context, filter->effect, 0, 0);

    if (sampleThisFrame && filter->gpuTimers[writeSlot] && filter->gpuRanges[writeSlot]) {
        gs_timer_end(filter->gpuTimers[writeSlot]);
        gs_timer_range_end(filter->gpuRanges[writeSlot]);
        filter->timerArmed[writeSlot] = true;
        filter->timerSlot = (writeSlot + 1) % kTimerRingSize;
    }

    uint64_t cpuElapsedNs = os_gettime_ns() - cpuStartNs;
    double cpuMs = static_cast<double>(cpuElapsedNs) / 1000000.0;
    {
        std::lock_guard<std::mutex> lock(g_filtersMutex);
        filter->smoothedCpuMs = (filter->smoothedCpuMs <= 0.0001)
            ? cpuMs
            : (filter->smoothedCpuMs * 0.9 + cpuMs * 0.1);
    }
}

obs_source_info createGoogleMeetBeautySourceInfo() {
    obs_source_info info = {};
    info.id = "steamify_cam_google_meet_beauty";
    info.type = OBS_SOURCE_TYPE_FILTER;
    info.output_flags = OBS_SOURCE_VIDEO;
    info.get_name = googleMeetBeautyGetName;
    info.create = googleMeetBeautyCreate;
    info.destroy = googleMeetBeautyDestroy;
    info.get_defaults = googleMeetBeautyDefaults;
    info.get_properties = googleMeetBeautyProperties;
    info.update = googleMeetBeautyUpdate;
    info.video_render = googleMeetBeautyVideoRender;
    return info;
}

} // namespace

void registerCamFilters() {
    obs_source_info styleInfo = createCamStyleSourceInfo();
    obs_register_source(&styleInfo);
    
    obs_source_info gmbInfo = createGoogleMeetBeautySourceInfo();
    obs_register_source(&gmbInfo);
}

void setOpenStudioCallback(std::function<void(obs_source_t *targetFilter)> cb) {
    std::lock_guard<std::mutex> lock(g_filtersMutex);
    g_openStudioCb = std::move(cb);
}

void openStudioForFilter(obs_source_t *targetFilter) {
    std::function<void(obs_source_t *)> cb;
    {
        std::lock_guard<std::mutex> lock(g_filtersMutex);
        cb = g_openStudioCb;
    }
    if (cb) {
        cb(targetFilter);
    }
}

QList<CamFilterInstanceInfo> getActiveCamFilters() {
    QList<CamFilterInstanceInfo> list;
    std::lock_guard<std::mutex> lock(g_filtersMutex);
    for (CamStyleFilter *f : g_activeFilters) {
        if (!f || !f->context) continue;
        CamFilterInstanceInfo info;
        info.filterSource = f->context;
        const char *fName = obs_source_get_name(f->context);
        info.filterName = fName ? QString::fromUtf8(fName) : QString("Steamify Cam");
        obs_source_t *parent = obs_filter_get_parent(f->context);
        const char *pName = parent ? obs_source_get_name(parent) : nullptr;
        info.parentName = pName ? QString::fromUtf8(pName) : QString("Fonte");
        info.presetId = f->presetId;
        info.gpuMs = f->smoothedGpuMs;
        info.cpuMs = f->smoothedCpuMs;
        list.append(info);
    }
    return list;
}

QStringList getVideoSourceNames() {
    QStringList names;
    obs_enum_sources([](void *param, obs_source_t *src) -> bool {
        auto *out = static_cast<QStringList *>(param);
        if (src && obs_source_get_type(src) == OBS_SOURCE_TYPE_INPUT) {
            uint32_t flags = obs_source_get_output_flags(src);
            if ((flags & OBS_SOURCE_VIDEO) != 0) {
                const char *n = obs_source_get_name(src);
                if (n && *n) {
                    out->append(QString::fromUtf8(n));
                }
            }
        }
        return true;
    }, &names);
    return names;
}

obs_source_t *addCamFilterToSource(const QString &sourceName, const QString &filterName) {
    if (sourceName.trimmed().isEmpty()) return nullptr;
    obs_source_t *src = obs_get_source_by_name(sourceName.toUtf8().constData());
    if (!src) return nullptr;

    QString fName = filterName.trimmed().isEmpty() ? QString("Steamify Cam — Visual & Cor") : filterName.trimmed();
    obs_source_t *flt = obs_source_create("steamify_cam_style_filter", fName.toUtf8().constData(), nullptr, nullptr);
    if (flt) {
        obs_source_filter_add(src, flt);
        obs_source_release(flt);
    }
    obs_source_release(src);
    return flt;
}

bool applyStyleToCamFilter(obs_source_t *filterSource, const CamStyleParams &params) {
    if (!filterSource) return false;
    {
        std::lock_guard<std::mutex> lock(g_filtersMutex);
        bool found = false;
        for (CamStyleFilter *f : g_activeFilters) {
            if (f && f->context == filterSource) {
                found = true;
                break;
            }
        }
        if (!found) return false;
    }

    obs_data_t *settings = obs_source_get_settings(filterSource);
    if (!settings) return false;

    applyPresetToObsData(settings, params);
    obs_source_update(filterSource, settings);
    obs_data_release(settings);
    return true;
}

CamStyleParams readStyleFromCamFilter(obs_source_t *filterSource) {
    CamStyleParams p;
    if (!filterSource) return p;

    obs_data_t *settings = obs_source_get_settings(filterSource);
    if (!settings) return p;

    p.id = QString::fromUtf8(obs_data_get_string(settings, "preset"));
    p.brightness = obs_data_get_double(settings, "brightness");
    p.contrast = obs_data_get_double(settings, "contrast");
    p.saturation = obs_data_get_double(settings, "saturation");
    p.temperature = obs_data_get_double(settings, "temperature");
    p.tint = obs_data_get_double(settings, "tint");
    p.skinSmooth = obs_data_get_double(settings, "skin_smooth");
    p.glow = obs_data_get_double(settings, "glow_amount");
    p.vignette = obs_data_get_double(settings, "vignette_amount");
    p.grain = obs_data_get_double(settings, "grain_amount");
    p.shadowR = obs_data_get_double(settings, "shadow_r");
    p.shadowG = obs_data_get_double(settings, "shadow_g");
    p.shadowB = obs_data_get_double(settings, "shadow_b");
    p.highlightR = obs_data_get_double(settings, "highlight_r");
    p.highlightG = obs_data_get_double(settings, "highlight_g");
    p.highlightB = obs_data_get_double(settings, "highlight_b");
    p.splitTone = obs_data_get_double(settings, "split_tone_amount");
    p.lutPath = QString::fromUtf8(obs_data_get_string(settings, "lut_path"));
    p.lutIntensity = obs_data_get_double(settings, "lut_intensity");
    obs_data_release(settings);
    p.clamp();
    return p;
}

} // namespace SteamifyCam
