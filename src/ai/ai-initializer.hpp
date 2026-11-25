#pragma once

#include "onnx-manager.hpp"
#include "model-downloader.hpp"
#include "inference-cache.hpp"
#include <QString>
#include <QObject>

namespace SteamifyCam {

/**
 * @class AiInitializer
 * @brief Inicializador centralizado de toda infraestrutura de IA
 * 
 * Responsabilidades:
 * - Inicializar ONNX Runtime na primeira utilização
 * - Validar disponibilidade de GPU
 * - Configurar diretórios de cache
 * - Log de diagnóstico
 */
class AiInitializer {
public:
    static AiInitializer &instance();

    /**
     * @brief Inicializar toda a infraestrutura de IA
     * 
     * @return true se bem-sucedido, false caso contrário
     */
    bool initialize();

    bool isInitialized() const { return initialized; }
    QString getInitializationError() const { return lastError; }

    /**
     * @brief Obter relatório de diagnóstico
     */
    QString getDiagnosticReport() const;

private:
    AiInitializer() = default;
    ~AiInitializer() = default;
    AiInitializer(const AiInitializer &) = delete;
    AiInitializer &operator=(const AiInitializer &) = delete;

    bool initialized = false;
    QString lastError;
};

} // namespace SteamifyCam
