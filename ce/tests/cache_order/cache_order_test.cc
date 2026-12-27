#include "cache.h"
#include "art_invalidation_path.h"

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
static int versions[64] = {};
static std::mutex barrierMutex;
static std::condition_variable barrierChanged;
static bool useBarrier = false;
static int barrierArrivals = 0;
static bool barrierTimedOut = false;

static fallout::Cache* targetCache = nullptr;
static int targetKey = 20;
static int phaseMode = 0;
static std::mutex raceMutex;
static std::condition_variable raceCv;
static bool raceEnabled = false, raceEntered = false, raceRelease = false;
static bool callbackFull = false;
static int matchKey(int key, const void* ctx) { return key == *static_cast<const int*>(ctx) ? 1 : 0; }
static int unknownKey(int, const void*) { return -1; }
static bool unknownSawPriorMark = false;
static int unknownCalls10 = 0, unknownCalls20 = 0;
static int markThenUnknown(int key, const void* ctx) {
    const auto* cache = static_cast<const fallout::Cache*>(ctx);
    if (key == 10) { ++unknownCalls10; return 1; }
    if (key == 20) {
        ++unknownCalls20;
        for (int i = 0; i < cache->entriesLength; ++i)
            if (cache->entries[i]->key == 10)
                unknownSawPriorMark = (cache->entries[i]->flags & fallout::CACHE_ENTRY_MARKED_FOR_EVICTION) != fallout::CACHE_ENTRY_NONE;
        return -1;
    }
    return 0;
}
static int sizeProc(int key, int* size) {
    *size = 1300;
    if (phaseMode == 1 && key == 40) {
        if (!fallout::cacheFlushMatching(targetCache, matchKey, &targetKey, &callbackFull)) return -1;
    }
    return 0;
}

