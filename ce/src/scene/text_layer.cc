#include "text_layer.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <unordered_map>
#include <unordered_set>

namespace fallout {
namespace scene {
namespace {

constexpr double kFont101SelectedScale = 1.29;
constexpr bool kFont101SelectedBold = true;
double gFont101PreviewScale = kFont101SelectedScale;
int gFont101PreviewOwnerWindow = -1;
bool gFont101PreviewBold = kFont101SelectedBold;
int gFont101PreviewWeightOwnerWindow = -1;

bool validPixels(TextPixels pixels)
{
    return pixels.data != nullptr && pixels.width > 0 && pixels.height > 0
        && pixels.pitch >= pixels.width;
}

bool contains(TextPixels pixels, int x, int y)
{
    return validPixels(pixels) && x >= pixels.originX && y >= pixels.originY
        && static_cast<std::int64_t>(x) < static_cast<std::int64_t>(pixels.originX) + pixels.width
        && static_cast<std::int64_t>(y) < static_cast<std::int64_t>(pixels.originY) + pixels.height;
}

unsigned char pixelAt(TextPixels pixels, int x, int y)
{
    return pixels.data[static_cast<std::size_t>(y - pixels.originY) * pixels.pitch + (x - pixels.originX)];
}

TextRect intersection(TextRect a, TextRect b)
{
    const std::int64_t left = std::max<std::int64_t>(a.x, b.x);
    const std::int64_t top = std::max<std::int64_t>(a.y, b.y);
    const std::int64_t right = std::min<std::int64_t>(static_cast<std::int64_t>(a.x) + a.width,
        static_cast<std::int64_t>(b.x) + b.width);
    const std::int64_t bottom = std::min<std::int64_t>(static_cast<std::int64_t>(a.y) + a.height,
        static_cast<std::int64_t>(b.y) + b.height);
    if (a.width <= 0 || a.height <= 0 || b.width <= 0 || b.height <= 0
        || right <= left || bottom <= top
        || left < INT32_MIN || top < INT32_MIN || right > INT32_MAX || bottom > INT32_MAX) {
        return {};
    }
    return { static_cast<int>(left), static_cast<int>(top),
        static_cast<int>(right - left), static_cast<int>(bottom - top) };
}

TextRect coverageBounds(const std::vector<TextPixelCoverage>& pixels)
{
    if (pixels.empty()) return {};
    int left = pixels.front().x;
    int right = left;
    int top = pixels.front().y;
    int bottom = top;
    for (const auto& pixel : pixels) {
        left = std::min(left, pixel.x);
        right = std::max(right, pixel.x);
        top = std::min(top, pixel.y);
        bottom = std::max(bottom, pixel.y);
    }
    return { left, top, right - left + 1, bottom - top + 1 };
}

std::uint64_t pixelKey(int x, int y)
{
    return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(y)) << 32)
        | static_cast<std::uint32_t>(x);
}

// A clipped copy often rejoins a large run. Only coordinates in the
// incoming fragment can collide. Use a byte per cell there, with a bounded
// fallback for sparse runs. Preserve old duplicates and first-in ordering.
template <typename Pixel>
void appendNewCells(std::vector<Pixel>& existing, const std::vector<Pixel>& fragment,
    std::vector<unsigned char>& occupied)
{
    if (fragment.empty()) return;
    int left = fragment.front().x, right = left;
    int top = fragment.front().y, bottom = top;
    for (const auto& cell : fragment) {
        left = std::min(left, cell.x);
        right = std::max(right, cell.x);
        top = std::min(top, cell.y);
        bottom = std::max(bottom, cell.y);
    }
    const std::int64_t width = static_cast<std::int64_t>(right) - left + 1;
    const std::int64_t height = static_cast<std::int64_t>(bottom) - top + 1;
    constexpr std::int64_t kMaxCells = 256 * 1024;
    if (width > kMaxCells / height) {
        std::unordered_set<std::uint64_t> have;
        have.reserve(existing.size() + fragment.size());
        for (const auto& cell : existing) have.insert(pixelKey(cell.x, cell.y));
        for (const auto& cell : fragment) {
            if (have.insert(pixelKey(cell.x, cell.y)).second) existing.push_back(cell);
        }
        return;
    }
    occupied.assign(static_cast<std::size_t>(width * height), 0);
    const auto index = [=](const Pixel& cell) {
        return static_cast<std::size_t>((cell.y - top) * width + (cell.x - left));
    };
    for (const auto& cell : existing) {
        if (cell.x >= left && cell.x <= right && cell.y >= top && cell.y <= bottom) {
            occupied[index(cell)] = 1;
        }
    }
    for (const auto& cell : fragment) {
        auto& seen = occupied[index(cell)];
        if (!seen) {
            seen = 1;
            existing.push_back(cell);
        }
    }
}

struct UnderlyingKey {
    std::uint64_t pixel;
    unsigned char after;
    bool operator==(const UnderlyingKey& other) const { return pixel == other.pixel && after == other.after; }
};

struct UnderlyingKeyHash {
    std::size_t operator()(const UnderlyingKey& key) const
    {
        return std::hash<std::uint64_t>()(key.pixel * 257 + key.after);
    }
};

bool sameRun(const TextRunInfo& a, const TextRunInfo& b)
{
    return a.text == b.text && a.font == b.font && a.sizeRole == b.sizeRole
        && a.colorAndFlags == b.colorAndFlags && a.colorRole == b.colorRole
        && a.outlineColor == b.outlineColor && a.hasOutline == b.hasOutline
        && a.x == b.x && a.y == b.y && a.width == b.width && a.cellWidth == b.cellWidth
        && a.lineHeight == b.lineHeight && a.verticalAlignmentBoxY == b.verticalAlignmentBoxY
        && a.verticalAlignmentBoxHeight == b.verticalAlignmentBoxHeight
        && a.sharpTextOffsetY == b.sharpTextOffsetY && a.sharpRightAlignX == b.sharpRightAlignX
        && a.sharpEligible == b.sharpEligible && a.hangingBullet == b.hangingBullet && a.characterX == b.characterX
        && a.characterCellX == b.characterCellX;
}

bool traceEnabled()
{
    static const bool enabled = []() {
        const char* value = std::getenv("F2CE_TEXT_TRACE");
        return value != nullptr && value[0] == '1' && value[1] == '\0';
    }();
    return enabled;
}

bool isTraceTarget(const TextRunInfo& run)
{
    static constexpr unsigned char target[] = {
        0xCD, 0xEE, 0xF0, 0xEC, 0xE0, 0xEB, 0xFC, 0xED, 0xEE,
    };
    return run.text.size() == sizeof(target)
        && std::equal(run.text.begin(), run.text.end(), reinterpret_cast<const char*>(target));
}

void traceRun(const char* stage, TextBufferId buffer, const TextRunInfo& run, const char* format, ...)
{
    static std::size_t eventCount = 0;
    if (!traceEnabled() || !isTraceTarget(run) || eventCount >= 1000) return;
    eventCount++;
    std::fprintf(stderr, "F2CE_TEXT_TRACE stage=%s key=%llu:%d:%d:CD-EE-F0-EC-E0-EB-FC-ED-EE font=%d ",
        stage, static_cast<unsigned long long>(buffer), run.x, run.y, run.font);
    va_list args;
    va_start(args, format);
    std::vfprintf(stderr, format, args);
    va_end(args);
    std::fputc('\n', stderr);
}

} // namespace

