#include "ai-initializer.hpp"
#include <QDebug>

namespace SteamifyCam {

AiInitializer &AiInitializer::instance() {
    static AiInitializer inst;
    return inst;
}

bool AiInitializer::initialize() {
    if (initialized) {
        qDebug() << "[AiInitializer] Já inicializado";
        return true;
    }

    qInfo() << "═══════════════════════════════════════════";
    qInfo() << "🤖 Inicializando Infraestrutura de IA v0.3.0";
    qInfo() << "═══════════════════════════════════════════";

    // Passo 1: Inicializar ONNX Runtime + DirectML
    qDebug() << "\n[1/3] Inicializando ONNX Runtime + DirectML...";
    auto &onnxManager = OnnxManager::instance();
    if (!onnxManager.initialize()) {
        lastError = QString("ONNX Runtime: %1").arg(onnxManager.getLastError());
        qCritical() << lastError;
        return false;
    }
    qDebug() << "✓ ONNX Runtime inicializado com sucesso";
    qDebug() << "  Dispositivo:" << onnxManager.getDeviceDescription();

    // Passo 2: Configurar gerenciador de modelos
    qDebug() << "\n[2/3] Configurando gerenciador de modelos...";
    auto &downloader = ModelDownloader::instance();
    // Usar diretório padrão ou personalizado
    // downloader.setCacheDirectory("/caminho/customizado");
    qDebug() << "✓ Cache de modelos:" << downloader.getCacheDirectory();

    // Passo 3: Verificar modelos essenciais
    qDebug() << "\n[3/3] Verificando modelos essenciais...";
    
    if (!downloader.isModelCached(ModelDownloader::ModelType::RobustVideoMatting)) {
        qWarning() << "⚠ RobustVideoMatting não está em cache";
        qWarning() << "  Será baixado na primeira utilização do filtro";
    } else {
        qDebug() << "✓ RobustVideoMatting em cache";
    }

    if (!downloader.isModelCached(ModelDownloader::ModelType::YoloV8Face)) {
        qWarning() << "⚠ YOLOv8-Face não está em cache";
        qWarning() << "  Será baixado na primeira utilização do filtro";
    } else {
        qDebug() << "✓ YOLOv8-Face em cache";
    }

    // Passo 4: Inicializar cache de inferências
    qDebug() << "\n[4/4] Inicializando cache de inferências...";
    auto &cacheManager = InferenceCacheManager::instance();
    auto stats = cacheManager.getStats();
    qDebug() << QString("✓ Cache Manager inicializado (fontes ativas: %1)")
             .arg(stats.activeSources);

    initialized = true;
    qInfo() << "\n═══════════════════════════════════════════";
    qInfo() << "✓ Infraestrutura de IA inicializada com sucesso!";
    qInfo() << "═══════════════════════════════════════════\n";

    return true;
}

QString AiInitializer::getDiagnosticReport() const {
    QString report;
    report += "╔════════════════════════════════════════════╗\n";
    report += "║ Relatório de Diagnóstico - IA v0.3.0       ║\n";
    report += "╚════════════════════════════════════════════╝\n\n";

    // ONNX Runtime Info
    auto &onnxManager = OnnxManager::instance();
    report += "ONNX Runtime:\n";
    report += QString("  Status: %1\n").arg(onnxManager.isInitialized() ? "✓ Inicializado" : "✗ Não inicializado");
    report += QString("  Dispositivo: %1\n").arg(onnxManager.getDeviceDescription());
    
    report += "\nDispositivos Disponíveis:\n";
    for (const auto &device : onnxManager.getAvailableDevices()) {
        report += QString("  • %1 (%2 MB)\n")
                 .arg(device.name)
                 .arg(device.totalMemory / (1024 * 1024));
    }

    // Model Downloader Info
    auto &downloader = ModelDownloader::instance();
    report += "\nModelos:\n";
    report += QString("  Diretório de cache: %1\n").arg(downloader.getCacheDirectory());
    report += QString("  RobustVideoMatting: %1\n")
             .arg(downloader.isModelCached(ModelDownloader::ModelType::RobustVideoMatting) ? "✓ Em cache" : "✗ Não em cache");
    report += QString("  YOLOv8-Face: %1\n")
             .arg(downloader.isModelCached(ModelDownloader::ModelType::YoloV8Face) ? "✓ Em cache" : "✗ Não em cache");

    // Cache Manager Info
    auto &cacheManager = InferenceCacheManager::instance();
    auto stats = cacheManager.getStats();
    report += "\nCache de Inferências:\n";
    report += QString("  Fontes ativas: %1\n").arg(stats.activeSources);
    report += QString("  Segmentações em cache: %1\n").arg(stats.totalSegmentationInferences);
    report += QString("  Detecções de rosto: %1\n").arg(stats.totalFaceDetections);

    report += "\n╚════════════════════════════════════════════╝\n";
    return report;
}

} // namespace SteamifyCam
