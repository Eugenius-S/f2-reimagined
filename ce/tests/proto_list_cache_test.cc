#include "proto_list_cache.h"
#include <cstdlib>
#include <cstring>

using namespace fallout;
#define CHECK(x) do { if (!(x)) std::abort(); } while (0)

struct Reader {
    const char* const* rows;
    int count;
    int reads = 0;
    int next = 0;
    const char* operator()(char* output, size_t size)
    {
        ++reads;
        if (next == count) return nullptr;
        std::strncpy(output, rows[next++], size);
        output[size - 1] = 0;
        return output;
    }
};

static void checkReads()
{
    int base, entry;
    ProtoListCacheScope scope;
    auto* cache = activeProtoListCache;
    CHECK(cache);
    char output[256] = "old";
    Reader empty{nullptr, 0};
    CHECK(!readProtoListRow(cache, &base, &entry, 1, output, empty));
    CHECK(empty.reads == 1);

    const char* rows[] = {"first\n", "second\n", "last"};
    Reader last{rows, 3};
    CHECK(readProtoListRow(cache, &base, &entry, 3, output, last));
    CHECK(std::strcmp(output, "last") == 0 && last.reads == 3);
    Reader previous{rows, 3};
    CHECK(readProtoListRow(cache, &base, &entry, 1, output, previous));
    CHECK(std::strcmp(output, "first\n") == 0 && previous.reads == 0);
    Reader again{rows, 3};
    CHECK(readProtoListRow(cache, &base, &entry, 3, output, again));
    CHECK(again.reads == 3);
    Reader beyond{rows, 3};
    CHECK(!readProtoListRow(cache, &base, &entry, 4, output, beyond));
    CHECK(beyond.reads == 4);
    Reader later{rows, 3};
    CHECK(!readProtoListRow(cache, &base, &entry, 5, output, later));
    CHECK(later.reads == 4);
    int anotherEntry;
    Reader firstNew{rows, 3};
    CHECK(readProtoListRow(cache, &base, &anotherEntry, 1, output, firstNew));
    CHECK(firstNew.reads == 1);
    Reader nextNew{rows, 3};
    CHECK(readProtoListRow(cache, &base, &anotherEntry, 2, output, nextNew));
    CHECK(std::strcmp(output, "second\n") == 0 && nextNew.reads == 2);
    Reader cachedNew{rows, 3};
    CHECK(readProtoListRow(cache, &base, &anotherEntry, 2, output, cachedNew));
    CHECK(cachedNew.reads == 0);
    const char* looseRows[] = {"override\n"};
    Reader loose{looseRows, 1};
    CHECK(readProtoListRow(cache, nullptr, nullptr, 1, output, loose));
    CHECK(std::strcmp(output, "override\n") == 0 && loose.reads == 1);
    Reader second{rows, 3};
    CHECK(readProtoListRow(cache, &base, &entry, 2, output, second));
    CHECK(std::strcmp(output, "second\n") == 0 && second.reads == 0);
}

int main()
{
    checkReads();
    int base1, base2, entry1, entry2;
    {
        ProtoListCacheScope scope;
        auto* cache = activeProtoListCache;
        CHECK(cache);
        char value[256];
        cache->record(&base1, &entry1, 1, "one\n");
        cache->record(&base1, &entry1, 2, "two\n");
        cache->record(&base1, &entry1, 4, "gap");
        CHECK(cache->copy(&base1, &entry1, 2, value));
        CHECK(!cache->copy(&base1, &entry1, 3, value));
        CHECK(!cache->copy(&base2, &entry1, 1, value));
        CHECK(!cache->copy(&base1, &entry2, 1, value));
        CHECK(!cache->copy(&base1, &entry1, 0, value));
        cache->record(&base1, &entry2, 2, "out of order");
        CHECK(!cache->copy(&base1, &entry2, 2, value));
        char large[257];
        std::memset(large, 'x', sizeof(large) - 1);
        large[sizeof(large) - 1] = 0;
        cache->record(&base1, &entry2, 1, large);
        CHECK(!cache->copy(&base1, &entry2, 1, value));
        cache->record(&base1, &entry1, 1, "changed");
        cache->copy(&base1, &entry1, 1, value);
        CHECK(std::strcmp(value, "one\n") == 0);
        {
            ProtoListCacheScope nested;
            CHECK(activeProtoListCache == nullptr);
            ProtoListCacheScope nestedAgain;
            CHECK(activeProtoListCache == nullptr);
        }
        CHECK(activeProtoListCache == cache);
        cache->record(&base1, &entry1, 3, "three");
        cache->copy(&base1, &entry1, 2, value);
        cache->record(&base1, &entry1, 4, "four");
        CHECK(std::strcmp(value, "two\n") == 0);
        for (int n = 5; n <= ProtoListCache::maxLines + 1; ++n)
            cache->record(&base1, &entry1, n, "x");
        CHECK(cache->copy(&base1, &entry1, ProtoListCache::maxLines, value));
        CHECK(!cache->copy(&base1, &entry1, ProtoListCache::maxLines + 1, value));
    }
    CHECK(activeProtoListCache == nullptr);
    {
        ProtoListCacheScope next;
        auto* cache = activeProtoListCache;
        char row[256];
        CHECK(cache && !cache->copy(&base1, &entry1, 1, row));
        std::memset(row, 'x', sizeof(row) - 1);
        row[255] = 0;
        for (int n = 1; n <= ProtoListCache::maxLines; ++n)
            cache->record(&base1, &entry1, n, row);
        CHECK(cache->copy(&base1, &entry1, ProtoListCache::maxLines, row));
        cache->record(&base2, &entry2, 1, "full");
        CHECK(!cache->copy(&base2, &entry2, 1, row));
    }
}