std::uint64_t textCursorCoverageKey(TextPixels cursor, unsigned char transparent,
    const std::vector<TextRecord>& records)
{
    if (!validPixels(cursor)) return 0;
    const auto intersects = [&](const TextRecord& record) {
        const auto& box = record.bounds;
        return box.width > 0 && box.height > 0
            && cursor.originX < box.x + box.width && box.x < cursor.originX + cursor.width
            && cursor.originY < box.y + box.height && box.y < cursor.originY + cursor.height;
    };
    if (std::none_of(records.begin(), records.end(), intersects)) return 0;
    std::uint64_t hash = 1469598103934665603ull;
    for (int value : { cursor.originX, cursor.originY, cursor.width, cursor.height }) {
        hash = (hash ^ static_cast<std::uint32_t>(value)) * 1099511628211ull;
    }
    for (int y = 0; y < cursor.height; ++y) {
        const auto* row = cursor.data + static_cast<std::size_t>(y) * cursor.pitch;
        for (int x = 0; x < cursor.width; ++x) {
            hash = (hash ^ (row[x] != transparent)) * 1099511628211ull;
        }
    }
    return hash == 0 ? 1 : hash;
}

bool setFont101PreviewScale(double scale, int ownerWindow)
{
    if (scale != 1.0 && scale != 1.08 && scale != 1.15 && scale != 1.22 && scale != 1.29) return false;
    gFont101PreviewScale = scale;
    gFont101PreviewOwnerWindow = ownerWindow;
    return true;
}

double font101PreviewScaleForWindow(int ownerWindow)
{
    if (gFont101PreviewOwnerWindow >= 0 && ownerWindow != gFont101PreviewOwnerWindow) return kFont101SelectedScale;
    return gFont101PreviewScale;
}

double font101PreviewScaleForRun(int ownerWindow, TextSizeRole sizeRole)
{
    return sizeRole == TextSizeRole::CompactUi ? 1.22 : font101PreviewScaleForWindow(ownerWindow);
}

int font101PreviewCoverageHeight(int lineHeight, int ownerWindow)
{
    return font101PreviewCoverageHeight(lineHeight, ownerWindow, TextSizeRole::Default);
}

int font101PreviewCoverageHeight(int lineHeight, int ownerWindow, TextSizeRole sizeRole)
{
    if (lineHeight <= 0) return 0;
    const double scale = font101PreviewScaleForRun(ownerWindow, sizeRole);
    if (scale <= 1.0) return lineHeight;
    return static_cast<int>(std::ceil((std::max(1.0, lineHeight - 0.5) * scale) + 0.5));
}

TextRect FloatingTextOutlineLayout::renderBounds(int x, int y) const
{
    return { x - offsetX, y - offsetY, bufferWidth, bufferHeight };
}

TextRect FloatingTextOutlineLayout::refreshBounds(int x, int y, int sceneOffsetX, int sceneOffsetY) const
{
    return renderBounds(x + sceneOffsetX, y + sceneOffsetY);
}

TextRect FloatingTextOutlineLayout::clipBounds(int x, int y, TextRect clip) const
{
    return intersection(renderBounds(x, y), clip);
}

std::size_t FloatingTextOutlineLayout::sourceOffset(TextRect clipped, int x, int y) const
{
    const TextRect bounds = renderBounds(x, y);
    return static_cast<std::size_t>(clipped.y - bounds.y) * bufferWidth + clipped.x - bounds.x;
}

std::size_t FloatingTextOutlineLayout::lineStartOffset(int line) const
{
    if (line < 0) return 0;
    return static_cast<std::size_t>(offsetY + legacyTopMargin + line * linePitch) * bufferWidth + offsetX;
}

int FloatingTextOutlineLayout::sharpLineOffset(int line) const
{
    return line < 0 ? 0 : line * lineOffset;
}

FloatingTextOutlineLayout floatingTextOutlineLayout(int legacyWidth, int legacyHeight,
    int lineHeight, int lines, bool hasOutline, bool modernOutline)
{
    FloatingTextOutlineLayout layout;
    layout.legacyWidth = legacyWidth;
    layout.legacyHeight = legacyHeight;
    layout.bufferWidth = legacyWidth;
    layout.bufferHeight = legacyHeight;
    layout.lineHeight = std::max(lineHeight, 0);
    layout.linePitch = modernOutline ? sharpTextLinePitch(lineHeight, true) : std::max(lineHeight + 1, 1);
    layout.legacyTopMargin = hasOutline ? 1 : 0;
    if (!modernOutline || legacyWidth <= 0 || legacyHeight <= 0 || lineHeight <= 0 || lines <= 0) return layout;
    layout.offsetX = 2;
    layout.offsetY = 2;
    layout.bufferWidth += layout.offsetX * 2;
    layout.lineOffset = std::max(std::max(0, font101PreviewCoverageHeight(lineHeight, -1) - lineHeight),
        layout.linePitch - lineHeight);
    layout.bufferHeight += layout.offsetY + lines * layout.lineOffset;
    return layout;
}

int sharpTextLinePitch(int lineHeight, bool sharpTextEnabled)
{
    if (lineHeight <= 0 || !sharpTextEnabled) return std::max(lineHeight, 0);
    return std::max(lineHeight + 1, (lineHeight * 13 + 9) / 10);
}

bool setFont101PreviewBold(bool bold, int ownerWindow)
{
    gFont101PreviewBold = bold;
    gFont101PreviewWeightOwnerWindow = ownerWindow;
    return true;
}

bool font101PreviewUsesBold(int ownerWindow)
{
    if (gFont101PreviewWeightOwnerWindow >= 0 && ownerWindow != gFont101PreviewWeightOwnerWindow) return kFont101SelectedBold;
    return gFont101PreviewBold;
}

TextLayer::TextLayer(std::size_t recordLimit)
    : recordLimit_(std::max<std::size_t>(recordLimit, 1))
{
}

