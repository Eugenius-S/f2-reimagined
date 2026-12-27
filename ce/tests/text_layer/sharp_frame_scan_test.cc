#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>

struct TextCursorSnapshot {
    bool visible = false;
    int x = 0, y = 0, width = 0, height = 0;
};
static TextCursorSnapshot cursor;
static bool textCaptureGetCursorSnapshot(TextCursorSnapshot* out) { *out = cursor; return true; }
namespace scene {
constexpr unsigned char kRoundedCorner = 2;
static std::vector<unsigned char> mask;
static bool buildOverlayMask(unsigned char* out, int width, int height) {
    std::copy(mask.begin(), mask.begin() + width * height, out);
    return true;
}
}
static std::vector<unsigned char> gSharpShownMask;
static bool gSharpShownMaskValid = false;
#include "../../src/scene_renderer/sharp_frame_scan.h"

int main() {
    constexpr int width = 64, height = 8;
    std::vector<unsigned char> pixels(width * height, 10);
    unsigned char palette[256 * 3] = {};
    scene::mask.assign(width * height, 0);
    auto scan = [&] { return sharpScanFrame(pixels.data(), width, height, width, width, height, palette, 256); };
    auto first = scan();
    if (scan().staticKey != first.staticKey) return 1;
    pixels[3 * width + 30] = 11;
    auto changed = scan();
    if (changed.staticKey == first.staticKey) { std::fprintf(stderr, "opaque window change was ignored\n"); return 2; }
    pixels[2 * width + 40] = 230;
    auto cycling = scan();
    if (!cycling.hasDynamic() || cycling.dynamicX0 != 40 || cycling.dynamicX1 != 40) {
        std::fprintf(stderr, "cycling pixel has wrong screen coordinates\n"); return 3;
    }
    if (scan().cyclingPaletteChanged) { std::fprintf(stderr, "unchanged palette patched\n"); return 6; }
    palette[230 * 3] = 1;
    if (!scan().cyclingPaletteChanged || scan().cyclingPaletteChanged) {
        std::fprintf(stderr, "cycling palette change not detected once\n"); return 7;
    }
    cursor = { true, 12, 3, 1, 1 };
    auto beforeMove = scan();
    pixels[3 * width + 12] = 13;
    if (scan().staticKey != beforeMove.staticKey) return 8;
    cursor.x = 55;
    pixels[3 * width + 30] = 12;
    auto afterMove = scan();
    if (afterMove.staticKey == beforeMove.staticKey) {
        std::fprintf(stderr, "cursor jump hid intervening change\n"); return 4;
    }
    cursor.visible = false;
    auto exposed = scan();
    if (exposed.staticKey == afterMove.staticKey) {
        std::fprintf(stderr, "changed cursor area did not invalidate after exposure\n"); return 5;
    }
    return 0;
}
