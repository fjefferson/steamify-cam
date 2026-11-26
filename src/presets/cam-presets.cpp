#include "cam-presets.hpp"
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QStandardPaths>
#include <QUuid>
#include <algorithm>

namespace SteamifyCam {

static double clampVal(double v, double lo, double hi) {
    return std::max(lo, std::min(hi, v));
}

QString steamifyCamConfigDir() {
    QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir dir(base);
    if (!base.endsWith("obs-studio", Qt::CaseInsensitive)) {
#ifdef _WIN32
        dir = QDir(QDir::homePath() + "/AppData/Roaming/obs-studio");
#elif defined(__APPLE__)
        dir = QDir(QDir::homePath() + "/Library/Application Support/obs-studio");
#else
        QString cfgHome = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
        dir = QDir((cfgHome.isEmpty() ? QDir::homePath() + "/.config" : cfgHome) + "/obs-studio");
#endif
    }
    QString pluginDir = dir.filePath("plugin_config/steamify-cam");
    QDir().mkpath(pluginDir);
    return pluginDir;
}

QString steamifyCamConfigPath(const QString &filename) {
    return QDir(steamifyCamConfigDir()).filePath(filename);
}

void CamStyleParams::clamp() {
    brightness = clampVal(brightness, -0.5, 0.5);
    contrast = clampVal(contrast, 0.5, 2.0);
    saturation = clampVal(saturation, 0.0, 2.0);
    temperature = clampVal(temperature, -1.0, 1.0);
    tint = clampVal(tint, -1.0, 1.0);
    skinSmooth = clampVal(skinSmooth, 0.0, 1.0);
    glow = clampVal(glow, 0.0, 1.0);
    vignette = clampVal(vignette, 0.0, 1.0);
    grain = clampVal(grain, 0.0, 1.0);
    shadowR = clampVal(shadowR, 0.0, 1.0);
    shadowG = clampVal(shadowG, 0.0, 1.0);
    shadowB = clampVal(shadowB, 0.0, 1.0);
    highlightR = clampVal(highlightR, 0.0, 1.0);
    highlightG = clampVal(highlightG, 0.0, 1.0);
    highlightB = clampVal(highlightB, 0.0, 1.0);
    splitTone = clampVal(splitTone, 0.0, 1.0);
    lutIntensity = clampVal(lutIntensity, 0.0, 1.0);
}

QJsonObject CamStyleParams::toJson() const {
    QJsonObject obj;
    obj["id"] = id;
    obj["name"] = name;
    obj["description"] = description;
    obj["prompt_used"] = promptUsed;
    obj["is_ai_generated"] = isAiGenerated;
    obj["brightness"] = brightness;
    obj["contrast"] = contrast;
    obj["saturation"] = saturation;
    obj["temperature"] = temperature;
    obj["tint"] = tint;
    obj["skin_smooth"] = skinSmooth;
    obj["glow_amount"] = glow;
    obj["vignette_amount"] = vignette;
    obj["grain_amount"] = grain;
    obj["shadow_r"] = shadowR;
    obj["shadow_g"] = shadowG;
    obj["shadow_b"] = shadowB;
    obj["highlight_r"] = highlightR;
    obj["highlight_g"] = highlightG;
    obj["highlight_b"] = highlightB;
    obj["split_tone_amount"] = splitTone;
    if (!lutPath.isEmpty()) obj["lut_path"] = lutPath;
    obj["lut_intensity"] = lutIntensity;
    return obj;
}

CamStyleParams CamStyleParams::fromJson(const QJsonObject &obj) {
    CamStyleParams p;
    p.id = obj["id"].toString();
    p.name = obj["name"].toString();
    p.description = obj["description"].toString();
    p.promptUsed = obj["prompt_used"].toString();
    p.isAiGenerated = obj["is_ai_generated"].toBool(false);
    p.brightness = obj["brightness"].toDouble(0.0);
    p.contrast = obj["contrast"].toDouble(1.0);
    p.saturation = obj["saturation"].toDouble(1.0);
    p.temperature = obj["temperature"].toDouble(0.0);
    p.tint = obj["tint"].toDouble(0.0);
    p.skinSmooth = obj["skin_smooth"].toDouble(0.0);
    p.glow = obj["glow_amount"].toDouble(0.0);
    p.vignette = obj["vignette_amount"].toDouble(0.0);
    p.grain = obj["grain_amount"].toDouble(0.0);
    p.shadowR = obj["shadow_r"].toDouble(0.5);
    p.shadowG = obj["shadow_g"].toDouble(0.5);
    p.shadowB = obj["shadow_b"].toDouble(0.5);
    p.highlightR = obj["highlight_r"].toDouble(0.5);
    p.highlightG = obj["highlight_g"].toDouble(0.5);
    p.highlightB = obj["highlight_b"].toDouble(0.5);
    p.splitTone = obj["split_tone_amount"].toDouble(0.0);
    p.lutPath = obj["lut_path"].toString();
    p.lutIntensity = obj["lut_intensity"].toDouble(0.75);
    p.clamp();
    return p;
}

CamPresetManager &CamPresetManager::instance() {
    static CamPresetManager inst;
    return inst;
}

void CamPresetManager::initialize() {
    if (initialized) return;
    initialized = true;

    builtInPresets = {
        {"natural_glow", "Natural Glow (Pele + Luz Suave)", "Suavização leve na pele e brilho natural de estúdio.", "", true, false,
         0.04, 1.06, 1.08, 0.08, 0.02, 0.45, 0.30, 0.15, 0.00, 0.50, 0.48, 0.52, 0.98, 0.92, 0.85, 0.15},
        {"golden_hour", "Golden Hour (Dourado Quente)", "Luz dourada aconchegante estilo pôr do sol.", "", true, false,
         0.05, 1.12, 1.18, 0.35, 0.06, 0.35, 0.40, 0.25, 0.05, 0.55, 0.35, 0.22, 1.00, 0.85, 0.55, 0.45},
        {"teal_orange", "Cinema (Teal & Orange)", "Contraste cinematográfico com sombras azuladas e pele quente.", "", true, false,
         0.00, 1.18, 1.12, -0.05, -0.02, 0.20, 0.15, 0.35, 0.08, 0.15, 0.55, 0.65, 1.00, 0.68, 0.35, 0.60},
        {"cyber_neon", "Cyber Neon (Roxo & Ciano)", "Visual futurista vibrante com tons neon roxo e ciano.", "", true, false,
         0.02, 1.24, 1.32, -0.22, 0.28, 0.25, 0.45, 0.45, 0.10, 0.45, 0.18, 0.85, 0.25, 0.92, 1.00, 0.65},
        {"bw_drama", "P&B Dramático", "Preto e branco de alto contraste com vinheta e grão clássico.", "", true, false,
         0.02, 1.35, 0.00, 0.00, 0.00, 0.20, 0.15, 0.55, 0.25, 0.50, 0.50, 0.50, 0.50, 0.50, 0.50, 0.00},
        {"retro_90s", "Retro Filme 90s", "Cores lavadas analógicas com grão suave nostálgico.", "", true, false,
         0.03, 0.94, 0.88, 0.16, -0.08, 0.15, 0.25, 0.40, 0.35, 0.32, 0.45, 0.35, 0.95, 0.88, 0.72, 0.35},
        {"horror_cold", "Terror / Sombrio", "Atmosfera tensa fria, escura e azulada para jogos de terror.", "", true, false,
         -0.06, 1.28, 0.65, -0.35, -0.10, 0.00, 0.10, 0.70, 0.30, 0.12, 0.26, 0.45, 0.65, 0.80, 0.95, 0.55},
    };

    loadCustomPresets();
}

QList<CamStyleParams> CamPresetManager::getAllPresets() const {
    QList<CamStyleParams> all = builtInPresets;
    all.append(customPresets);
    return all;
}

QList<CamStyleParams> CamPresetManager::getBuiltInPresets() const {
    return builtInPresets;
}

QList<CamStyleParams> CamPresetManager::getCustomPresets() const {
    return customPresets;
}

const CamStyleParams *CamPresetManager::findById(const QString &id) const {
    for (const auto &p : builtInPresets) {
        if (p.id == id) return &p;
    }
    for (const auto &p : customPresets) {
        if (p.id == id) return &p;
    }
    return nullptr;
}

void CamPresetManager::addOrUpdateCustomPreset(const CamStyleParams &preset) {
    CamStyleParams copy = preset;
    copy.isBuiltIn = false;
    copy.clamp();
    if (copy.id.isEmpty()) {
        copy.id = "custom_" + QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
    }
    if (copy.name.trimmed().isEmpty()) {
        copy.name = "Preset Personalizado";
    }

    for (int i = 0; i < customPresets.size(); ++i) {
        if (customPresets[i].id == copy.id) {
            customPresets[i] = copy;
            saveCustomPresets();
            emit presetsChanged();
            return;
        }
    }

    customPresets.prepend(copy);
    saveCustomPresets();
    emit presetsChanged();
}

bool CamPresetManager::deleteCustomPreset(const QString &id) {
    for (int i = 0; i < customPresets.size(); ++i) {
        if (customPresets[i].id == id) {
            customPresets.removeAt(i);
            saveCustomPresets();
            emit presetsChanged();
            return true;
        }
    }
    return false;
}

bool CamPresetManager::exportPresetToFile(const CamStyleParams &preset, const QString &filePath) const {
    QFile f(filePath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    QJsonObject obj = preset.toJson();
    obj["steamify_cam_preset_version"] = 1;
    f.write(QJsonDocument(obj).toJson(QJsonDocument::Indented));
    return true;
}

bool CamPresetManager::importPresetFromFile(const QString &filePath, CamStyleParams &outPreset, QString &errMsg) {
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) {
        errMsg = tr("Não foi possível abrir o arquivo.");
        return false;
    }
    QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) {
        errMsg = tr("Arquivo JSON inválido.");
        return false;
    }
    QJsonObject obj = doc.object();
    if (!obj.contains("contrast") && !obj.contains("brightness") && !obj.contains("name")) {
        errMsg = tr("Este arquivo não parece ser um preset válido do Steamify Cam.");
        return false;
    }
    outPreset = CamStyleParams::fromJson(obj);
    outPreset.id = "imp_" + QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
    outPreset.isBuiltIn = false;
    if (outPreset.name.trimmed().isEmpty()) {
        outPreset.name = tr("Preset Importado");
    }
    return true;
}

void CamPresetManager::loadCustomPresets() {
    customPresets.clear();
    QFile f(steamifyCamConfigPath("presets.json"));
    if (!f.open(QIODevice::ReadOnly)) return;

    QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isArray()) return;

    for (const QJsonValue &v : doc.array()) {
        if (v.isObject()) {
            CamStyleParams p = CamStyleParams::fromJson(v.toObject());
            p.isBuiltIn = false;
            if (!p.id.isEmpty()) {
                customPresets.append(p);
            }
        }
    }
}

void CamPresetManager::saveCustomPresets() const {
    QJsonArray arr;
    for (const auto &p : customPresets) {
        arr.append(p.toJson());
    }
    QFile f(steamifyCamConfigPath("presets.json"));
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(QJsonDocument(arr).toJson(QJsonDocument::Indented));
    }
}

} // namespace SteamifyCam
