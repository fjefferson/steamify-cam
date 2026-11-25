#pragma once

#include <QString>
#include <QObject>
#include <QMap>
#include <functional>
#include <filesystem>

namespace SteamifyCam {

/**
 * @class ModelDownloader
 * @brief Gerenciador de download e cache de modelos ONNX
 * 
 * Responsabilidades:
 * - Download automático de modelos pré-treinados
 * - Validação de integridade (SHA256)
 * - Armazenamento em cache local
 * - Suporte a resumo de downloads interrompidos
 * - Logging de progresso
 */
class ModelDownloader : public QObject {
    Q_OBJECT

public:
    enum class ModelType {
        RobustVideoMatting,     // Segmentação de fundo
        SelfieSegmentation,     // Alternativa leve de segmentação
        YoloV8Face,             // Detecção de rosto para auto-framing
        MediapipeFaceMesh       // 468 pontos de rosto (v0.4.0)
    };

    struct ModelInfo {
        ModelType type;
        QString name;
        QString version;
        QString url;
        QString sha256;
        size_t sizeBytes = 0;
        QString description;
    };

    static ModelDownloader &instance();

    // Configuração de cache
    void setCacheDirectory(const QString &path);
    QString getCacheDirectory() const { return cacheDir; }

    // Status de modelos
    bool isModelCached(ModelType type) const;
    bool isModelDownloading(ModelType type) const;
    QString getModelPath(ModelType type) const;
    ModelInfo getModelInfo(ModelType type) const;

    // Download
    void downloadModel(ModelType type, std::function<void(bool success, const QString &error)> callback);
    void downloadModelAsync(ModelType type);
    void cancelDownload(ModelType type);

    // Limpeza
    void clearCache();
    void clearModel(ModelType type);

    // Validation
    static bool validateModelIntegrity(const QString &modelPath, const QString &expectedSha256);

signals:
    void downloadStarted(ModelDownloader::ModelType type);
    void downloadProgress(ModelDownloader::ModelType type, qint64 bytesReceived, qint64 bytesTotal);
    void downloadCompleted(ModelDownloader::ModelType type, bool success, const QString &error);

private:
    ModelDownloader();
    ~ModelDownloader() override;
    ModelDownloader(const ModelDownloader &) = delete;
    ModelDownloader &operator=(const ModelDownloader &) = delete;

    void initializeModelRegistry();
    QString getModelFilename(ModelType type) const;
    bool ensureCacheDirectoryExists();

    QMap<ModelType, ModelInfo> modelRegistry;
    QMap<ModelType, bool> downloadingStatus;
    QString cacheDir;

    // Configuração padrão de modelos (versão fixa para v0.3.0)
    static constexpr const char *ROBUST_VIDEO_MATTING_URL = 
        "https://github.com/steamify/steamify-models/releases/download/v1.0/rvm_mobilenetv3_fp32.onnx";
    static constexpr const char *ROBUST_VIDEO_MATTING_SHA256 = 
        "0000000000000000000000000000000000000000000000000000000000000000"; // TODO: Real hash
    static constexpr size_t ROBUST_VIDEO_MATTING_SIZE = 120 * 1024 * 1024; // ~120MB

    static constexpr const char *YOLOV8_FACE_URL = 
        "https://github.com/steamify/steamify-models/releases/download/v1.0/yolov8n-face.onnx";
    static constexpr const char *YOLOV8_FACE_SHA256 = 
        "0000000000000000000000000000000000000000000000000000000000000000"; // TODO: Real hash
    static constexpr size_t YOLOV8_FACE_SIZE = 5 * 1024 * 1024; // ~5MB
};

} // namespace SteamifyCam