bool TextLayer::capture(TextBufferId buffer, bool orphan, const TextRunInfo& run,
    TextRect bounds, TextPixels before, TextPixels after, int ownerWindow, TextBufferId ownerGeneration)
{
    if (buffer == 0 || !validPixels(before) || !validPixels(after)
        || before.width != after.width || before.height != after.height
        || before.pitch != after.pitch || before.originX != after.originX || before.originY != after.originY) {
        return false;
    }

    const TextRect clipped = intersection(bounds, { before.originX, before.originY, before.width, before.height });
    if (clipped.width <= 0 || clipped.height <= 0) return false;

    TextRecord record;
    record.buffer = buffer;
    record.orphan = orphan;
    record.ownerWindow = ownerWindow;
    record.ownerGeneration = ownerGeneration;
    record.run = run;
    record.bounds = clipped;
    record.coverage.reserve(static_cast<std::size_t>(clipped.width) * clipped.height);
    // Only changed pixels inside the clipped draw can inherit prior ink.
    // In particular, a small HUD redraw need not index the entire screen.
    const auto changed = [&](const TextPixelRecord& pixel) {
        return pixel.x >= clipped.x && pixel.y >= clipped.y
            && static_cast<std::int64_t>(pixel.x) < static_cast<std::int64_t>(clipped.x) + clipped.width
            && static_cast<std::int64_t>(pixel.y) < static_cast<std::int64_t>(clipped.y) + clipped.height
            && pixelAt(before, pixel.x, pixel.y) != pixelAt(after, pixel.x, pixel.y);
    };
    std::unordered_map<std::uint64_t, std::pair<unsigned char, unsigned char>> previous;
    for (const auto& oldRecord : records_) {
        if (oldRecord.buffer != buffer) continue;
        for (const auto& oldPixel : oldRecord.pixels) {
            if (!changed(oldPixel)) continue;
            previous[pixelKey(oldPixel.x, oldPixel.y)] = { oldPixel.after, oldPixel.before };
        }
    }

    for (int y = clipped.y; y < clipped.y + clipped.height; y++) {
        for (int x = clipped.x; x < clipped.x + clipped.width; x++) {
            const unsigned char oldValue = pixelAt(before, x, y);
            const unsigned char newValue = pixelAt(after, x, y);
            record.coverage.push_back({ x, y, newValue });
            if (oldValue == newValue) continue;

            unsigned char underlying = oldValue;
            const auto previousPixel = previous.find(pixelKey(x, y));
            if (previousPixel != previous.end() && previousPixel->second.first == oldValue) {
                underlying = previousPixel->second.second;
            }
            record.pixels.push_back({ x, y, underlying, newValue });
        }
    }

    if (record.pixels.empty()) {
        traceRun("capture_no_ink", buffer, record.run,
            "owner=%d generation=%llu bounds=%d,%d,%d,%d coverage=%zu", record.ownerWindow,
            static_cast<unsigned long long>(record.ownerGeneration), record.bounds.x, record.bounds.y,
            record.bounds.width, record.bounds.height, record.coverage.size());
        return false;
    }
    // A run's bounds include blank line-height and advance space. Replace an
    // older run only when the new draw actually changed one of its glyph pixels.
    records_.erase(std::remove_if(records_.begin(), records_.end(), [&](const TextRecord& oldRecord) {
        if (previous.empty() || oldRecord.buffer != buffer) return false;
        const bool inkOverlap = std::any_of(oldRecord.pixels.begin(), oldRecord.pixels.end(), changed);
        if (inkOverlap) {
            traceRun("retire_ink_overlap", oldRecord.buffer, oldRecord.run,
                "replaced_by=%d:%d new_ink_pixels=%zu old_ink_pixels=%zu", record.run.x, record.run.y,
                record.pixels.size(), oldRecord.pixels.size());
        }
        return inkOverlap;
    }), records_.end());
    traceRun("capture", buffer, record.run,
        "owner=%d generation=%llu bounds=%d,%d,%d,%d coverage=%zu ink=%zu", record.ownerWindow,
        static_cast<unsigned long long>(record.ownerGeneration), record.bounds.x, record.bounds.y,
        record.bounds.width, record.bounds.height, record.coverage.size(), record.pixels.size());
    records_.push_back(std::move(record));
    trim();
    return true;
}

bool TextLayer::hasOutlinedRuns(TextBufferId buffer) const
{
    return std::any_of(records_.begin(), records_.end(), [buffer](const TextRecord& record) {
        return record.buffer == buffer && record.run.hasOutline;
    });
}

bool TextLayer::refreshOutlinedRuns(TextBufferId buffer, TextPixels before, TextPixels after)
{
    if (buffer == 0 || !validPixels(before) || !validPixels(after)
        || before.width != after.width || before.height != after.height
        || before.pitch != after.pitch || before.originX != after.originX || before.originY != after.originY) return false;
    bool refreshed = false;
    for (TextRecord& record : records_) {
        if (record.buffer != buffer || !record.run.hasOutline) continue;
        const TextRect clipped = intersection(record.bounds,
            { before.originX, before.originY, before.width, before.height });
        if (clipped.width <= 0 || clipped.height <= 0) continue;
        std::unordered_map<std::uint64_t, unsigned char> originalPixels;
        originalPixels.reserve(record.pixels.size());
        for (const TextPixelRecord& pixel : record.pixels) {
            originalPixels[pixelKey(pixel.x, pixel.y)] = pixel.before;
        }
        record.bounds = clipped;
        record.pixels.clear();
        record.coverage.clear();
        record.coverage.reserve(static_cast<std::size_t>(clipped.width) * clipped.height);
        for (int y = clipped.y; y < clipped.y + clipped.height; ++y) {
            for (int x = clipped.x; x < clipped.x + clipped.width; ++x) {
                const unsigned char prior = pixelAt(before, x, y);
                const unsigned char current = pixelAt(after, x, y);
                record.coverage.push_back({ x, y, current });
                const auto original = originalPixels.find(pixelKey(x, y));
                const unsigned char underlying = original == originalPixels.end() ? prior : original->second;
                if (underlying != current) record.pixels.push_back({ x, y, underlying, current });
            }
        }
        refreshed = true;
    }
    return refreshed;
}

