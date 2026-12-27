#include "../../src/scene_renderer/sharp_frame_scan.h"
#include <cstdio>
#include <vector>

using fallout::scene_renderer::SharpFrameScanner;
using fallout::TextCursorSnapshot;

struct Fixture {
    static constexpr int w = 64, h = 8;
    SharpFrameScanner scanner;
    int pitch = w, physicalWidth = w, physicalHeight = h, entries = 256;
    std::vector<unsigned char> pixels = std::vector<unsigned char>(w * h, 10);
    std::vector<unsigned char> mask = std::vector<unsigned char>(w * h, 0);
    std::vector<unsigned char> palette = std::vector<unsigned char>(256 * 3, 0);
    TextCursorSnapshot cursor = {};
    SharpFrameScanner::Result scan() {
        return scanner.scan(pixels.data(), w, h, pitch, physicalWidth, physicalHeight,
            palette.data(), entries, mask.data(), &cursor);
    }
};

#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #condition); return 1; } } while (0)

int main() {
    {
        Fixture f;
        auto first = f.scan();
        CHECK(f.scan().staticKey == first.staticKey);
        f.pixels[3 * f.w + 30] = 11;
        CHECK(f.scan().staticKey != first.staticKey);
    }
    {
        Fixture f;
        auto before = f.scan();
        f.palette[17 * 3] = 7;
        auto after = f.scan();
        CHECK(after.staticKey != before.staticKey);
        CHECK(f.scan().staticKey == after.staticKey);
        f.palette[255 * 3 + 1] = 2;
        before = f.scan();
        CHECK(before.staticKey != after.staticKey);
        f.palette[230 * 3] = 1;
        after = f.scan();
        CHECK(after.staticKey == before.staticKey && after.cyclingPaletteChanged);
        CHECK(!f.scan().cyclingPaletteChanged);
        f.entries = 1;
        f.palette.resize(3);
        after = f.scan();
        CHECK(after.staticKey != before.staticKey);
        f.palette[0] = 2;
        CHECK(f.scan().staticKey != after.staticKey);
    }
    {
        Fixture f;
        auto before = f.scan();
        f.physicalWidth++;
        auto after = f.scan();
        CHECK(after.staticKey != before.staticKey);
        f.physicalHeight++;
        before = f.scan();
        CHECK(before.staticKey != after.staticKey);
        f.pitch = f.w + 1;
        f.pixels.resize(f.pitch * f.h, 10);
        CHECK(f.scan().staticKey != before.staticKey);
    }
    {
        SharpFrameScanner scanner;
        unsigned char pixels[8 * 8] = {}, mask[8 * 8] = {}, palette[256 * 3] = {};
        auto a = scanner.scan(pixels, 8, 8, 8, 8, 8, palette, 256, mask, nullptr);
        auto b = scanner.scan(pixels, 4, 8, 8, 8, 8, palette, 256, mask, nullptr);
        CHECK(a.staticKey != b.staticKey);
        auto c = scanner.scan(pixels, 8, 4, 8, 8, 8, palette, 256, mask, nullptr);
        CHECK(c.staticKey != b.staticKey);
        auto missing = scanner.scan(pixels, 8, 4, 8, 8, 8, palette, 256, nullptr, nullptr);
        CHECK(!missing.maskAvailable);
        CHECK(scanner.scan(pixels, 8, 4, 8, 8, 8, palette, 256, mask, nullptr).maskAvailable);
    }
    {
        Fixture f;
        f.pixels[2 * f.w + 8] = 230;
        f.pixels[5 * f.w + 50] = 231;
        auto both = f.scan();
        CHECK(both.dynamicX0 == 8 && both.dynamicY0 == 2 && both.dynamicX1 == 50 && both.dynamicY1 == 5);
        f.pixels[2 * f.w + 8] = 10;
        auto one = f.scan();
        CHECK(one.dynamicX0 == 50 && one.dynamicY0 == 5 && one.dynamicX1 == 50 && one.dynamicY1 == 5);
        f.pixels[5 * f.w + 50] = 10;
        CHECK(!f.scan().hasDynamic());
    }
    {
        Fixture f;
        f.mask[4] = 1;
        f.pixels[4] = 0;
        auto transparent = f.scan();
        f.pixels[4] = 10;
        auto opaque = f.scan();
        CHECK(opaque.staticKey != transparent.staticKey);
        f.mask[4] = fallout::scene::kRoundedCorner;
        f.pixels[4] = 230;
        auto rounded = f.scan();
        CHECK(!rounded.hasDynamic());
        f.pixels[4] = 231;
        CHECK(f.scan().staticKey == rounded.staticKey);
        f.mask[4] = 0;
        CHECK(f.scan().staticKey != rounded.staticKey);
    }
    {
        Fixture f;
        f.pixels[3 * f.w + 12] = 230;
        auto before = f.scan();
        CHECK(before.hasDynamic() && before.dynamicX0 == 12);
        f.cursor.visible = true; f.cursor.x = 12; f.cursor.y = 3;
        f.cursor.width = f.cursor.height = 1;
        f.pixels[3 * f.w + 12] = 10;
        CHECK(!f.scan().hasDynamic());
        f.cursor.x = 55;
        f.pixels[3 * f.w + 30] = 12;
        auto moved = f.scan();
        CHECK(moved.staticKey != before.staticKey);
        f.cursor.visible = false;
        CHECK(f.scan().staticKey != moved.staticKey);
    }
    return 0;
}
