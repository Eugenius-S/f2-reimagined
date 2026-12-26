#include "cache.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <thread>

namespace fallout {
void* internal_malloc(size_t size) { return std::malloc(size); }
void* internal_realloc(void* p, size_t size) { return std::realloc(p, size); }
void internal_free(void* p) { std::free(p); }
int debugPrint(const char*, ...) { return 0; }
}

static std::atomic<int> reads[64] = {};
static std::mutex barrierMutex;
static std::condition_variable barrierChanged;
static bool useBarrier = false;
static int barrierArrivals = 0;
static bool barrierTimedOut = false;

static int sizeProc(int, int* size) { *size = 1300; return 0; }

static int readProc(int key, int* size, unsigned char* data)
{
    ++reads[key];
    if (useBarrier && key == 25) {
        std::unique_lock<std::mutex> lock(barrierMutex);
        ++barrierArrivals;
        barrierChanged.notify_all();
        if (!barrierChanged.wait_for(lock, std::chrono::seconds(5), [] { return barrierArrivals == 2 || barrierTimedOut; })) {
            barrierTimedOut = true;
            barrierChanged.notify_all();
        }
        if (barrierTimedOut) return -1;
    }
    std::memset(data, key, *size);
    return 0;
}

static void freeProc(void*) {}
static bool check(bool ok, const char* message) { if (!ok) std::fprintf(stderr, "%s\n", message); return ok; }

static bool singleThreadTest()
{
    using namespace fallout;
    auto* storage = static_cast<Cache*>(std::calloc(1, sizeof(Cache)));
    if (!check(storage != nullptr, "cache allocation")) return false;
    Cache& cache = *storage;
    if (!check(cacheInit(&cache, sizeProc, readProc, freeProc, 4096), "init")) return false;
    void *a, *b, *c, *d; CacheEntry *ea, *eb, *ec, *ed;
    if (!check(cacheLock(&cache, 10, &a, &ea) && cacheLock(&cache, 20, &b, &eb)
            && cacheLock(&cache, 30, &c, &ec), "initial inserts")) return false;
    void* hit; CacheEntry* hitEntry;
    if (!check(cacheLock(&cache, 20, &hit, &hitEntry) && hit == b && hitEntry == eb
            && reads[20] == 1 && cacheUnlock(&cache, hitEntry), "ordinary hit")) return false;
    if (!check(cacheUnlock(&cache, ea), "unlock first")) return false;
    if (!check(cacheLock(&cache, 25, &d, &ed), "insert after eviction")) return false;
    if (!check(cache.entriesLength == 3 && cache.entries[0]->key == 20
            && cache.entries[1]->key == 25 && cache.entries[2]->key == 30, "sorted after eviction")) return false;
    void* again; CacheEntry* same;
    if (!check(cacheLock(&cache, 25, &again, &same) && again == d && same == ed && reads[25] == 1,
            "evicted insertion must remain a hit")) return false;
    if (!check(cacheUnlock(&cache, same) && cacheUnlock(&cache, ed)
            && cacheUnlock(&cache, eb) && cacheUnlock(&cache, ec), "unlock")) return false;
    if (!check(cacheFree(&cache), "free")) return false;
    std::free(storage);
    return true;
}

static bool concurrentMissTest()
{
    using namespace fallout;
    auto* storage = static_cast<Cache*>(std::calloc(1, sizeof(Cache)));
    if (!check(storage != nullptr, "concurrent allocation")) return false;
    Cache& cache = *storage;
    if (!check(cacheInit(&cache, sizeProc, readProc, freeProc, 4096), "concurrent init")) {
        std::free(storage);
        return false;
    }

    void* data[3] = {};
    CacheEntry* entries[3] = {};
    bool prepared = true;
    for (int i = 0; i < 3; ++i) {
        if (!cacheLock(&cache, (i + 1) * 10, &data[i], &entries[i])) { prepared = false; break; }
    }
    if (prepared) {
        prepared = cacheUnlock(&cache, entries[0]);
        if (prepared) entries[0] = nullptr;
    }
    if (!check(prepared, "concurrent setup")) {
        for (CacheEntry* entry : entries) if (entry != nullptr) cacheUnlock(&cache, entry);
        cacheFree(&cache);
        std::free(storage);
        return false;
    }

    struct Result { bool ok = false; void* data = nullptr; CacheEntry* entry = nullptr; };
    Result result[2];
    reads[25] = 0;
    useBarrier = true;
    barrierArrivals = 0;
    barrierTimedOut = false;
    std::thread first([&] { result[0].ok = cacheLock(&cache, 25, &result[0].data, &result[0].entry); });
    std::thread second([&] { result[1].ok = cacheLock(&cache, 25, &result[1].data, &result[1].entry); });
    first.join();
    second.join();
    useBarrier = false;

    bool ok = check(!barrierTimedOut && barrierArrivals == 2 && reads[25] == 2, "both reads reached barrier");
    ok = check(result[0].ok && result[1].ok, "both concurrent locks succeeded") && ok;
    ok = check(result[0].entry != nullptr && result[0].entry == result[1].entry
            && result[0].data != nullptr && result[0].data == result[1].data, "one shared entry and address") && ok;
    ok = check(cache.entriesLength == 3 && cache.entries[0]->key == 20
            && cache.entries[1]->key == 25 && cache.entries[2]->key == 30, "concurrent sorted after eviction") && ok;
    if (result[0].ok && result[1].ok && result[0].entry != nullptr && result[0].entry == result[1].entry && result[0].data != nullptr) {
        CacheEntry* entry = result[0].entry;
        ok = check(entry->referenceCount == 2, "two references") && ok;
        ok = check(static_cast<unsigned char*>(result[0].data)[0] == 25, "shared data") && ok;
        const bool firstUnlock = cacheUnlock(&cache, entry);
        ok = check(firstUnlock && entry->referenceCount == 1, "first unlock") && ok;
        if (firstUnlock) result[0].entry = nullptr;
        const bool secondUnlock = cacheUnlock(&cache, entry);
        ok = check(secondUnlock && entry->referenceCount == 0, "second unlock") && ok;
        if (secondUnlock) result[1].entry = nullptr;
    }
    for (const Result& r : result) if (r.ok && r.entry != nullptr) cacheUnlock(&cache, r.entry);
    for (CacheEntry* entry : entries) if (entry != nullptr) cacheUnlock(&cache, entry);
    ok = check(cacheFree(&cache), "concurrent free") && ok;
    std::free(storage);
    return ok;
}

int main()
{
    if (!singleThreadTest()) return 1;
    return concurrentMissTest() ? 0 : 1;
}
