#include "db_read_progress.h"

#include <cstdio>
#include <cstdlib>
#include <thread>

using fallout::DbReadProgress;

static thread_local DbReadProgress progress;
static int calls = 0;
static int depth = 0;
static int maxDepth = 0;
static bool nested = false;
static bool replaceHandler = false;
static int replacementCalls = 0;

static void check(bool value, const char* label)
{
    if (!value) {
        std::fprintf(stderr, "FAIL: %s\n", label);
        std::exit(1);
    }
}

static void replacement() { ++replacementCalls; }
static void handler()
{
    ++calls;
    ++depth;
    if (depth > maxDepth) maxDepth = depth;
    if (nested) {
        check(progress.active() && !progress.tracking(), "present still belongs to the load");
        size_t n = progress.read(20, [](size_t, size_t chunk) { return chunk; });
        check(n == 20, "nested read");
        progress.add(50);
    }
    if (replaceHandler) progress.set(replacement, 4);
    --depth;
}

int main()
{
    progress.set(handler, 4);
    check(progress.active(), "active");
    progress.add(3);
    nested = true;
    progress.add(1);
    check(calls == 1 && maxDepth == 1, "nested reads do not recurse");
    nested = false;
    progress.add(3);
    check(calls == 1, "nested reads do not affect load progress");
    progress.add(1);
    check(calls == 2, "remaining load progress");

    progress.set(handler, 4);
    size_t requests = 0;
    size_t got = progress.read(20, [&](size_t, size_t chunk) {
        ++requests;
        check(chunk > 0 && chunk <= 4, "positive bounded chunk");
        return requests == 1 ? size_t(2) : size_t(0);
    });
    check(got == 2 && requests == 1 && calls == 2, "short read stops");
    got = progress.read(20, [&](size_t, size_t) { ++requests; return size_t(0); });
    check(got == 0 && requests == 2 && calls == 2, "EOF stops");
    got = progress.read(0, [&](size_t, size_t) { ++requests; return size_t(0); });
    check(got == 0 && requests == 2, "zero size");

    progress.set(handler, 4);
    progress.add(3);
    progress.set(handler, 4);
    progress.add(1);
    check(calls == 2, "registration resets remainder");
    replaceHandler = true;
    progress.add(7);
    check(calls == 3 && replacementCalls == 0, "replacement discards old remainder");
    replaceHandler = false;
    progress.add(4);
    check(replacementCalls == 1, "replacement starts fresh");

    progress.set(handler, 4);
    std::thread worker([] {
        progress.add(100);
        size_t n = progress.read(12, [](size_t, size_t chunk) { return chunk; });
        check(n == 12, "worker read");
    });
    worker.join();
    check(calls == 3, "worker cannot call handler");
    progress.add(4);
    check(calls == 4, "worker does not affect owner progress");
    size_t expectedOffset = 0;
    size_t result = progress.read(11, [&](size_t offset, size_t chunk) {
        check(offset == expectedOffset && chunk > 0 && chunk <= 4, "bulk spans");
        expectedOffset += chunk;
        return chunk;
    });
    check(calls == 6 && expectedOffset == 11 && result == 11, "multiple callback boundaries");
    progress.add(1);
    check(calls == 7, "partial remainder");
    progress.set(nullptr, 0);
    check(!progress.active(), "unregistered");
    progress.add(100);
    check(calls == 7, "unregistered does not call");
    return 0;
}
