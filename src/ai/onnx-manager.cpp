#include "onnx-manager.hpp"
#include <QDebug>
#include <thread>
#include <algorithm>

namespace SteamifyCam {

OnnxManager &OnnxManager::instance() {
    static OnnxManager inst;
    return inst;
}

OnnxManager::OnnxManager() = default;

OnnxManager::~OnnxManager() {
    releaseAllSessions();
}

bool OnnxManager::initialize() {
    if (initialized) {
        qDebug() << "[ONNX] Manager já inicializado";
        return true;
    }

    qDebug() << "[ONNX] Inicializando ONNX Runtime + DirectML...";

    try {
        // Criar ambiente ONNX com logging
        env = std::make_unique<Ort::Env>(
            ORT_LOGGING_LEVEL_WARNING,
            "steamify-cam-onnx"
        );

        qDebug() << "[ONNX] Detectando dispositivos disponíveis...";
        if (!detectDevices()) {
            qWarning() << "[ONNX] Falha ao detectar dispositivos";
            return false;
        }

        // Tentar usar GPU, fallback para CPU se não disponível
        const auto &preferred = getPreferredDevice();
        if (!initializeWithDevice(preferred)) {
            qWarning() << "[ONNX] Falha ao inicializar com" << preferred.name
                       << "- tentando CPU...";
            DeviceInfo cpuDevice{DeviceType::CPU, "CPU", 0, true};
            if (!initializeWithDevice(cpuDevice)) {
                lastError = "Falha ao inicializar ONNX Runtime";
                return false;
            }
        }

        logConfiguration();
        initialized = true;
        qDebug() << "[ONNX] ✓ Inicialização concluída com sucesso";
        return true;

    } catch (const Ort::Exception &e) {
        lastError = QString::fromStdString(e.GetMessage());
        qCritical() << "[ONNX] Exceção ONNX:" << lastError;
        return false;
    }
}

bool OnnxManager::detectDevices() {
    devices.clear();

    // Adicionar CPU sempre como fallback
    devices.push_back({
        DeviceType::CPU,
        "CPU (Fallback)",
        0,
        true
    });

    // Tentar DirectML (Windows: NVIDIA, AMD, Intel)
    try {
        // TODO: Implementar DetectGPUDevice() do DirectML
        // Por enquanto, reportar como disponível para tentar
        devices.push_back({
            DeviceType::GPU_DIRECTML,
            "GPU via DirectML (Auto-detect)",
            0,  // Preencher dinamicamente
            false  // Validar na inicialização
        });

        qDebug() << "[ONNX] DirectML disponível para GPU acceleration";
    } catch (...) {
        qDebug() << "[ONNX] DirectML não disponível neste sistema";
    }

    return !devices.empty();
}

bool OnnxManager::initializeWithDevice(const DeviceInfo &device) {
    try {
        sessionOptions = std::make_unique<Ort::SessionOptions>();
        sessionOptions->SetIntraOpNumThreads(std::thread::hardware_concurrency());
        sessionOptions->SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);

        if (device.type == DeviceType::GPU_DIRECTML && device.available) {
            // Usar DirectML para aceleração GPU
            OrtDirectMLComputeOptions dml_options{0};  // device_id = 0
            sessionOptions->AppendExecutionProvider_DML(&dml_options);
            qDebug() << "[ONNX] DirectML habilitado para GPU";
            currentDevice = DeviceType::GPU_DIRECTML;
        } else {
            qDebug() << "[ONNX] Usando CPU (sem aceleração GPU)";
            currentDevice = DeviceType::CPU;
        }

        return true;
    } catch (const Ort::Exception &e) {
        qWarning() << "[ONNX] Erro ao configurar device:" << QString::fromStdString(e.GetMessage());
        return false;
    }
}

void OnnxManager::logConfiguration() {
    QString msg = QString::fromUtf8(
        "[ONNX] Configuração:\n"
        "  - Versão ONNX Runtime: %1\n"
        "  - Dispositivo: %2\n"
        "  - Threads: %3\n"
        "  - GPU Acceleration: %4"
    ).arg(
        ORT_VERSION_STRING,
        getDeviceDescription(),
        QString::number(std::thread::hardware_concurrency()),
        currentDevice == DeviceType::CPU ? "Desabilitada" : "Habilitada"
    );
    qInfo() << msg;
}

OnnxManager::DeviceInfo OnnxManager::getPreferredDevice() const {
    // Preferência: GPU DirectML > CPU
    for (const auto &device : devices) {
        if (device.type == DeviceType::GPU_DIRECTML && device.available) {
            return device;
        }
    }
    // Fallback para CPU
    for (const auto &device : devices) {
        if (device.type == DeviceType::CPU) {
            return device;
        }
    }
    return devices.front();
}

QString OnnxManager::getDeviceDescription() const {
    switch (currentDevice) {
        case DeviceType::CPU:
            return "CPU";
        case DeviceType::GPU_DIRECTML:
            return "GPU (DirectML)";
        case DeviceType::GPU_NVIDIA:
            return "NVIDIA GPU (DirectML)";
        case DeviceType::GPU_AMD:
            return "AMD GPU (DirectML)";
        case DeviceType::GPU_INTEL:
            return "Intel GPU (DirectML)";
        default:
            return "Desconhecido";
    }
}

Ort::Session *OnnxManager::createSession(const std::string &modelPath, const SessionConfig &config) {
    if (!initialized) {
        qWarning() << "[ONNX] Manager não inicializado";
        return nullptr;
    }

    try {
        auto session = new Ort::Session(*env, modelPath.c_str(), *sessionOptions);
        activeSessions.insert(session, std::unique_ptr<Ort::Session>(session));
        qDebug() << "[ONNX] Sessão criada para modelo:" << modelPath.c_str();
        return session;
    } catch (const Ort::Exception &e) {
        lastError = QString::fromStdString(e.GetMessage());
        qWarning() << "[ONNX] Erro ao criar sessão:" << lastError;
        return nullptr;
    }
}

void OnnxManager::releaseSession(Ort::Session *session) {
    if (activeSessions.contains(session)) {
        activeSessions.remove(session);
        qDebug() << "[ONNX] Sessão liberada";
    }
}

void OnnxManager::releaseAllSessions() {
    activeSessions.clear();
    sessionOptions.reset();
    env.reset();
    initialized = false;
    qDebug() << "[ONNX] Todas as sessões liberadas";
}

void OnnxManager::setLogLevel(int logLevel) {
    // TODO: Reconfigurar log level em runtime se necessário
    qDebug() << "[ONNX] Log level:" << logLevel;
}

const char **OnnxManager::getInputNames(Ort::Session *session, size_t &count) {
    if (!session) return nullptr;
    // TODO: Implementar alocação e cópia segura de nomes
    return nullptr;
}

const char **OnnxManager::getOutputNames(Ort::Session *session, size_t &count) {
    if (!session) return nullptr;
    // TODO: Implementar alocação e cópia segura de nomes
    return nullptr;
}

std::vector<std::vector<int64_t>> OnnxManager::getInputShapes(Ort::Session *session) {
    std::vector<std::vector<int64_t>> shapes;
    if (!session) return shapes;
    // TODO: Extrair shapes dos inputs
    return shapes;
}

std::vector<std::vector<int64_t>> OnnxManager::getOutputShapes(Ort::Session *session) {
    std::vector<std::vector<int64_t>> shapes;
    if (!session) return shapes;
    // TODO: Extrair shapes dos outputs
    return shapes;
}

} // namespace SteamifyCam
