#ifndef PROTO_LIST_CACHE_H
#define PROTO_LIST_CACHE_H

#include <cstddef>
#include <cstring>
#include <memory>
#include <new>

namespace fallout {

// Only the current objectLoadAll owns this cache. Nested loads bypass it.
class ProtoListCache {
public:
    static constexpr int maxSources = 8;
    static constexpr int maxLines = 4096;
    static constexpr size_t maxBytes = 1024 * 1024;

    struct Source {
        const void* base = nullptr;
        const void* entry = nullptr;
        int count = 0;
        unsigned int offsets[maxLines];
    };

    void record(const void* base, const void* entry, int line, const char* text)
    {
        if (!base || !entry || line <= 0 || line > maxLines) return;
        Source* source = find(base, entry);
        if (!source && line == 1 && sourceCount < maxSources) {
            source = &sources[sourceCount++];
            source->base = base;
            source->entry = entry;
        }
        if (!source || line != source->count + 1) return;
        size_t length = std::strlen(text) + 1;
        if (length > 256 || length > maxBytes - used) return;
        source->offsets[source->count++] = static_cast<unsigned int>(used);
        std::memcpy(bytes + used, text, length);
        used += length;
    }

    bool copy(const void* base, const void* entry, int line, char (&output)[256])
    {
        const Source* source = find(base, entry);
        if (!source || line <= 0 || line > source->count) return false;
        std::strcpy(output, bytes + source->offsets[line - 1]);
        return true;
    }

private:
    Source* find(const void* base, const void* entry)
    {
        for (int i = 0; i < sourceCount; i++) {
            if (sources[i].base == base && sources[i].entry == entry) return &sources[i];
        }
        return nullptr;
    }
    Source sources[maxSources];
    int sourceCount = 0;
    size_t used = 0;
    char bytes[maxBytes];
};

// Reader returns a non-null pointer only when a row was read.
template <typename Reader>
bool readProtoListRow(ProtoListCache* cache, const void* base, const void* entry,
    int target, char (&output)[256], Reader&& read)
{
    if (target <= 0) return false;
    if (cache && cache->copy(base, entry, target, output)) return true;
    for (int line = 1; read(output, sizeof(output)); ++line) {
        if (cache && base && entry) {
            const size_t length = std::strlen(output);
            if (length > 0 && (output[length - 1] == '\n' || length == sizeof(output) - 1)) {
                cache->record(base, entry, line, output);
            }
        }
        if (line == target) return true;
    }
    return false;
}

inline thread_local ProtoListCache* activeProtoListCache = nullptr;
inline thread_local unsigned int protoListCacheDepth = 0;

class ProtoListCacheScope {
public:
    ProtoListCacheScope() : previous(activeProtoListCache)
    {
        if (protoListCacheDepth++ == 0) cache.reset(new (std::nothrow) ProtoListCache);
        activeProtoListCache = cache.get();
    }
    ~ProtoListCacheScope() { activeProtoListCache = previous; --protoListCacheDepth; }
    ProtoListCacheScope(const ProtoListCacheScope&) = delete;
    ProtoListCacheScope& operator=(const ProtoListCacheScope&) = delete;
private:
    ProtoListCache* previous;
    std::unique_ptr<ProtoListCache> cache;
};

} // namespace fallout
#endif
