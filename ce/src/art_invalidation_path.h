#pragma once
namespace fallout {
// Same comparison as sfall's alias path normalization, without allocation.
inline bool artInvalidationPathEqual(const char* a, const char* b)
{
    while (*a && *b) {
        unsigned char x = static_cast<unsigned char>(*a++), y = static_cast<unsigned char>(*b++);
        if (x == '/') x = '\\';
        if (y == '/') y = '\\';
        if (x >= 'A' && x <= 'Z') x += 'a' - 'A';
        if (y >= 'A' && y <= 'Z') y += 'a' - 'A';
        if (x != y) return false;
    }
    return *a == *b;
}
}
