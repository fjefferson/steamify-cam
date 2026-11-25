#pragma once

#include <QDialog>
#include <QComboBox>
#include <QListWidget>
#include <QLineEdit>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QTimer>
#include "../presets/cam-presets.hpp"
#include "../filters/cam-filter.hpp"

namespace SteamifyCam {

class CamStudioDialog : public QDialog {
    Q_OBJECT

public:
    explicit CamStudioDialog(obs_source_t *initialTarget = nullptr, QWidget *parent = nullptr);
    ~CamStudioDialog() override = default;

    void selectTargetFilter(obs_source_t *target);

private slots:
    void refreshTargetFilters();
    void onAddFilterToSourceClicked();
    void updatePerfBadge();
    void onTargetFilterChanged(int index);
    void onPresetItemSelected(int row);
    void onGenerateAiClicked();
    void onConfigureAiClicked();
    void onSavePresetClicked();
    void onImportPresetClicked();
    void onExportPresetClicked();
    void onDeletePresetClicked();
    void onApplyToFilterClicked();
    void onSliderChanged();
    void onLutComboChanged(int index);
    void onImportLutClicked();

private:
    void setupUi();
    void updateAiState();
    void reloadLutCombo(const QString &selectPath = QString());
    void reloadPresetsList(const QString &selectId = QString());
    void loadParamsIntoSliders(const CamStyleParams &p);
    CamStyleParams collectParamsFromSliders() const;
    obs_source_t *currentTargetFilter() const;
    void setSliderRowValue(QSlider *slider, QLabel *valLabel, double val, double minVal, double maxVal);
    double readSliderValue(QSlider *slider, double minVal, double maxVal) const;

    obs_source_t *preferredTarget = nullptr;
    bool updatingSliders = false;
    CamStyleParams currentParams;

    QComboBox *targetCombo = nullptr;
    QLabel *perfBadgeLabel = nullptr;
    QTimer *perfTimer = nullptr;

    QLineEdit *promptEdit = nullptr;
    QPushButton *generateAiBtn = nullptr;
    QPushButton *configAiBtn = nullptr;
    QList<QPushButton *> quickVibeChips;
    QLabel *aiProviderBadge = nullptr;
    QLabel *aiStatusLabel = nullptr;

    QListWidget *presetsList = nullptr;
    QPushButton *savePresetBtn = nullptr;
    QPushButton *importBtn = nullptr;
    QPushButton *exportBtn = nullptr;
    QPushButton *deleteBtn = nullptr;

    QLabel *presetTitleLabel = nullptr;
    QLabel *presetDescLabel = nullptr;
    QPushButton *applyBtn = nullptr;

    // Fine-tuning sliders (0..200 mapped to each range)
    QSlider *skinSlider = nullptr; QLabel *skinVal = nullptr;
    QSlider *glowSlider = nullptr; QLabel *glowVal = nullptr;
    QSlider *brightSlider = nullptr; QLabel *brightVal = nullptr;
    QSlider *contrastSlider = nullptr; QLabel *contrastVal = nullptr;
    QSlider *satSlider = nullptr; QLabel *satVal = nullptr;
    QSlider *tempSlider = nullptr; QLabel *tempVal = nullptr;
    QSlider *tintSlider = nullptr; QLabel *tintVal = nullptr;
    QSlider *vigSlider = nullptr; QLabel *vigVal = nullptr;
    QSlider *grainSlider = nullptr; QLabel *grainVal = nullptr;
    QSlider *splitSlider = nullptr; QLabel *splitVal = nullptr;

    QComboBox *lutCombo = nullptr;
    QPushButton *importLutBtn = nullptr;
    QSlider *lutIntensitySlider = nullptr;
    QLabel *lutIntensityVal = nullptr;
};

} // namespace SteamifyCam
