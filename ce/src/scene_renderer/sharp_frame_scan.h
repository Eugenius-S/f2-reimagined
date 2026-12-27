#ifndef FALLOUT_SCENE_RENDERER_SHARP_FRAME_SCAN_H
#define FALLOUT_SCENE_RENDERER_SHARP_FRAME_SCAN_H

#include <algorithm>
#include <cstring>
#include <vector>

#include "../scene/scene_overlay.h"
#include "../scene/text_capture.h"

namespace fallout {
namespace scene_renderer {

class SharpFrameScanner {
public:
    struct Result {
        unsigned long long staticKey = 0;
        bool maskAvailable = false;
        bool cyclingPaletteChanged = false;
        int dynamicX0 = 0, dynamicY0 = 0, dynamicX1 = -1, dynamicY1 = -1;
        bool hasDynamic() const { return dynamicX1 >= dynamicX0; }
    };

    const int* cursorBox() const { return cursorBox_; }
    const int* previousCursorBox() const { return previousCursorBox_; }

    Result scan(const unsigned char* indices, int width, int height, int pitch,
        int physicalWidth, int physicalHeight, const unsigned char* palette, int paletteEntries,
        const unsigned char* mask, const TextCursorSnapshot* cursor)
    {
        Result result;
        const int dims[] = { width, height, pitch, physicalWidth, physicalHeight };
        const bool dimensionsSame = valid_ && std::memcmp(dims, dimensions_, sizeof(dims)) == 0;
        unsigned char staticPalette[230 * 3] = {};
        unsigned char cyclingPalette[26 * 3] = {};
        const int entries = palette != nullptr ? std::max(0, std::min(paletteEntries, 256)) : 0;
        if (entries > 0) std::memcpy(staticPalette, palette, static_cast<size_t>(std::min(entries, 229)) * 3);
        if (entries == 256) std::memcpy(staticPalette + 229 * 3, palette + 255 * 3, 3);
        if (entries > 229) std::memcpy(cyclingPalette, palette + 229 * 3,
            static_cast<size_t>(std::min(entries - 229, 26)) * 3);
        result.cyclingPaletteChanged = !valid_
            || std::memcmp(cyclingPalette, cyclingPalette_, sizeof(cyclingPalette)) != 0;
        std::memcpy(cyclingPalette_, cyclingPalette, sizeof(cyclingPalette));
        unsigned long long hash = 1469598103934665603ull;
        auto mix = [&hash](const void* data, size_t size) {
            const auto* bytes = static_cast<const unsigned char*>(data);
            for (size_t i = 0; i < size; ++i) hash = (hash ^ bytes[i]) * 1099511628211ull;
        };
        mix(dims, sizeof(dims));
        mix(&entries, sizeof(entries));
        mix(staticPalette, sizeof(staticPalette));
        if (mask == nullptr) {
            for (int y = 0; y < height; ++y) mix(indices + static_cast<size_t>(y) * pitch, width);
            if (entries != 0) mix(palette, static_cast<size_t>(entries) * 3);
            valid_ = false;
            result.staticKey = hash;
            return result;
        }
        result.maskAvailable = true;
        std::copy(cursorBox_, cursorBox_ + 4, previousCursorBox_);
        cursorBox_[0] = cursorBox_[1] = 0;
        cursorBox_[2] = cursorBox_[3] = -1;
        if (cursor != nullptr && cursor->visible && cursor->width > 0 && cursor->height > 0
            && cursor->x + cursor->width > 0 && cursor->y + cursor->height > 0
            && cursor->x < width && cursor->y < height) {
            cursorBox_[0] = std::max(0, cursor->x - 2) / 8 * 8;
            cursorBox_[1] = std::max(0, cursor->y - 2) / 8 * 8;
            cursorBox_[2] = std::min(width - 1, (std::min(width - 1, cursor->x + cursor->width + 1) / 8) * 8 + 7);
            cursorBox_[3] = std::min(height - 1, cursor->y + cursor->height + 1);
        }
        auto inRow = [](const int* box, int y) {
            return box[2] >= box[0] && y >= box[1] && y <= box[3];
        };
        constexpr int chunkWidth = 8;
        const int chunksPerRow = (width + chunkWidth - 1) / chunkWidth;
        const size_t chunkCount = static_cast<size_t>(chunksPerRow) * height;
        if (!dimensionsSame) {
            previousIndices_.assign(indices, indices + static_cast<size_t>(pitch) * height);
            previousMask_.assign(mask, mask + static_cast<size_t>(width) * height);
            dynamicIndices_.resize(static_cast<size_t>(width) * height);
            dynamicMask_.resize(static_cast<size_t>(width) * height);
            chunkHashes_.assign(chunkCount, 0);
            rowBounds_.assign(static_cast<size_t>(height) * 2, -1);
            valid_ = false;
        }
        bool changed = !valid_ || entries != previousEntries_
            || std::memcmp(staticPalette, staticPalette_, sizeof(staticPalette)) != 0;
        bool dynamicChanged = !valid_;
        for (int y = 0; y < height; ++y) {
            const auto* row = indices + static_cast<size_t>(y) * pitch;
            auto* oldRow = previousIndices_.data() + static_cast<size_t>(y) * pitch;
            const auto* maskRow = mask + static_cast<size_t>(y) * width;
            auto* oldMask = previousMask_.data() + static_cast<size_t>(y) * width;
            const bool cursorRow = inRow(cursorBox_, y) || inRow(previousCursorBox_, y);
            const bool sameRow = valid_ && std::memcmp(maskRow, oldMask, width) == 0
                && std::memcmp(row, oldRow, width) == 0;
            if (sameRow && !cursorRow) continue;

            // Cursor chunks retain their key baseline, so track dynamic rows
            // separately to avoid rescanning a stationary cursor every frame.
            auto* dynamicRow = dynamicIndices_.data() + static_cast<size_t>(y) * width;
            auto* dynamicMask = dynamicMask_.data() + static_cast<size_t>(y) * width;
            const bool dynamicSame = valid_ && std::memcmp(row, dynamicRow, width) == 0
                && std::memcmp(maskRow, dynamicMask, width) == 0;
            if (!dynamicSame) {
                int left = -1, right = -1;
                for (int x = 0; x < width; ++x) {
                    if (maskRow[x] != scene::kRoundedCorner && row[x] >= 229 && row[x] <= 254) {
                        if (left < 0) left = x;
                        right = x;
                    }
                }
                if (rowBounds_[y * 2] != left || rowBounds_[y * 2 + 1] != right) {
                    rowBounds_[y * 2] = left;
                    rowBounds_[y * 2 + 1] = right;
                    dynamicChanged = true;
                }
                std::memcpy(dynamicRow, row, width);
                std::memcpy(dynamicMask, maskRow, width);
            }
            for (int chunk = 0; chunk < chunksPerRow; ++chunk) {
                const int x0 = chunk * chunkWidth;
                const int count = std::min(chunkWidth, width - x0);
                auto intersects = [&](const int* box) {
                    return inRow(box, y) && x0 + count > box[0] && x0 <= box[2];
                };
                if (valid_ && (intersects(cursorBox_) || intersects(previousCursorBox_))) continue;
                const bool maskSame = std::memcmp(maskRow + x0, oldMask + x0, count) == 0;
                const bool indexSame = std::memcmp(row + x0, oldRow + x0, count) == 0;
                if (!valid_ || !maskSame || !indexSame) {
                    unsigned long long chunkHash = 1469598103934665603ull;
                    for (int i = 0; i < count; ++i) {
                        chunkHash = (chunkHash ^ maskRow[x0 + i]) * 1099511628211ull;
                        if (maskRow[x0 + i] != scene::kRoundedCorner)
                            chunkHash = (chunkHash ^ row[x0 + i]) * 1099511628211ull;
                    }
                    const size_t slot = static_cast<size_t>(y) * chunksPerRow + chunk;
                    if (!valid_ || chunkHashes_[slot] != chunkHash) changed = true;
                    chunkHashes_[slot] = chunkHash;
                }
                if (!maskSame) std::memcpy(oldMask + x0, maskRow + x0, count);
                if (!indexSame) std::memcpy(oldRow + x0, row + x0, count);
            }
        }
        if (dynamicChanged) {
            dynamicBox_[0] = dynamicBox_[1] = 0;
            dynamicBox_[2] = dynamicBox_[3] = -1;
            for (int y = 0; y < height; ++y) {
                const int left = rowBounds_[y * 2], right = rowBounds_[y * 2 + 1];
                if (left < 0) continue;
                if (dynamicBox_[2] < 0) {
                    dynamicBox_[0] = left; dynamicBox_[1] = y;
                    dynamicBox_[2] = right; dynamicBox_[3] = y;
                } else {
                    dynamicBox_[0] = std::min(dynamicBox_[0], left);
                    dynamicBox_[1] = std::min(dynamicBox_[1], y);
                    dynamicBox_[2] = std::max(dynamicBox_[2], right);
                    dynamicBox_[3] = std::max(dynamicBox_[3], y);
                }
            }
        }
        result.dynamicX0 = dynamicBox_[0]; result.dynamicY0 = dynamicBox_[1];
        result.dynamicX1 = dynamicBox_[2]; result.dynamicY1 = dynamicBox_[3];
        if (changed) {
            for (const auto chunkHash : chunkHashes_) hash = hash * 1099511628211ull ^ chunkHash;
            previousKey_ = hash * 1099511628211ull;
        }
        result.staticKey = previousKey_;
        previousEntries_ = entries;
        std::memcpy(dimensions_, dims, sizeof(dims));
        std::memcpy(staticPalette_, staticPalette, sizeof(staticPalette));
        valid_ = true;
        return result;
    }

private:
    bool valid_ = false;
    int dimensions_[5] = {};
    int previousEntries_ = 0;
    unsigned char staticPalette_[230 * 3] = {};
    unsigned char cyclingPalette_[26 * 3] = {};
    unsigned long long previousKey_ = 0;
    std::vector<unsigned char> previousIndices_, previousMask_, dynamicIndices_, dynamicMask_;
    std::vector<unsigned long long> chunkHashes_;
    std::vector<int> rowBounds_;
    int dynamicBox_[4] = { 0, 0, -1, -1 };
    int cursorBox_[4] = { 0, 0, -1, -1 };
    int previousCursorBox_[4] = { 0, 0, -1, -1 };
};

} // namespace scene_renderer
} // namespace fallout

#endif
