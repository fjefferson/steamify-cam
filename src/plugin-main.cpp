#include <obs-module.h>
#include "filters/cam-filter.hpp"
#include "version.hpp"

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("steamify-cam", "pt-BR")

MODULE_EXPORT const char *obs_module_description(void) {
    return "Steamify Cam para OBS Studio - Filtros de webcam estilo Instagram, efeitos empilháveis e IA em tempo real na GPU.";
}

MODULE_EXPORT const char *obs_module_name(void) {
    return STEAMIFY_CAM_NAME;
}

bool obs_module_load(void) {
    blog(LOG_INFO, "[steamify-cam] Inicializando Steamify Cam %s...", STEAMIFY_CAM_VERSION_DISPLAY);
    SteamifyCam::registerCamFilters();
    blog(LOG_INFO, "[steamify-cam] Filtros registrados com sucesso.");
    return true;
}

void obs_module_unload(void) {
    blog(LOG_INFO, "[steamify-cam] Plugin descarregado.");
}
