#pragma once

#include <QObject>
#include <QString>
#include <QList>
#include <QJsonObject>

namespace SteamifyCam {

struct CamStyleParams {
    QString id;
    QString name;
    QString description;
    QString promptUsed;
    bool isBuiltIn = false;
    bool isAiGenerated = false;

    double brightness = 0.0;       // -0.5 .. 0.5
    double contrast = 1.0;         //  0.5 .. 2.0
    double saturation = 1.0;       //  0.0 .. 2.0
    double temperature = 0.0;      // -1.0 .. 1.0
    double tint = 0.0;             // -1.0 .. 1.0
    double skinSmooth = 0.0;       //  0.0 .. 1.0
    double glow = 0.0;             //  0.0 .. 1.0
    double vignette = 0.0;         //  0.0 .. 1.0
    double grain = 0.0;            //  0.0 .. 1.0
    double shadowR = 0.5;          //  0.0 .. 1.0
    double shadowG = 0.5;          //  0.0 .. 1.0
    double shadowB = 0.5;          //  0.0 .. 1.0
    double highlightR = 0.5;       //  0.0 .. 1.0
    double highlightG = 0.5;       //  0.0 .. 1.0
    double highlightB = 0.5;       //  0.0 .. 1.0
    double splitTone = 0.0;        //  0.0 .. 1.0
    QString lutPath;               //  Caminho do arquivo .cube (opcional)
    double lutIntensity = 0.75;    //  0.0 .. 1.0

    void clamp();
    QJsonObject toJson() const;
    static CamStyleParams fromJson(const QJsonObject &obj);
};

QString steamifyCamConfigDir();
QString steamifyCamConfigPath(const QString &filename);

class CamPresetManager : public QObject {
    Q_OBJECT

public:
    static CamPresetManager &instance();

    void initialize();
    QList<CamStyleParams> getAllPresets() const;
    QList<CamStyleParams> getBuiltInPresets() const;
    QList<CamStyleParams> getCustomPresets() const;
    const CamStyleParams *findById(const QString &id) const;

    void addOrUpdateCustomPreset(const CamStyleParams &preset);
    bool deleteCustomPreset(const QString &id);

    bool exportPresetToFile(const CamStyleParams &preset, const QString &filePath) const;
    bool importPresetFromFile(const QString &filePath, CamStyleParams &outPreset, QString &errMsg);

signals:
    void presetsChanged();

private:
    CamPresetManager() = default;
    ~CamPresetManager() override = default;
    CamPresetManager(const CamPresetManager &) = delete;
    CamPresetManager &operator=(const CamPresetManager &) = delete;

    void loadCustomPresets();
    void saveCustomPresets() const;

    QList<CamStyleParams> builtInPresets;
    QList<CamStyleParams> customPresets;
    bool initialized = false;
};

} // namespace SteamifyCam
