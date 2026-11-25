#pragma once

#include <QString>
#include <QList>
#include <functional>
#include "../presets/cam-presets.hpp"

struct obs_source;
typedef struct obs_source obs_source_t;

namespace SteamifyCam {

struct CamFilterInstanceInfo {
    obs_source_t *filterSource = nullptr;
    QString filterName;
    QString parentName;
    QString presetId;
    double gpuMs = 0.0;
    double cpuMs = 0.0;
};

void registerCamFilters();
void setOpenStudioCallback(std::function<void(obs_source_t *targetFilter)> cb);
void openStudioForFilter(obs_source_t *targetFilter = nullptr);

QList<CamFilterInstanceInfo> getActiveCamFilters();
QStringList getVideoSourceNames();
obs_source_t *addCamFilterToSource(const QString &sourceName, const QString &filterName);
bool applyStyleToCamFilter(obs_source_t *filterSource, const CamStyleParams &params);
CamStyleParams readStyleFromCamFilter(obs_source_t *filterSource);

} // namespace SteamifyCam
