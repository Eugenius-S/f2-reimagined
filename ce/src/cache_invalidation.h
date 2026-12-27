#pragma once

#include "cache.h"

namespace fallout {

// Current-thread context is only consulted during the infrequent flush.
inline thread_local Cache* loadingCache = nullptr;
inline thread_local bool inSizeCallback = false;
struct CacheLoadScope {
    Cache* cache;
    Cache* previous;
    bool previousSize;
    explicit CacheLoadScope(Cache* c) : cache(c), previous(loadingCache), previousSize(inSizeCallback) {
        loadingCache = c; inSizeCallback = false;
    }
    ~CacheLoadScope() {
        loadingCache = previous; inSizeCallback = previousSize;
        std::lock_guard<std::mutex> guard(cache->mutex);
        --cache->activeLoads;
    }
};
struct CacheSizeScope {
    bool previous;
    CacheSizeScope() : previous(inSizeCallback) { inSizeCallback = true; }
    ~CacheSizeScope() { inSizeCallback = previous; }
};

template <auto flushLocked, auto sweep>
inline bool cacheFlushMatchingImpl(Cache* cache, int (*matches)(int, const void*), const void* context, bool* usedFull)
{
    if (cache == nullptr || matches == nullptr) return false;
    std::lock_guard<std::mutex> guard(cache->mutex);
    const bool ownSizeLoad = cache->activeLoads == 1 && loadingCache == cache && inSizeCallback;
    if (cache->activeLoads != 0 && !ownSizeLoad) {
        if (usedFull) *usedFull = true;
        return flushLocked(cache);
    }
    for (int i = 0; i < cache->entriesLength; ++i) {
        CacheEntry* entry = cache->entries[i];
        if (entry->referenceCount != 0) continue;
        const int match = matches(entry->key, context);
        if (match < 0) {
            if (usedFull) *usedFull = true;
            return flushLocked(cache);
        }
        if (match > 0) entry->flags |= CACHE_ENTRY_MARKED_FOR_EVICTION;
    }
    if (usedFull) *usedFull = false;
    return sweep(cache);
}

} // namespace fallout