void TextLayer::copy(TextBufferId source, TextBufferId destination, bool destinationOrphan,
    TextRect sourceRect, int destinationX, int destinationY,
    bool transparent, unsigned char transparentIndex,
    TextPixels sourceSnapshot, TextPixels destinationBefore, TextPixels destinationAfter,
    int destinationOwnerWindow, TextBufferId destinationOwnerGeneration,
    const std::vector<TextValidationPixels>& ownerPixels)
{
    if (source == 0 || destination == 0 || !validPixels(sourceSnapshot) || !validPixels(destinationBefore)
        || !validPixels(destinationAfter) || destinationBefore.width != destinationAfter.width
        || destinationBefore.height != destinationAfter.height || destinationBefore.pitch != destinationAfter.pitch
        || sourceRect.width <= 0 || sourceRect.height <= 0) {
        return;
    }

    // Restrict source coordinates to the destination's valid area after translation.
    const std::int64_t destinationLeft = destinationBefore.originX;
    const std::int64_t destinationTop = destinationBefore.originY;
    const std::int64_t destinationRight = destinationLeft + destinationBefore.width;
    const std::int64_t destinationBottom = destinationTop + destinationBefore.height;
    const std::int64_t sourceLeft = static_cast<std::int64_t>(sourceRect.x)
        + std::max<std::int64_t>(0, destinationLeft - destinationX);
    const std::int64_t sourceTop = static_cast<std::int64_t>(sourceRect.y)
        + std::max<std::int64_t>(0, destinationTop - destinationY);
    const std::int64_t sourceRight = static_cast<std::int64_t>(sourceRect.x)
        + std::min<std::int64_t>(sourceRect.width, destinationRight - destinationX);
    const std::int64_t sourceBottom = static_cast<std::int64_t>(sourceRect.y)
        + std::min<std::int64_t>(sourceRect.height, destinationBottom - destinationY);
    if (sourceRight <= sourceLeft || sourceBottom <= sourceTop
        || sourceLeft < INT32_MIN || sourceTop < INT32_MIN
        || sourceRight > INT32_MAX || sourceBottom > INT32_MAX) {
        return;
    }

    const TextRect copiedSource = { static_cast<int>(sourceLeft), static_cast<int>(sourceTop),
        static_cast<int>(sourceRight - sourceLeft), static_cast<int>(sourceBottom - sourceTop) };
    const TextRect copiedDestination = { destinationX, destinationY, sourceRect.width, sourceRect.height };
    const std::int64_t shiftX = static_cast<std::int64_t>(destinationX) - sourceRect.x;
    const std::int64_t shiftY = static_cast<std::int64_t>(destinationY) - sourceRect.y;
    // Intersect all three views once, instead of validating every view per cell.
    const std::int64_t clipLeft = std::max({ sourceLeft, static_cast<std::int64_t>(sourceSnapshot.originX),
        static_cast<std::int64_t>(destinationBefore.originX) - shiftX, static_cast<std::int64_t>(destinationAfter.originX) - shiftX,
        static_cast<std::int64_t>(INT32_MIN) - shiftX });
    const std::int64_t clipTop = std::max({ sourceTop, static_cast<std::int64_t>(sourceSnapshot.originY),
        static_cast<std::int64_t>(destinationBefore.originY) - shiftY, static_cast<std::int64_t>(destinationAfter.originY) - shiftY,
        static_cast<std::int64_t>(INT32_MIN) - shiftY });
    const std::int64_t clipRight = std::min({ sourceRight, static_cast<std::int64_t>(sourceSnapshot.originX) + sourceSnapshot.width,
        static_cast<std::int64_t>(destinationBefore.originX) + destinationBefore.width - shiftX,
        static_cast<std::int64_t>(destinationAfter.originX) + destinationAfter.width - shiftX,
        static_cast<std::int64_t>(INT32_MAX) + 1 - shiftX });
    const std::int64_t clipBottom = std::min({ sourceBottom, static_cast<std::int64_t>(sourceSnapshot.originY) + sourceSnapshot.height,
        static_cast<std::int64_t>(destinationBefore.originY) + destinationBefore.height - shiftY,
        static_cast<std::int64_t>(destinationAfter.originY) + destinationAfter.height - shiftY,
        static_cast<std::int64_t>(INT32_MAX) + 1 - shiftY });
    // 157: what a destination pixel showed under the ink it holds now: the
    // newest destination record's first pixel at that spot with that ink.
    // Built once per copy; a scan per glyph pixel cost a floating bark ~15 ms
    // a frame, since the tile window keeps the bark's last-frame pixels.
    std::unordered_map<UnderlyingKey, unsigned char, UnderlyingKeyHash> underlyingIndex;
    bool underlyingBuilt = false;
    auto destinationUnderlying = [&]() -> const std::unordered_map<UnderlyingKey, unsigned char, UnderlyingKeyHash>& {
        if (!underlyingBuilt) {
            underlyingBuilt = true;
            for (const auto& record : records_) {
                if (record.buffer != destination || intersection(record.bounds, copiedDestination).width <= 0) continue;
                for (auto pixelIt = record.pixels.rbegin(); pixelIt != record.pixels.rend(); ++pixelIt) {
                    // A lookup only sees the palette index present before this copy.
                    if (!contains(destinationBefore, pixelIt->x, pixelIt->y)
                        || pixelAt(destinationBefore, pixelIt->x, pixelIt->y) != pixelIt->after) continue;
                    underlyingIndex[{ pixelKey(pixelIt->x, pixelIt->y), pixelIt->after }] = pixelIt->before;
                }
            }
        }
        return underlyingIndex;
    };

    std::vector<TextRecord> copies;
    for (const auto& sourceRecord : records_) {
        if (sourceRecord.buffer != source || intersection(sourceRecord.bounds, copiedSource).width <= 0) continue;
        TextRecord clone;
        clone.buffer = destination;
        clone.orphan = destinationOrphan;
        clone.ownerWindow = destinationOwnerWindow >= 0 ? destinationOwnerWindow : sourceRecord.ownerWindow;
        clone.ownerGeneration = destinationOwnerWindow >= 0 ? destinationOwnerGeneration : sourceRecord.ownerGeneration;
        clone.ownerWitnessWindow = sourceRecord.ownerWitnessGeneration != 0
            ? sourceRecord.ownerWitnessWindow : sourceRecord.ownerWindow;
        clone.ownerWitnessGeneration = sourceRecord.ownerWitnessGeneration != 0
            ? sourceRecord.ownerWitnessGeneration : sourceRecord.ownerGeneration;
        clone.run = sourceRecord.run;
        clone.ownerOffsetX = destinationOwnerWindow >= 0 ? 0 : sourceRecord.ownerOffsetX + static_cast<int>(shiftX);
        clone.ownerOffsetY = destinationOwnerWindow >= 0 ? 0 : sourceRecord.ownerOffsetY + static_cast<int>(shiftY);
        clone.run.x = static_cast<int>(static_cast<std::int64_t>(clone.run.x) + shiftX);
        if (clone.run.sharpRightAlignX >= 0) {
            clone.run.sharpRightAlignX = static_cast<int>(static_cast<std::int64_t>(clone.run.sharpRightAlignX) + shiftX);
        }
        clone.run.y = static_cast<int>(static_cast<std::int64_t>(clone.run.y) + shiftY);
        if (clone.run.verticalAlignmentBoxHeight > 0) {
            clone.run.verticalAlignmentBoxY = static_cast<int>(
                static_cast<std::int64_t>(clone.run.verticalAlignmentBoxY) + shiftY);
        }
        for (int& characterX : clone.run.characterX) characterX = static_cast<int>(static_cast<std::int64_t>(characterX) + shiftX);
        for (int& characterCellX : clone.run.characterCellX) characterCellX = static_cast<int>(static_cast<std::int64_t>(characterCellX) + shiftX);

        // Validate the complete source run against its authoritative owner.
        // A cursor may be composited into the copied scratch buffer, and a
        // clipped fragment may contain modern coverage without legacy ink.
        // Keep owner-coordinate witnesses so that coverage-only fragments
        // remain tied to the same live source run.
        bool validFragment = true;
        bool hasValidatedRunInk = false;
        int staleX = -1;
        int staleY = -1;
        int staleExpected = -1;
        int staleActual = -1;
        const TextPixels* ownerView = nullptr;
        const int witnessWindow = sourceRecord.ownerWitnessGeneration != 0
            ? sourceRecord.ownerWitnessWindow : sourceRecord.ownerWindow;
        const TextBufferId witnessGeneration = sourceRecord.ownerWitnessGeneration != 0
            ? sourceRecord.ownerWitnessGeneration : sourceRecord.ownerGeneration;
        if (witnessWindow >= 0 && witnessGeneration != 0) {
            const auto owner = std::find_if(ownerPixels.begin(), ownerPixels.end(), [&](const TextValidationPixels& candidate) {
                return candidate.buffer == witnessGeneration;
            });
            if (owner != ownerPixels.end() && validPixels(owner->pixels)) ownerView = &owner->pixels;
        }
        std::vector<TextOwnerWitness> witnesses = sourceRecord.ownerWitnesses;
        if (witnessWindow >= 0 && witnessGeneration != 0) {
            if (witnesses.empty()) {
                for (const auto& pixel : sourceRecord.pixels) {
                    const std::int64_t ownerX = static_cast<std::int64_t>(pixel.x) - sourceRecord.ownerOffsetX;
                    const std::int64_t ownerY = static_cast<std::int64_t>(pixel.y) - sourceRecord.ownerOffsetY;
                    if (ownerX < INT32_MIN || ownerX > INT32_MAX || ownerY < INT32_MIN || ownerY > INT32_MAX) {
                        validFragment = false;
                        break;
                    }
                    const TextPixels* validationView = ownerView;
                    int validationX = static_cast<int>(ownerX);
                    int validationY = static_cast<int>(ownerY);
                    if (validationView == nullptr && witnessGeneration == source) {
                        validationView = &sourceSnapshot;
                        validationX = pixel.x;
                        validationY = pixel.y;
                    }
                    if (validationView == nullptr || !contains(*validationView, validationX, validationY)
                        || pixelAt(*validationView, validationX, validationY) != pixel.after) {
                        validFragment = false;
                        staleX = pixel.x;
                        staleY = pixel.y;
                        staleExpected = pixel.after;
                        staleActual = validationView != nullptr && contains(*validationView, validationX, validationY)
                            ? pixelAt(*validationView, validationX, validationY) : -1;
                        break;
                    }
                    witnesses.push_back({ static_cast<int>(ownerX), static_cast<int>(ownerY), pixel.after });
                    if (!(transparent && pixel.after == transparentIndex)) hasValidatedRunInk = true;
                }
            } else {
                if (ownerView == nullptr && witnessGeneration == source) {
                    ownerView = &sourceSnapshot;
                }
                if (ownerView == nullptr) validFragment = false;
                for (const TextOwnerWitness& witness : witnesses) {
                    if (!validFragment) break;
                    if (!contains(*ownerView, witness.x, witness.y)
                        || pixelAt(*ownerView, witness.x, witness.y) != witness.expected) {
                        validFragment = false;
                        staleX = witness.x;
                        staleY = witness.y;
                        staleExpected = witness.expected;
                        staleActual = ownerView != nullptr && contains(*ownerView, witness.x, witness.y)
                            ? pixelAt(*ownerView, witness.x, witness.y) : -1;
                        break;
                    }
                    if (!(transparent && witness.expected == transparentIndex)) hasValidatedRunInk = true;
                }
            }
            if (witnesses.empty()) validFragment = false;
        } else {
            for (const auto& pixel : sourceRecord.pixels) {
                if (pixel.x < sourceLeft || pixel.x >= sourceRight || pixel.y < sourceTop || pixel.y >= sourceBottom) continue;
                if (!contains(sourceSnapshot, pixel.x, pixel.y)
                    || pixelAt(sourceSnapshot, pixel.x, pixel.y) != pixel.after) {
                    validFragment = false;
                    staleX = pixel.x;
                    staleY = pixel.y;
                    staleExpected = pixel.after;
                    staleActual = contains(sourceSnapshot, pixel.x, pixel.y) ? pixelAt(sourceSnapshot, pixel.x, pixel.y) : -1;
                    break;
                }
                if (!(transparent && pixel.after == transparentIndex)) hasValidatedRunInk = true;
            }
        }
        if (!validFragment) {
            traceRun("copy_skip_stale", sourceRecord.buffer, sourceRecord.run,
                "destination=%llu coord=%d,%d expected=%d actual=%d", static_cast<unsigned long long>(destination),
                staleX, staleY, staleExpected, staleActual);
            continue;
        }
        if (!hasValidatedRunInk) {
            traceRun("copy_skip_no_glyph", sourceRecord.buffer, sourceRecord.run,
                "destination=%llu transparent=%d", static_cast<unsigned long long>(destination), transparent ? 1 : 0);
            continue;
        }
        clone.ownerWitnesses = std::move(witnesses);
        if (source == destination && witnessGeneration == destination) {
            std::vector<TextOwnerWitness> updatedWitnesses;
            std::unordered_set<UnderlyingKey, UnderlyingKeyHash> seen;
            seen.reserve(clone.ownerWitnesses.size());
            auto addWitness = [&](const TextOwnerWitness& witness) {
                // Same-buffer scrolls must also distinguish the palette index.
                if (seen.insert({ pixelKey(witness.x, witness.y), witness.expected }).second) {
                    updatedWitnesses.push_back(witness);
                }
            };
            for (const TextOwnerWitness& witness : clone.ownerWitnesses) {
                const std::int64_t sourceX = static_cast<std::int64_t>(witness.x) + sourceRecord.ownerOffsetX;
                const std::int64_t sourceY = static_cast<std::int64_t>(witness.y) + sourceRecord.ownerOffsetY;
                if (sourceX >= sourceLeft && sourceX < sourceRight && sourceY >= sourceTop && sourceY < sourceBottom
                    && contains(sourceSnapshot, static_cast<int>(sourceX), static_cast<int>(sourceY))
                    && pixelAt(sourceSnapshot, static_cast<int>(sourceX), static_cast<int>(sourceY)) == witness.expected) {
                    const std::int64_t translatedX = static_cast<std::int64_t>(destinationX) + (sourceX - sourceRect.x);
                    const std::int64_t translatedY = static_cast<std::int64_t>(destinationY) + (sourceY - sourceRect.y);
                    if (translatedX >= INT32_MIN && translatedX <= INT32_MAX
                        && translatedY >= INT32_MIN && translatedY <= INT32_MAX
                        && contains(destinationAfter, static_cast<int>(translatedX), static_cast<int>(translatedY))
                        && pixelAt(destinationAfter, static_cast<int>(translatedX), static_cast<int>(translatedY)) == witness.expected) {
                        addWitness({ static_cast<int>(translatedX), static_cast<int>(translatedY), witness.expected });
                    }
                }

                bool overwritten = false;
                const std::int64_t sourceAtOldX = static_cast<std::int64_t>(sourceRect.x) + witness.x - destinationX;
                const std::int64_t sourceAtOldY = static_cast<std::int64_t>(sourceRect.y) + witness.y - destinationY;
                if (witness.x >= destinationLeft && witness.x < destinationRight
                    && witness.y >= destinationTop && witness.y < destinationBottom
                    && sourceAtOldX >= INT32_MIN && sourceAtOldX <= INT32_MAX
                    && sourceAtOldY >= INT32_MIN && sourceAtOldY <= INT32_MAX
                    && contains(sourceSnapshot, static_cast<int>(sourceAtOldX), static_cast<int>(sourceAtOldY))) {
                    const unsigned char sourceValue = pixelAt(sourceSnapshot,
                        static_cast<int>(sourceAtOldX), static_cast<int>(sourceAtOldY));
                    overwritten = !transparent || sourceValue != transparentIndex;
                }
                if (!overwritten) addWitness(witness);
            }
            clone.ownerWitnesses = std::move(updatedWitnesses);
            if (clone.ownerWitnesses.empty()) {
                traceRun("copy_skip_stale", sourceRecord.buffer, sourceRecord.run,
                    "destination=%llu reason=owner_witness_overwritten", static_cast<unsigned long long>(destination));
                continue;
            }
        }

        const auto area = static_cast<std::uint64_t>(copiedSource.width) * copiedSource.height;
        clone.coverage.reserve(static_cast<std::size_t>(std::min<std::uint64_t>(area, sourceRecord.coverage.size())));
        clone.pixels.reserve(static_cast<std::size_t>(std::min<std::uint64_t>(area, sourceRecord.pixels.size())));
        for (const auto& maskPixel : sourceRecord.coverage) {
            if (maskPixel.x < clipLeft || maskPixel.x >= clipRight || maskPixel.y < clipTop || maskPixel.y >= clipBottom) continue;
            const int destX = static_cast<int>(maskPixel.x + shiftX);
            const int destY = static_cast<int>(maskPixel.y + shiftY);
            if (pixelAt(sourceSnapshot, maskPixel.x, maskPixel.y) != maskPixel.expected) continue;
            const bool skippedByTransparency = transparent && maskPixel.expected == transparentIndex;
            if (skippedByTransparency) {
                if (pixelAt(destinationAfter, destX, destY) != pixelAt(destinationBefore, destX, destY)) continue;
            } else if (pixelAt(destinationAfter, destX, destY) != maskPixel.expected) {
                continue;
            }
            clone.coverage.push_back({ destX, destY, pixelAt(destinationAfter, destX, destY) });
        }
        for (const auto& pixel : sourceRecord.pixels) {
            if (pixel.x < clipLeft || pixel.x >= clipRight || pixel.y < clipTop || pixel.y >= clipBottom) continue;
            const int destX = static_cast<int>(pixel.x + shiftX);
            const int destY = static_cast<int>(pixel.y + shiftY);
            if (pixelAt(sourceSnapshot, pixel.x, pixel.y) != pixel.after) continue;
            if (transparent && pixel.after == transparentIndex) continue;
            const unsigned char beforeValue = pixelAt(destinationBefore, destX, destY);
            const unsigned char afterValue = pixelAt(destinationAfter, destX, destY);
            if (afterValue != pixel.after) continue;

            // Opaque copies carry the source background with the glyph. A
            // transparent copy whose source background is itself transparent
            // leaves the destination background in place.
            unsigned char underlying = pixel.before;
            if (transparent && pixel.before == transparentIndex) {
                underlying = beforeValue;
                const auto found = destinationUnderlying().find({ pixelKey(destX, destY), beforeValue });
                if (found != destinationUnderlying().end()) underlying = found->second;
            }
            clone.pixels.push_back({ destX, destY, underlying, afterValue });
        }
        if (!clone.coverage.empty()) {
            clone.bounds = coverageBounds(clone.coverage);
            traceRun("copy_clone", sourceRecord.buffer, sourceRecord.run,
                "destination=%llu new_xy=%d,%d owner=%d generation=%llu bounds=%d,%d,%d,%d coverage=%zu ink=%zu",
                static_cast<unsigned long long>(destination), clone.run.x, clone.run.y, clone.ownerWindow,
                static_cast<unsigned long long>(clone.ownerGeneration), clone.bounds.x, clone.bounds.y,
                clone.bounds.width, clone.bounds.height, clone.coverage.size(), clone.pixels.size());
            copies.push_back(std::move(clone));
        } else {
            traceRun("copy_skip_empty_mask", sourceRecord.buffer, sourceRecord.run,
                "destination=%llu", static_cast<unsigned long long>(destination));
        }
    }

    // Retire only existing destination text cells covered by the blit. This
    // keeps full-frame image copies proportional to tracked text, not pixels.
    // Clones were already snapshotted above, so same-buffer scrolls are safe.
    const std::int64_t writtenLeft = std::max({ static_cast<std::int64_t>(destinationX), destinationLeft,
        static_cast<std::int64_t>(destinationAfter.originX), transparent ? static_cast<std::int64_t>(sourceSnapshot.originX) + shiftX : INT64_MIN });
    const std::int64_t writtenTop = std::max({ static_cast<std::int64_t>(destinationY), destinationTop,
        static_cast<std::int64_t>(destinationAfter.originY), transparent ? static_cast<std::int64_t>(sourceSnapshot.originY) + shiftY : INT64_MIN });
    const std::int64_t writtenRight = std::min({ static_cast<std::int64_t>(destinationX) + sourceRect.width, destinationRight,
        static_cast<std::int64_t>(destinationAfter.originX) + destinationAfter.width,
        transparent ? static_cast<std::int64_t>(sourceSnapshot.originX) + sourceSnapshot.width + shiftX : INT64_MAX });
    const std::int64_t writtenBottom = std::min({ static_cast<std::int64_t>(destinationY) + sourceRect.height, destinationBottom,
        static_cast<std::int64_t>(destinationAfter.originY) + destinationAfter.height,
        transparent ? static_cast<std::int64_t>(sourceSnapshot.originY) + sourceSnapshot.height + shiftY : INT64_MAX });
    for (auto recordIt = records_.begin(); recordIt != records_.end();) {
        if (recordIt->buffer != destination || intersection(recordIt->bounds, copiedDestination).width <= 0) {
            ++recordIt;
            continue;
        }
        const auto& bounds = recordIt->bounds;
        if (!transparent && bounds.x >= writtenLeft && bounds.y >= writtenTop
            && static_cast<std::int64_t>(bounds.x) + bounds.width <= writtenRight
            && static_cast<std::int64_t>(bounds.y) + bounds.height <= writtenBottom
            && !(traceEnabled() && isTraceTarget(recordIt->run))) {
            recordIt = records_.erase(recordIt);
            continue;
        }
        auto wasWritten = [&](int x, int y) {
            if (x < writtenLeft || x >= writtenRight || y < writtenTop || y >= writtenBottom) return false;
            if (!transparent) return true;
            return pixelAt(sourceSnapshot, static_cast<int>(static_cast<std::int64_t>(x) - shiftX),
                static_cast<int>(static_cast<std::int64_t>(y) - shiftY)) != transparentIndex;
        };
        const bool traceRelevant = traceEnabled() && isTraceTarget(recordIt->run);
        const std::size_t oldCoverageCount = recordIt->coverage.size();
        const std::size_t oldPixelCount = recordIt->pixels.size();
        auto& mask = recordIt->coverage;
        mask.erase(std::remove_if(mask.begin(), mask.end(), [&](const TextPixelCoverage& pixel) {
            return wasWritten(pixel.x, pixel.y);
        }), mask.end());
        auto& pixels = recordIt->pixels;
        pixels.erase(std::remove_if(pixels.begin(), pixels.end(), [&](const TextPixelRecord& pixel) {
            return wasWritten(pixel.x, pixel.y);
        }), pixels.end());
        if (traceRelevant) {
            traceRun("known_blit_clip", recordIt->buffer, recordIt->run,
                "kind=copy source=%llu destination=%llu rect=%d,%d,%d,%d coverage_removed=%zu ink_removed=%zu remaining_coverage=%zu remaining_ink=%zu",
                static_cast<unsigned long long>(source), static_cast<unsigned long long>(destination), destinationX, destinationY,
                sourceRect.width, sourceRect.height, oldCoverageCount - mask.size(), oldPixelCount - pixels.size(),
                mask.size(), pixels.size());
        }
        recordIt->bounds = coverageBounds(mask);
        if (mask.empty()) recordIt = records_.erase(recordIt);
        else ++recordIt;
    }
    std::vector<unsigned char> occupied;
    for (auto& clone : copies) {
        // A cursor save-under/restore copies a text run back in pieces. Joining a
        // piece to the run it came from keeps the count of records (and the
        // oldest-first trim below) from growing with every mouse move.
        auto same = std::find_if(records_.begin(), records_.end(), [&clone](const TextRecord& old) {
            return old.buffer == clone.buffer && old.orphan == clone.orphan
                && old.ownerWindow == clone.ownerWindow && old.ownerGeneration == clone.ownerGeneration
                && old.ownerWitnessWindow == clone.ownerWitnessWindow
                && old.ownerWitnessGeneration == clone.ownerWitnessGeneration
                && old.ownerOffsetX == clone.ownerOffsetX && old.ownerOffsetY == clone.ownerOffsetY
                && sameRun(old.run, clone.run);
        });
        if (same == records_.end()) {
            records_.push_back(std::move(clone));
            continue;
        }
        appendNewCells(same->coverage, clone.coverage, occupied);
        appendNewCells(same->pixels, clone.pixels, occupied);
        appendNewCells(same->ownerWitnesses, clone.ownerWitnesses, occupied);
        same->bounds = coverageBounds(same->coverage);
    }
    trim();
}

