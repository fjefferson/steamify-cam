#include <obs-module.h>
#include <obs-frontend-api.h>
#include <QMainWindow>
#include <QMetaObject>
#include <QPointer>
#include "filters/cam-filter.hpp"
#include "presets/cam-presets.hpp"
#include "ui/cam-studio-dialog.hpp"
#include "version.hpp"

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("steamify-cam", "pt-BR")

MODULE_EXPORT const char *obs_module_description(void) {
    return "Steamify Cam para OBS Studio - Filtros de webcam estilo Instagram, efeitos empilháveis e IA em tempo real na GPU.";
}

MODULE_EXPORT const char *obs_module_name(void) {
    return STEAMIFY_CAM_NAME;
}

static QPointer<SteamifyCam::CamStudioDialog> g_studioDialog;

static void showStudioDialogOnUiThread(obs_source_t *targetFilter) {
    auto *mainWin = static_cast<QMainWindow *>(obs_frontend_get_main_window());
    if (!g_studioDialog) {
        g_studioDialog = new SteamifyCam::CamStudioDialog(targetFilter, mainWin);
        g_studioDialog->setAttribute(Qt::WA_DeleteOnClose);
    } else {
        g_studioDialog->selectTargetFilter(targetFilter);
    }
    g_studioDialog->show();
    g_studioDialog->raise();
    g_studioDialog->activateWindow();
}

static void onToolsMenuStudioClicked(void *) {
    showStudioDialogOnUiThread(nullptr);
}

bool obs_module_load(void) {
    blog(LOG_INFO, "[steamify-cam] Inicializando Steamify Cam %s...", STEAMIFY_CAM_VERSION_DISPLAY);

    SteamifyCam::CamPresetManager::instance().initialize();
    SteamifyCam::setOpenStudioCallback([](obs_source_t *targetFilter) {
        auto *mainWin = static_cast<QMainWindow *>(obs_frontend_get_main_window());
        if (mainWin) {
            QMetaObject::invokeMethod(mainWin, [targetFilter]() {
                showStudioDialogOnUiThread(targetFilter);
            }, Qt::QueuedConnection);
        }
    });

    SteamifyCam::registerCamFilters();
    obs_frontend_add_tools_menu_item(obs_module_text("Menu.OpenStudio"), onToolsMenuStudioClicked, nullptr);

    blog(LOG_INFO, "[steamify-cam] Filtros e Estúdio IA registrados com sucesso.");
    return true;
}

void obs_module_unload(void) {
    SteamifyCam::setOpenStudioCallback(nullptr);
    if (g_studioDialog) {
        g_studioDialog->close();
        g_studioDialog = nullptr;
    }
    blog(LOG_INFO, "[steamify-cam] Plugin descarregado.");
}
