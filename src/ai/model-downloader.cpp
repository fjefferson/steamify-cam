#include "model-downloader.hpp"
#include <QStandardPaths>
#include <QDir>
#include <QCryptographicHash>
#include <QFile>
#include <QDebug>
#include <QCoreApplication>

namespace SteamifyCam {

ModelDownloader &ModelDownloader::instance() {
    static ModelDownloader inst;
    return inst;
}

ModelDownloader::ModelDownloader() : QObject() {
    // Definir diretório de cache padrão
    QString appDataPath = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    cacheDir = QDir(appDataPath).filePath("steamify-cam/models");

    initializeModelRegistry();
    ensureCacheDirectoryExists();
}

ModelDownloader::~ModelDownloader() = default;

void ModelDownloader::initializeModelRegistry() {
    // Registrar modelo RobustVideoMatting (segmentação)
    modelRegistry.insert(ModelType::RobustVideoMatting, {
        ModelType::RobustVideoMatting,
        "RobustVideoMatting",
        "1.0.0",
        ROBUST_VIDEO_MATTING_URL,
        ROBUST_VIDEO_MATTING_SHA256,
        ROBUST_VIDEO_MATTING_SIZE,
        "Segmentação de pessoa em tempo real sem chroma key"
    });

    // Registrar modelo YOLOv8-Face (detecção de rosto)
    modelRegistry.insert(ModelType::YoloV8Face, {
        ModelType::YoloV8Face,
        "YOLOv8-Face (Nano)",
        "1.0.0",
        YOLOV8_FACE_URL,
        YOLOV8_FACE_SHA256,
        YOLOV8_FACE_SIZE,
        "Detecção de rosto para auto-framing e face mesh"
    });

    // Registrar modelo SelfieSegmentation (alternativa leve)
    modelRegistry.insert(ModelType::SelfieSegmentation, {
        ModelType::SelfieSegmentation,
        "MediaPipe Selfie Segmentation",
        "1.0.0",
        "https://github.com/google/mediapipe/releases/download/v0.8.0/selfie_segmentation.onnx",
        "0000000000000000000000000000000000000000000000000000000000000000", // TODO
        30 * 1024 * 1024,  // ~30MB
        "Segmentação leve baseada em MediaPipe"
    });

    qDebug() << "[ModelDownloader] Registro de modelos inicializado com"
             << modelRegistry.size() << "modelos";
}

bool ModelDownloader::ensureCacheDirectoryExists() {
    QDir dir(cacheDir);
    if (!dir.exists()) {
        bool created = dir.mkpath(".");
        if (created) {
            qDebug() << "[ModelDownloader] Diretório de cache criado:" << cacheDir;
        } else {
            qWarning() << "[ModelDownloader] Falha ao criar diretório de cache:" << cacheDir;
            return false;
        }
    }
    return true;
}

void ModelDownloader::setCacheDirectory(const QString &path) {
    cacheDir = path;
    ensureCacheDirectoryExists();
    qDebug() << "[ModelDownloader] Diretório de cache alterado para:" << cacheDir;
}

QString ModelDownloader::getModelFilename(ModelType type) const {
    switch (type) {
        case ModelType::RobustVideoMatting:
            return "rvm_mobilenetv3_fp32.onnx";
        case ModelType::YoloV8Face:
            return "yolov8n-face.onnx";
        case ModelType::SelfieSegmentation:
            return "selfie_segmentation.onnx";
        case ModelType::MediapipeFaceMesh:
            return "face_landmarker_v2_with_blendshapes.onnx";
        default:
            return "unknown.onnx";
    }
}

bool ModelDownloader::isModelCached(ModelType type) const {
    QString modelPath = getModelPath(type);
    if (modelPath.isEmpty()) {
        return false;
    }
    
    QFile file(modelPath);
    bool exists = file.exists();
    
    if (exists) {
        qDebug() << "[ModelDownloader]" << getModelInfo(type).name << "está em cache";
    }
    
    return exists;
}

bool ModelDownloader::isModelDownloading(ModelType type) const {
    return downloadingStatus.value(type, false);
}

QString ModelDownloader::getModelPath(ModelType type) const {
    if (!modelRegistry.contains(type)) {
        return "";
    }
    
    QString filename = getModelFilename(type);
    return QDir(cacheDir).filePath(filename);
}

ModelDownloader::ModelInfo ModelDownloader::getModelInfo(ModelType type) const {
    return modelRegistry.value(type, ModelInfo{});
}

void ModelDownloader::downloadModel(ModelType type, std::function<void(bool success, const QString &error)> callback) {
    if (!modelRegistry.contains(type)) {
        if (callback) {
            callback(false, "Tipo de modelo desconhecido");
        }
        return;
    }

    if (isModelCached(type)) {
        qDebug() << "[ModelDownloader]" << getModelInfo(type).name << "já está em cache";
        if (callback) {
            callback(true, "");
        }
        return;
    }

    // TODO: Implementar download real com QNetworkAccessManager
    // Por enquanto, apenas logar a intenção
    qInfo() << "[ModelDownloader] Download de" << getModelInfo(type).name << "seria iniciado aqui";
    
    emit downloadStarted(type);
    downloadingStatus.insert(type, true);

    // Simular download (será implementado com rede real)
    QTimer::singleShot(1000, this, [this, type, callback]() {
        downloadingStatus.insert(type, false);
        emit downloadCompleted(type, false, "Download não implementado (TODO)");
        if (callback) {
            callback(false, "Download não implementado nesta fase");
        }
    });
}

void ModelDownloader::downloadModelAsync(ModelType type) {
    downloadModel(type, nullptr);
}

void ModelDownloader::cancelDownload(ModelType type) {
    if (isModelDownloading(type)) {
        downloadingStatus.insert(type, false);
        qDebug() << "[ModelDownloader] Download cancelado para" << getModelInfo(type).name;
    }
}

void ModelDownloader::clearCache() {
    QDir dir(cacheDir);
    if (dir.exists()) {
        dir.removeRecursively();
        ensureCacheDirectoryExists();
        qDebug() << "[ModelDownloader] Cache limpo";
    }
}

void ModelDownloader::clearModel(ModelType type) {
    QString path = getModelPath(type);
    if (!path.isEmpty() && QFile::exists(path)) {
        QFile::remove(path);
        qDebug() << "[ModelDownloader] Modelo removido:" << path;
    }
}

bool ModelDownloader::validateModelIntegrity(const QString &modelPath, const QString &expectedSha256) {
    if (!QFile::exists(modelPath)) {
        return false;
    }

    QFile file(modelPath);
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }

    QCryptographicHash hash(QCryptographicHash::Sha256);
    while (!file.atEnd()) {
        hash.addData(file.read(8192));
    }
    file.close();

    QString computedSha256 = QString::fromLatin1(hash.result().toHex());
    bool isValid = computedSha256 == expectedSha256;

    qDebug() << "[ModelDownloader] Validação de" << modelPath
             << (isValid ? "✓" : "✗");

    return isValid;
}

} // namespace SteamifyCam