void TextLayer::overwrite(TextBufferId destination, TextRect destinationRect,
    TextPixels sourceSnapshot, bool transparent, unsigned char transparentIndex)
{
    if (destination == 0 || destinationRect.width <= 0 || destinationRect.height <= 0) return;
    const std::int64_t right = static_cast<std::int64_t>(destinationRect.x) + destinationRect.width;
    const std::int64_t bottom = static_cast<std::int64_t>(destinationRect.y) + destinationRect.height;
    for (auto recordIt = records_.begin(); recordIt != records_.end();) {
        if (recordIt->buffer != destination || intersection(recordIt->bounds, destinationRect).width <= 0) {
            ++recordIt;
            continue;
        }
        auto wasWritten = [&](int x, int y) {
            if (x < destinationRect.x || y < destinationRect.y || x >= right || y >= bottom) return false;
            if (!transparent) return true;
            const std::int64_t sourceX = static_cast<std::int64_t>(sourceSnapshot.originX) + x - destinationRect.x;
            const std::int64_t sourceY = static_cast<std::int64_t>(sourceSnapshot.originY) + y - destinationRect.y;
            if (sourceX < INT32_MIN || sourceX > INT32_MAX || sourceY < INT32_MIN || sourceY > INT32_MAX) return false;
            const int sx = static_cast<int>(sourceX);
            const int sy = static_cast<int>(sourceY);
            if (!contains(sourceSnapshot, sx, sy)) return false;
            return pixelAt(sourceSnapshot, sx, sy) != transparentIndex;
        };
        const bool traceRelevant = traceEnabled() && isTraceTarget(recordIt->run);
        const std::size_t oldCoverageCount = recordIt->coverage.size();
        const std::size_t oldPixelCount = recordIt->pixels.size();
        auto& mask = recordIt->coverage;
        mask.erase(std::remove_if(mask.begin(), mask.end(), [&](const TextPixelCoverage& pixel) {
            return wasWritten(pixel.x, pixel.y);
        }), mask.end());
        auto& pixels = recordIt->pixels;
        pixels.erase(std::remove_if(pixels.begin(), pixels.end(), [&](const TextPixelRecord& pixel) {
            return wasWritten(pixel.x, pixel.y);
        }), pixels.end());
        if (traceRelevant) {
            traceRun("known_blit_clip", recordIt->buffer, recordIt->run,
                "kind=overwrite rect=%d,%d,%d,%d transparent=%d coverage_removed=%zu ink_removed=%zu remaining_coverage=%zu remaining_ink=%zu",
                destinationRect.x, destinationRect.y, destinationRect.width, destinationRect.height, transparent ? 1 : 0,
                oldCoverageCount - mask.size(), oldPixelCount - pixels.size(), mask.size(), pixels.size());
        }
        recordIt->bounds = coverageBounds(mask);
        if (mask.empty()) recordIt = records_.erase(recordIt);
        else ++recordIt;
    }
}