static int readProc(int key, int* size, unsigned char* data)
{
    ++reads[key];
    if (key == 42) {
        std::unique_lock<std::mutex> lock(raceMutex);
        if (raceEnabled) {
            raceEntered = true; raceCv.notify_all();
            if (!raceCv.wait_for(lock, std::chrono::seconds(5), [] { return raceRelease; })) return -1;
        }
    }
    if (phaseMode == 2 && key == 41) {
        if (!fallout::cacheFlushMatching(targetCache, matchKey, &targetKey, &callbackFull)) return -1;
    }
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
    if (*size > 1) data[1] = static_cast<unsigned char>(versions[key]);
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

// Compare selective vs historical full flush on affected and unrelated entries.
static bool targetedTest()
{
    using namespace fallout;
    Cache* c = static_cast<Cache*>(std::calloc(1, sizeof(Cache)));
    if (!c || !cacheInit(c, sizeProc, readProc, freeProc, 16384)) return false;
    targetCache = c;
    void *a = nullptr, *b = nullptr, *p = nullptr; CacheEntry *ea = nullptr, *eb = nullptr, *ep = nullptr;
    bool ok = cacheLock(c, 10, &a, &ea) && cacheLock(c, 20, &b, &eb) && cacheLock(c, 30, &p, &ep);
    ok = ok && cacheUnlock(c, ea) && cacheUnlock(c, eb);
    bool full = true;
    ok = ok && cacheFlushMatching(c, matchKey, &targetKey, &full) && !full;
    ok = ok && c->entriesLength == 2 && c->entries[0]->key == 10 && c->entries[1]->key == 30;
    void* again = nullptr; CacheEntry* e = nullptr;
    const int count10 = reads[10];
    ok = ok && cacheLock(c, 10, &again, &e) && again == a && reads[10] == count10 && cacheUnlock(c, e);
    const int count20 = reads[20];
    ok = ok && cacheLock(c, 20, &again, &e) && reads[20] == count20 + 1 && cacheUnlock(c, e);
    phaseMode = 1; callbackFull = true;
    ok = ok && cacheLock(c, 40, &again, &e) && !callbackFull && cacheUnlock(c, e);
    phaseMode = 2; callbackFull = false;
    ok = ok && cacheLock(c, 41, &again, &e) && callbackFull && cacheUnlock(c, e);
    phaseMode = 0;
    // An uncertain predicate uses the original full flush and preserves pinned entries.
    full = false;
    ok = ok && cacheFlushMatching(c, unknownKey, nullptr, &full) && full;
    ok = ok && c->entriesLength == 1 && c->entries[0] == ep;
    ok = cacheUnlock(c, ep) && ok;
    ok = cacheFree(c) && ok;
    std::free(c); targetCache = nullptr;
    return check(ok, "targeted/full, pinned and in-flight phase fallback");
}

static bool unknownAfterMarkedTest()
{
    using namespace fallout;
    Cache* c = static_cast<Cache*>(std::calloc(1, sizeof(Cache)));
    if (!c || !cacheInit(c, sizeProc, readProc, freeProc, 16384)) return false;
    void *data = nullptr; CacheEntry *e10 = nullptr, *e20 = nullptr, *pinned = nullptr;
    bool ok = cacheLock(c, 10, &data, &e10) && cacheLock(c, 20, &data, &e20)
        && cacheLock(c, 30, &data, &pinned) && cacheUnlock(c, e10) && cacheUnlock(c, e20);
    bool full = false;
    unknownSawPriorMark = false; unknownCalls10 = unknownCalls20 = 0;
    ok = ok && cacheFlushMatching(c, markThenUnknown, c, &full) && full
        && unknownSawPriorMark && unknownCalls10 == 1 && unknownCalls20 == 1
        && c->entriesLength == 1 && c->entries[0] == pinned;
    ok = cacheUnlock(c, pinned) && ok;
    ok = cacheFree(c) && ok; std::free(c);
    return check(ok, "unknown after a marked entry flushes all unlocked entries");
}

static bool otherThreadFallbackTest()
{
    using namespace fallout;
    Cache* c = static_cast<Cache*>(std::calloc(1, sizeof(Cache)));
    if (!c || !cacheInit(c, sizeProc, readProc, freeProc, 16384)) return false;
    void* data = nullptr; CacheEntry* entry = nullptr;
    bool ok = cacheLock(c, 10, &data, &entry) && cacheUnlock(c, entry);
    data = nullptr; entry = nullptr;
    ok = ok && cacheLock(c, 20, &data, &entry) && cacheUnlock(c, entry);
    {
        std::lock_guard<std::mutex> lock(raceMutex);
        raceEnabled = true; raceEntered = false; raceRelease = false;
    }
    bool workerOk = false; void* workerData = nullptr; CacheEntry* workerEntry = nullptr;
    std::thread worker([&] { workerOk = cacheLock(c, 42, &workerData, &workerEntry); });
    bool entered;
    {
        std::unique_lock<std::mutex> lock(raceMutex);
        entered = raceCv.wait_for(lock, std::chrono::seconds(5), [] { return raceEntered; });
    }
    bool full = false;
    if (entered) ok = cacheFlushMatching(c, matchKey, &targetKey, &full) && full && c->entriesLength == 0 && ok;
    { std::lock_guard<std::mutex> lock(raceMutex); raceRelease = true; raceEnabled = false; }
    raceCv.notify_all(); worker.join();
    ok = entered && workerOk && ok;
    if (workerEntry) ok = cacheUnlock(c, workerEntry) && ok;
    ok = cacheFree(c) && ok; std::free(c);
    return check(ok, "other thread in-flight uses historical full flush");
}

static int fixturePathMatches(int fid, const void* target)
{
    const char* base = fid == 10 || fid == 11 ? "art\\critters\\nmniceab.frm"
        : fid == 12 ? "art\\critters\\nmniceab.fr1"
        : fid == 14 ? "art\\english\\\\critters\\nmniceab.frm"
        : "art\\critters\\other.frm";
    return fallout::artInvalidationPathEqual(base, static_cast<const char*>(target)) ? 1 : 0;
}

// Same fake asset changes in two caches: compare full flush with selective flush.
static bool differentialTest()
{
    using namespace fallout;
    Cache* a = static_cast<Cache*>(std::calloc(1, sizeof(Cache)));
    Cache* b = static_cast<Cache*>(std::calloc(1, sizeof(Cache)));
    if (!a || !b || !cacheInit(a, sizeProc, readProc, freeProc, 16384)
        || !cacheInit(b, sizeProc, readProc, freeProc, 16384)) return false;
    const int keys[] = {10, 11, 12, 13, 14};
    CacheEntry* pinned[2] = {};
    for (int side = 0; side < 2; ++side) for (int key : keys) {
        void* data = nullptr; CacheEntry* e = nullptr; Cache* c = side ? b : a;
        if (!cacheLock(c, key, &data, &e)) return false;
        if (key == 13) pinned[side] = e; else if (!cacheUnlock(c, e)) return false;
    }
    const char* changes[] = {"ART/CRITTERS/NMNICEAB.FRM", "art/ENGLISH//critters/nmniceab.frm"};
    for (int step = 0; step < 2; ++step) {
        if (!step) { versions[10] = 1; versions[11] = 1; } else versions[14] = 1;
        const int untouchedBefore = reads[12];
        bool full = true;
        if (!cacheFlush(a) || !cacheFlushMatching(b, fixturePathMatches, changes[step], &full) || full) return false;
        for (int key : keys) {
            void *da = nullptr, *db = nullptr; CacheEntry *ea = nullptr, *eb = nullptr;
            if (!cacheLock(a, key, &da, &ea) || !cacheLock(b, key, &db, &eb)) return false;
            if (std::memcmp(da, db, 1300) != 0 || !cacheUnlock(a, ea) || !cacheUnlock(b, eb)) return false;
        }
        // The full baseline reloads FR1; the selective side must keep it.
        if (reads[12] != untouchedBefore + 1) return false;
    }
    bool ok = cacheUnlock(a, pinned[0]) && cacheUnlock(b, pinned[1]);
    ok = cacheFree(a) && cacheFree(b) && ok;
    std::free(a); std::free(b);
    return check(ok, "differential alias/FID/localized/rotation and pinned fixture");
}

static bool pathTest()
{
    using fallout::artInvalidationPathEqual;
    return check(artInvalidationPathEqual("ART/Critters/nmniceab.FRM", "art\\critters\\NMNICEAB.frm")
        && artInvalidationPathEqual("ART/english//critters/nmniceab.fr1", "art\\ENGLISH\\\\critters\\NMNICEAB.FR1")
        && !artInvalidationPathEqual("art/critters/nmniceab.fr0", "art/critters/nmniceab.fr1")
        && !artInvalidationPathEqual("art/critters/nmniceab.frm", "art/critters/nmniceab.fr1"),
        "sfall case/slash normalization and distinct rotations/localization");
}

int main()
{
    if (!singleThreadTest()) return 1;
    if (!concurrentMissTest()) return 1;
    if (!pathTest()) return 1;
    if (!differentialTest()) return 1;
    if (!targetedTest()) return 1;
    if (!unknownAfterMarkedTest()) return 1;
    return otherThreadFallbackTest() ? 0 : 1;
}
