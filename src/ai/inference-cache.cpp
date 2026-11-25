#include "inference-cache.hpp"
#include <QDebug>
#include <map>

namespace SteamifyCam {

InferenceCacheManager &InferenceCacheManager::instance() {
    static InferenceCacheManager inst;
    return inst;
}

std::shared_ptr<FrameInferenceCache> InferenceCacheManager::getCache(void *sourceId) {
    std::lock_guard<std::mutex> lock(cacheMutex);

    auto it = caches.find(sourceId);
    if (it != caches.end()) {
        return it->second;
    }

    // Criar novo cache para esta fonte
    auto newCache = std::make_shared<FrameInferenceCache>();
    caches[sourceId] = newCache;
    
    qDebug() << "[InferenceCache] Cache criado para fonte:" << sourceId;

    return newCache;
}

void InferenceCacheManager::invalidateCache(void *sourceId) {
    std::lock_guard<std::mutex> lock(cacheMutex);

    auto it = caches.find(sourceId);
    if (it != caches.end()) {
        it->second->invalidate();
        qDebug() << "[InferenceCache] Cache invalidado para fonte:" << sourceId;
    }
}

void InferenceCacheManager::clearAll() {
    std::lock_guard<std::mutex> lock(cacheMutex);
    caches.clear();
    qDebug() << "[InferenceCache] Todos os caches limpos";
}

InferenceCacheManager::CacheStats InferenceCacheManager::getStats() const {
    std::lock_guard<std::mutex> lock(cacheMutex);

    CacheStats stats;
    stats.activeSources = caches.size();

    for (const auto &pair : caches) {
        const auto &cache = pair.second;
        if (cache->segmentationValid) {
            stats.totalSegmentationInferences++;
        }
        if (cache->faceDetectionValid) {
            stats.totalFaceDetections++;
        }
    }

    return stats;
}

} // namespace SteamifyCam
