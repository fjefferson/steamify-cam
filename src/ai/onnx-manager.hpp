#pragma once

#include <QString>
#include <QObject>
#include <QMap>
#include <memory>
#include <vector>
#include <cstring>
#include <onnxruntime_cxx_api.h>

namespace SteamifyCam {

/**
 * @class OnnxManager
 * @brief Gerenciador centralizado de ONNX Runtime + DirectML
 * 
 * Responsabilidades:
 * - Inicializar ONNX Runtime com suporte a GPU (DirectML/CUDA/ROCm)
 * - Detectar dispositivos GPU disponíveis (NVIDIA/AMD/Intel)
 * - Gerenciar ciclo de vida de sessões ONNX
 * - Fornecer pooling de sessões reutilizáveis
 * - Logging de configuração e performance
 */
class OnnxManager {
public:
    enum class DeviceType {
        GPU_NVIDIA,      // NVIDIA CUDA via DirectML
        GPU_AMD,         // AMD ROCm via DirectML
        GPU_INTEL,       // Intel oneAPI via DirectML
        GPU_DIRECTML,    // DirectML genérico (auto-detect)
        CPU              // CPU fallback
    };

    struct DeviceInfo {
        DeviceType type;
        QString name;
        uint64_t totalMemory = 0;
        bool available = false;
    };

    struct SessionConfig {
        std::string modelPath;
        bool useGpu = true;
        int gpuDeviceId = 0;
        int numThreads = std::thread::hardware_concurrency();
        int graphOptimizationLevel = 99; // ORT_ENABLE_ALL
    };

    static OnnxManager &instance();

    // Inicialização
    bool initialize();
    bool isInitialized() const { return initialized; }

    // Detecção de dispositivos
    const std::vector<DeviceInfo> &getAvailableDevices() const { return devices; }
    DeviceInfo getPreferredDevice() const;
    QString getDeviceDescription() const;

    // Criação e gerenciamento de sessões
    Ort::Session *createSession(const std::string &modelPath, const SessionConfig &config);
    void releaseSession(Ort::Session *session);
    void releaseAllSessions();

    // Utils
    static const char **getInputNames(Ort::Session *session, size_t &count);
    static const char **getOutputNames(Ort::Session *session, size_t &count);
    static std::vector<std::vector<int64_t>> getInputShapes(Ort::Session *session);
    static std::vector<std::vector<int64_t>> getOutputShapes(Ort::Session *session);

    // Logging
    void setLogLevel(int logLevel);
    QString getLastError() const { return lastError; }

private:
    OnnxManager();
    ~OnnxManager();
    OnnxManager(const OnnxManager &) = delete;
    OnnxManager &operator=(const OnnxManager &) = delete;

    bool detectDevices();
    bool initializeWithDevice(const DeviceInfo &device);
    void logConfiguration();

    std::unique_ptr<Ort::Env> env;
    std::unique_ptr<Ort::SessionOptions> sessionOptions;
    std::vector<DeviceInfo> devices;
    QMap<Ort::Session *, std::unique_ptr<Ort::Session>> activeSessions;
    
    bool initialized = false;
    QString lastError;
    DeviceType currentDevice = DeviceType::CPU;
};

} // namespace SteamifyCam
