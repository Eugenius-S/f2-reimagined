#include "sfall_filesystem.h"
#include "db.h"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>
#ifdef _WIN32
#include <process.h>
#else
#include <unistd.h>
#endif

static std::atomic<int> flushes{0};
namespace fallout {
int artCacheFlush() { return 0; }
int artCacheFlushPath(const char*) { ++flushes; return 0; }
int dbGetFileSize(const char*, int* size) { *size = 4; return 0; }
static File sourceFile{};
File* fileOpen(const char*, const char*) { return &sourceFile; }
int fileGetSize(File*) { return 4; }
size_t fileRead(void* b, size_t size, size_t count, File*) { const unsigned char bytes[] = {0, 1, 0, 2}; if (size * count != sizeof(bytes)) return 0; std::memcpy(b, bytes, sizeof(bytes)); return count; }
int fileClose(File*) { return 0; }
}

static bool resolveAll(int expected, int expectedFlushes)
{
    constexpr int count = 16;
    std::atomic<int> ready{0};
    std::atomic<bool> go{false}, ok{true};
    std::vector<std::thread> threads;
    for (int i = 0; i < count; ++i) threads.emplace_back([&] {
        ++ready;
        while (!go.load()) std::this_thread::yield();
        for (int j = 0; j < 10; ++j) {
            char path[4096];
            if (!fallout::sfallFileSystemResolveAlias("art/walls/wall.lst", path, sizeof(path))) { ok = false; continue; }
            if (flushes.load() != expectedFlushes) ok = false;
            FILE* f = std::fopen(path, "rb");
            if (!f) { ok = false; continue; }
            int hi = std::fgetc(f), lo = std::fgetc(f);
            if (hi != (expected >> 8) || lo != (expected & 255)) ok = false;
            std::fclose(f);
        }
    });
    while (ready.load() != count) std::this_thread::yield();
    go = true;
    for (auto& thread : threads) thread.join();
    return ok && flushes == expectedFlushes;
}

int main()
{
    namespace fs = std::filesystem;
#ifdef _WIN32
    const int pid = _getpid();
#else
    const int pid = getpid();
#endif
    auto base = fs::temp_directory_path() / ("f2r-alias-test-" + std::to_string(pid) + "-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    if (!fs::create_directory(base)) return 1;
#ifdef _WIN32
    _putenv_s("TEMP", base.string().c_str());
    _putenv_s("TMP", base.string().c_str());
    _putenv_s("TMPDIR", base.string().c_str());
#else
    setenv("TEMP", base.string().c_str(), 1);
    setenv("TMP", base.string().c_str(), 1);
    setenv("TMPDIR", base.string().c_str(), 1);
#endif
    int id = fallout::sfallFileSystemCopy("art/walls/wall.lst", "source.lst");
    fallout::sfallFileSystemWriteShort(id, 0x1234);
    bool ok = id >= 0 && resolveAll(0x1234, 1) && resolveAll(0x1234, 1);
    fallout::sfallFileSystemSeek(id, 0);
    fallout::sfallFileSystemWriteShort(id, 0x5678);
    ok = resolveAll(0x5678, 2) && ok;
    fallout::sfallFileSystemDelete(id);
    id = fallout::sfallFileSystemCopy("art/walls/wall.lst", "source.lst");
    fallout::sfallFileSystemWriteShort(id, 0x2345);
    ok = id >= 0 && resolveAll(0x2345, 3) && ok;
    fallout::sfallFileSystemReset();
    std::error_code error;
    fs::remove_all(base, error);
    if (!ok || error) std::fprintf(stderr, "alias materialization failed\n");
    return ok && !error ? 0 : 1;
}
