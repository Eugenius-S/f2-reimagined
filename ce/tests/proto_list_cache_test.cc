#include "proto_list_cache.h"
#include <cstdlib>
#include <cstring>

using namespace fallout;
#define CHECK(x) do { if (!(x)) std::abort(); } while (0)

int main()
{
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