void TextLayer::eraseBuffer(TextBufferId buffer)
{
    records_.erase(std::remove_if(records_.begin(), records_.end(), [buffer](const TextRecord& record) {
        if (record.buffer == buffer) {
            traceRun("erase_buffer", record.buffer, record.run, "owner=%d generation=%llu",
                record.ownerWindow, static_cast<unsigned long long>(record.ownerGeneration));
        }
        return record.buffer == buffer;
    }), records_.end());
}

void TextLayer::eraseTextRuns(TextBufferId buffer, const std::string& prefix)
{
    records_.erase(std::remove_if(records_.begin(), records_.end(), [&buffer, &prefix](const TextRecord& record) {
        return record.buffer == buffer && record.run.text.compare(0, prefix.size(), prefix) == 0;
    }), records_.end());
}

void TextLayer::eraseOwner(int window, TextBufferId generation)
{
    records_.erase(std::remove_if(records_.begin(), records_.end(), [window, generation](const TextRecord& record) {
        if (record.ownerWindow == window && record.ownerGeneration == generation) {
            traceRun("erase_owner", record.buffer, record.run, "owner=%d generation=%llu",
                record.ownerWindow, static_cast<unsigned long long>(record.ownerGeneration));
        }
        return record.ownerWindow == window && record.ownerGeneration == generation;
    }), records_.end());
}

