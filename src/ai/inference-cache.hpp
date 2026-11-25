#pragma once

#include <opencv2/core.hpp>
#include <vector>
#include <memory>
#include <cstdint>
#include <chrono>
#include <mutex>

namespace SteamifyCam {

/**
 * @struct FrameInferenceCache
 * @brief Cache compartilhado de inferências por frame
 * 
 * Múltiplos filtros na mesma fonte (webcam) compartilham
 * as mesmas inferências para evitar processamento duplicado.
 * 
 * Exemplo:
 * - Filtro "Retrato/Fundo" precisa de máscara de segmentação
 * - Filtro "Auto-Framing" precisa de detecção de rosto
 * - Ambos usam o mesmo frame de entrada → cache único
 */
struct FrameInferenceCache {
    // Identificador único do frame de origem
    uint64_t frameTimestamp = 0;
    uint64_t frameSequenceNumber = 0;

    // Outputs de segmentação
    cv::Mat segmentationMask;        // CV_32F [0.0, 1.0] ou CV_8U [0, 255]
    bool segmentationValid = false;
    
    // Outputs de detecção de rosto
    struct FaceDetection {
        cv::Rect2f boundingBox;      // Coordenadas normalizadas [0.0, 1.0]
        std::vector<cv::Point2f> keypoints;  // 468 pontos (MediaPipe face mesh)
        float confidence = 0.0f;
        bool valid = false;
    };
    std::vector<FaceDetection> detectedFaces;
    bool faceDetectionValid = false;

    // Outputs de suavização de movimento
    struct SmoothedFacePosition {
        cv::Rect2f smoothedBoundingBox;
        float smoothingAlpha = 0.3f;  // EMA filter parameter
        bool valid = false;
    };
    std::vector<SmoothedFacePosition> smoothedFaces;
    bool smoothingValid = false;

    // Metadata de performance
    struct PerformanceMetrics {
        int64_t segmentationMs = 0;
        int64_t faceDetectionMs = 0;
        int64_t smoothingMs = 0;
    };
    PerformanceMetrics metrics;

    // Timestamps para validação de freshness
    std::chrono::steady_clock::time_point lastUpdated;

    /**
     * @brief Verificar se o cache ainda é válido para um novo frame
     * 
     * Cache é inválido se:
     * - Mais de 100ms se passou (detectar frame drop)
     * - frameSequenceNumber mudou
     */
    bool isStale(uint64_t currentSequenceNumber, int maxAgeMs = 100) const {
        if (frameSequenceNumber != currentSequenceNumber) {
            return true;
        }
        auto now = std::chrono::steady_clock::now();
        auto ageMs = std::chrono::duration_cast<std::chrono::milliseconds>(
            now - lastUpdated
        ).count();
        return ageMs > maxAgeMs;
    }

    void invalidate() {
        segmentationValid = false;
        faceDetectionValid = false;
        smoothingValid = false;
    }
};

/**
 * @class InferenceCacheManager
 * @brief Gerenciador de cache de inferências por fonte de vídeo
 * 
 * Mantém um cache por fonte (webcam), permitindo que múltiplos
 * filtros compartilhem os mesmos resultados de IA.
 */
class InferenceCacheManager {
public:
    static InferenceCacheManager &instance();

    /**
     * @brief Obter ou criar cache para uma fonte específica
     * 
     * @param sourceId Identificador único da fonte (ex: obs_source_t*)
     * @return Ponteiro para FrameInferenceCache compartilhado
     */
    std::shared_ptr<FrameInferenceCache> getCache(void *sourceId);

    /**
     * @brief Invalidar cache de uma fonte
     */
    void invalidateCache(void *sourceId);

    /**
     * @brief Invalidar todos os caches
     */
    void clearAll();

    /**
     * @brief Obter estatísticas de cache
     */
    struct CacheStats {
        size_t activeSources = 0;
        size_t totalSegmentationInferences = 0;
        size_t totalFaceDetections = 0;
    };
    CacheStats getStats() const;

private:
    InferenceCacheManager() = default;
    ~InferenceCacheManager() = default;
    InferenceCacheManager(const InferenceCacheManager &) = delete;
    InferenceCacheManager &operator=(const InferenceCacheManager &) = delete;

    // Cache por sourceId
    std::map<void *, std::shared_ptr<FrameInferenceCache>> caches;
    mutable std::mutex cacheMutex;
};

} // namespace SteamifyCam