std::vector<TextRestorePixel> TextLayer::restorationPixels(TextBufferId buffer,
    TextPixels current, bool includeOrphans, bool sharpEligibleOnly)
{
    return restorationPixels(buffer, current, {}, includeOrphans, sharpEligibleOnly);
}

std::vector<TextRestorePixel> TextLayer::restorationPixels(TextBufferId buffer,
    TextPixels current, const std::vector<TextValidationPixels>& ownerPixels,
    bool includeOrphans, bool sharpEligibleOnly, bool collectPixels)
{
    std::vector<TextRestorePixel> result;
    if (buffer == 0 || !validPixels(current)) return result;
    for (auto recordIt = records_.begin(); recordIt != records_.end();) {
        if (recordIt->buffer != buffer || (recordIt->orphan && !includeOrphans)) {
            ++recordIt;
            continue;
        }
        const auto& pixels = recordIt->pixels;
        bool valid = !recordIt->coverage.empty() && (!pixels.empty() || !recordIt->ownerWitnesses.empty());
        const TextPixels* validation = &current;
        TextBufferId validationBuffer = buffer;
        int validationOffsetX = 0;
        int validationOffsetY = 0;
        if (recordIt->ownerWindow >= 0 && recordIt->ownerGeneration != buffer) {
            for (const TextValidationPixels& owner : ownerPixels) {
                if (owner.buffer == recordIt->ownerGeneration && validPixels(owner.pixels)) {
                    validation = &owner.pixels;
                    validationBuffer = owner.buffer;
                    validationOffsetX = recordIt->ownerOffsetX;
                    validationOffsetY = recordIt->ownerOffsetY;
                    break;
                }
            }
        }
        if (valid && !recordIt->ownerWitnesses.empty()) {
            const TextPixels* witnessView = nullptr;
            if (recordIt->ownerWitnessGeneration == buffer) {
                witnessView = &current;
            } else {
                for (const TextValidationPixels& owner : ownerPixels) {
                    if (owner.buffer == recordIt->ownerWitnessGeneration && validPixels(owner.pixels)) {
                        witnessView = &owner.pixels;
                        break;
                    }
                }
            }
            if (witnessView == nullptr) valid = false;
            for (const TextOwnerWitness& witness : recordIt->ownerWitnesses) {
                if (!valid) break;
                if (!contains(*witnessView, witness.x, witness.y)
                    || pixelAt(*witnessView, witness.x, witness.y) != witness.expected) {
                    valid = false;
                    traceRun("validity_prune", recordIt->buffer, recordIt->run,
                        "reason=owner_witness_mismatch coord=%d,%d expected=%u actual=%d validation_buffer=%llu owner=%d generation=%llu",
                        witness.x, witness.y, static_cast<unsigned int>(witness.expected),
                        contains(*witnessView, witness.x, witness.y)
                            ? pixelAt(*witnessView, witness.x, witness.y) : -1,
                        static_cast<unsigned long long>(recordIt->ownerWitnessGeneration), recordIt->ownerWitnessWindow,
                        static_cast<unsigned long long>(recordIt->ownerWitnessGeneration));
                }
            }
        }
        if (valid) {
            for (const auto& pixel : pixels) {
                const int validationX = pixel.x - validationOffsetX;
                const int validationY = pixel.y - validationOffsetY;
                if (!contains(*validation, validationX, validationY)
                    || pixelAt(*validation, validationX, validationY) != pixel.after) {
                    valid = false;
                    const int actual = contains(*validation, validationX, validationY)
                        ? pixelAt(*validation, validationX, validationY) : -1;
                    traceRun("validity_prune", recordIt->buffer, recordIt->run,
                        "reason=%s coord=%d,%d validation_coord=%d,%d expected=%u actual=%d validation_buffer=%llu owner=%d generation=%llu offset=%d,%d",
                        validationBuffer == recordIt->buffer ? "screen_pixel_mismatch" : "owner_pixel_mismatch",
                        pixel.x, pixel.y, validationX, validationY, static_cast<unsigned int>(pixel.after), actual,
                        static_cast<unsigned long long>(validationBuffer), recordIt->ownerWindow,
                        static_cast<unsigned long long>(recordIt->ownerGeneration), validationOffsetX, validationOffsetY);
                    break;
                }
            }
        }
        if (!valid) {
            if (pixels.empty() || recordIt->coverage.empty()) {
                traceRun("validity_prune", recordIt->buffer, recordIt->run,
                    "reason=empty_record coverage=%zu ink=%zu owner=%d generation=%llu",
                    recordIt->coverage.size(), pixels.size(), recordIt->ownerWindow,
                    static_cast<unsigned long long>(recordIt->ownerGeneration));
            }
            recordIt = records_.erase(recordIt);
            continue;
        }
        if (collectPixels && (!sharpEligibleOnly || recordIt->run.sharpEligible)) {
            for (const auto& pixel : pixels) {
                result.push_back({ pixel.x, pixel.y, pixel.before, recordIt->ownerWindow, recordIt->ownerGeneration });
            }
        }
        ++recordIt;
    }
    return result;
}

const std::vector<TextRecord>& TextLayer::records() const
{
    return records_;
}

std::size_t TextLayer::size() const
{
    return records_.size();
}

void TextLayer::trim()
{
    if (records_.size() > recordLimit_) {
        records_.erase(records_.begin(), records_.begin() + (records_.size() - recordLimit_));
    }
}

} // namespace scene
} // namespace fallout
