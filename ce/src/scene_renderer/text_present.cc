#include "text_present.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <stdio.h>

#include <SDL.h>

#include "../color.h"
#include "../dev_output.h"
#include "../map.h"
#include "../scene/scene_overlay.h"
#include "../scene/scene_view.h"
#include "../scene/text_capture.h"
#include "../settings.h"
#include "../svga.h"
#include "../window_manager.h"
#include "context.h"
#include "post.h"
#include "scene_draw.h"
#include "sharp_frame_scan.h"

namespace fallout {
namespace scene_renderer {
namespace {

bool gSharpTextFailureLogged = false;
// 219: the keys of the two cached layers and whether one is stored.
// - The static layer (the masked game picture) changes only when the shown
//   pixels' indices or the non-cycling palette colors do.
// - The glyph layer changes when captured text or cursor occlusion changes.
// The palette's cycling entries (cycle.cc recolors 229-254, the bar's
// pulsing lights) change color every frame while their indices stay; those
// pixels ride the dynamic box instead of the keys.
unsigned long long gSharpStaticKey = 0;
bool gSharpStaticKeyValid = false;
unsigned long long gSharpGlyphKey = 0;
bool gSharpGlyphKeyValid = false;
int gSharpTextCacheHits = 0;
int gSharpTextCacheMisses = 0;
// The iso window's shown bytes, as this frame's scan read them (the mask
// rule the overlay draw applies).
std::vector<unsigned char> gSharpShownMask;
bool gSharpShownMaskValid = false;

PreparedSharpTextFrame& preparedFrameStorage()
{
    static PreparedSharpTextFrame value;
    return value;
}

SharpFrameScanner gSharpScanner;
using SharpFrameScan = SharpFrameScanner::Result;

// The glyph layer's key: the static one plus everything the glyph renderer
// reads from the captured runs.
unsigned long long sharpGlyphKey(unsigned long long staticKey, const std::vector<scene::TextRecord>& records)
{
    unsigned long long hash = staticKey;
    auto mix = [&hash](const void* data, size_t size) {
        const unsigned char* bytes = static_cast<const unsigned char*>(data);
        for (size_t index = 0; index < size; index++) {
            hash = (hash ^ bytes[index]) * 1099511628211ull;
        }
    };
    // The base overlay patches mouse movement separately, but the cached
    // glyph texture contains the cursor's old per-pixel clipping mask.
    TextCursorSnapshot cursor = {};
    const std::uint64_t cursorCoverage = textCaptureGetCursorSnapshot(&cursor) && cursor.visible
        ? scene::textCursorCoverageKey(
              { cursor.pixels, cursor.width, cursor.height, cursor.pitch, cursor.x, cursor.y },
              cursor.transparentIndex, records)
        : 0;
    mix(&cursorCoverage, sizeof(cursorCoverage));
    const size_t recordCount = records.size();
    mix(&recordCount, sizeof(recordCount));
    for (const scene::TextRecord& record : records) {
        mix(record.run.text.data(), record.run.text.size());
        const int fields[17] = {
            record.run.font, static_cast<int>(record.run.sizeRole),
            static_cast<int>(record.run.colorAndFlags), static_cast<int>(record.run.colorRole),
            static_cast<int>(record.run.outlineColor), record.run.hasOutline ? 1 : 0,
            record.run.x, record.run.y, record.run.width, record.run.cellWidth,
            record.run.lineHeight, record.run.verticalAlignmentBoxY,
            record.run.verticalAlignmentBoxHeight, record.run.sharpTextOffsetY,
            record.run.sharpRightAlignX, record.run.sharpEligible ? 1 : 0, record.run.hangingBullet ? 1 : 0,
        };
        mix(fields, sizeof(fields));
        mix(&record.bounds, sizeof(record.bounds));
        mix(record.run.characterX.data(), record.run.characterX.size() * sizeof(int));
        mix(record.run.characterCellX.data(), record.run.characterCellX.size() * sizeof(int));
    }
    return hash;
}

// The glyph layer from the captured runs: visibility masks, the render, and
// the frame keeps the runs and masks for the cycling-colors patch.
bool renderGlyphOverlay(const std::vector<scene::TextRecord>& records, PreparedSharpTextFrame& output,
    int physicalWidth, int physicalHeight, const unsigned char* paletteRgb, int paletteEntries)
{
    std::vector<scene::TextVisibilityMask> masks(records.size());
    for (std::size_t index = 0; index < records.size(); ++index) {
        if (!scene::textCaptureVisibilityMask(records[index], output.width, output.height, &masks[index])) return false;
    }
    if (!renderSharpText(records, output.width, output.height, physicalWidth, physicalHeight,
            paletteRgb, paletteEntries, masks, &output.overlay)) return false;
    output.records = records;
    output.masks = std::move(masks);
    output.runCount = static_cast<unsigned int>(records.size());
    output.glyphCount = 0;
    for (const scene::TextRecord& record : records) {
        output.glyphCount += static_cast<unsigned int>(record.run.text.size());
    }
    return true;
}

// The cycling colors' box, straight over the cached quad texture: expand,
// text-restore and mask just the box, then upload it at its offset. The
// cached layers and the text pixels inside the box come from the frame the
// cache was built from, which the keys just matched.
void patchCyclingRegion(SDL_Surface* indexedSurface, SDL_Surface* rgbaSurface,
    const std::vector<scene::TextRecord>& records, const std::vector<scene::TextVisibilityMask>& masks,
    const unsigned char* paletteRgb, int paletteEntries, const SharpFrameScan& scan)
{
    if (!gSharpShownMaskValid || scan.dynamicX1 < scan.dynamicX0) return;
    const int width = indexedSurface->w;
    const int height = indexedSurface->h;
    const int x0 = std::max(0, scan.dynamicX0);
    const int y0 = std::max(0, scan.dynamicY0);
    const int x1 = std::min(width - 1, scan.dynamicX1);
    const int y1 = std::min(height - 1, scan.dynamicY1);
    if (x1 < x0 || y1 < y0) return;
    SDL_Rect rect = { x0, y0, x1 - x0 + 1, y1 - y0 + 1 };
    if (SDL_BlitSurface(indexedSurface, &rect, rgbaSurface, &rect) != 0) return;
    const unsigned char* indices = static_cast<const unsigned char*>(indexedSurface->pixels);
    const int indexPitch = indexedSurface->pitch;
    unsigned char* rgba = static_cast<unsigned char*>(rgbaSurface->pixels);
    const int rgbaPitch = rgbaSurface->pitch;
    PreparedSharpTextFrame& frame = preparedFrameStorage();
    // A partial upload must also advance the saved source and restored
    // pixels used by capture and by the next overlay fallback.
    for (int y = y0; y <= y1; ++y) {
        const size_t indexOffset = static_cast<size_t>(y) * indexPitch + x0;
        const size_t savedRgbaOffset = static_cast<size_t>(y) * frame.rgbaPitch + x0 * 4;
        const auto* rgbaRow = rgba + static_cast<size_t>(y) * rgbaPitch + x0 * 4;
        std::memcpy(frame.originalIndices.data() + indexOffset, indices + indexOffset, rect.w);
        std::memcpy(frame.restoredIndices.data() + indexOffset, indices + indexOffset, rect.w);
        std::memcpy(frame.originalRgba.data() + savedRgbaOffset, rgbaRow, rect.w * 4);
    }
    // The text restores inside the box: the same rule the full prepare
    // applies, restricted to it.
    for (size_t index = 0; index < records.size() && index < masks.size(); index++) {
        const scene::TextRecord& record = records[index];
        const scene::TextVisibilityMask& mask = masks[index];
        for (const scene::TextPixelRecord& pixel : record.pixels) {
            if (pixel.x < x0 || pixel.x > x1 || pixel.y < y0 || pixel.y > y1) continue;
            if (pixel.x < 0 || pixel.y < 0 || pixel.x >= width || pixel.y >= height
                || pixel.x >= mask.bounds.x + mask.bounds.width || pixel.y >= mask.bounds.y + mask.bounds.height
                || !mask.visibleAt(pixel.x, pixel.y)
                || indices[static_cast<size_t>(pixel.y) * indexPitch + pixel.x] != pixel.after
                || pixel.before >= paletteEntries) continue;
            frame.restoredIndices[static_cast<size_t>(pixel.y) * indexPitch + pixel.x] = pixel.before;
            unsigned char* rgbaPixel = rgba + static_cast<size_t>(pixel.y) * rgbaPitch + pixel.x * 4;
            const unsigned char* color = paletteRgb + pixel.before * 3;
            rgbaPixel[0] = color[0];
            rgbaPixel[1] = color[1];
            rgbaPixel[2] = color[2];
            rgbaPixel[3] = 255;
        }
    }
    // The overlay's own mask rule over the box. The row pointer starts at the
    // box's left column: from column 0 it masked a strip at the screen's left
    // edge instead, and the box's own see-through pixels kept the opaque
    // palette black (the black box around the scroll cursor at the map edge).
    for (int y = y0; y <= y1; y++) {
        const unsigned char* index = indices + static_cast<size_t>(y) * indexPitch;
        const unsigned char* shown = gSharpShownMask.data() + static_cast<size_t>(y) * width;
        unsigned char* pixel = rgba + static_cast<size_t>(y) * rgbaPitch + static_cast<size_t>(x0) * 4;
        auto* saved = frame.restoredRgba.data() + static_cast<size_t>(y) * frame.rgbaPitch + x0 * 4;
        std::memcpy(saved, pixel, rect.w * 4);
        for (int x = x0; x <= x1; x++, pixel += 4) {
            if (scene::overlayPixelIsTransparent(shown[x], index[x])) {
                pixel[0] = pixel[1] = pixel[2] = pixel[3] = 0;
            } else {
                pixel[3] = 255;
            }
        }
    }
    updateSceneOverlayRegion(rgba + static_cast<size_t>(y0) * rgbaPitch + x0 * 4,
        rgbaPitch, x0, y0, rect.w, rect.h);
}

// Copy and mask in one pass while retaining the unmasked frame for fallback.
void copyMaskedOverlay(const PreparedSharpTextFrame& frame, const unsigned char* shown,
    std::vector<unsigned char>& overlay)
{
    for (int y = 0; y < frame.height; ++y) {
        const auto* indices = frame.restoredIndices.data() + static_cast<std::size_t>(y) * frame.indexPitch;
        const auto* src = frame.restoredRgba.data() + static_cast<std::size_t>(y) * frame.rgbaPitch;
        auto* dst = overlay.data() + static_cast<std::size_t>(y) * frame.rgbaPitch;
        const auto* mask = shown + static_cast<std::size_t>(y) * frame.width;
        int x = 0;
        for (; x + 8 <= frame.width; x += 8) {
            std::uint64_t indexBlock, maskBlock;
            std::memcpy(&indexBlock, indices + x, sizeof(indexBlock));
            std::memcpy(&maskBlock, mask + x, sizeof(maskBlock));
            if (indexBlock == 0 && maskBlock == 0x0101010101010101ull) {
                std::memset(dst + x * 4, 0, 8 * 4);
                continue;
            }
            for (int i = x; i < x + 8; ++i) {
                if (scene::overlayPixelIsTransparent(mask[i], indices[i])) {
                    std::memset(dst + i * 4, 0, 4);
                } else {
                    std::memcpy(dst + i * 4, src + i * 4, 3);
                    dst[i * 4 + 3] = 255;
                }
            }
        }
        for (; x < frame.width; ++x) {
            if (scene::overlayPixelIsTransparent(mask[x], indices[x])) {
                std::memset(dst + x * 4, 0, 4);
            } else {
                std::memcpy(dst + x * 4, src + x * 4, 3);
                dst[x * 4 + 3] = 255;
            }
        }
        std::memcpy(dst + frame.width * 4, src + frame.width * 4, frame.rgbaPitch - frame.width * 4);
    }
}

} // namespace

void disableSharpText(const char* message)
{
    settings.scene3d.sharp_text = false;
    preparedFrameStorage().active = false;
    preparedFrameStorage().drawn = false;
    gSharpStaticKeyValid = false;
    gSharpGlyphKeyValid = false;
    if (gSharpTextFailureLogged) return;
    gSharpTextFailureLogged = true;
    const char* reason = message != nullptr ? message : "rendering failed";
    fprintf(stderr, "sharp text: %s; using pixel text\n", reason);
    fflush(stderr);
    // The owner never sees stderr: the failure also goes to the logs folder.
    if (FILE* log = fopen((dev_output::outputDirectory("logs") / "scene.log").string().c_str(), "a")) {
        fprintf(log, "sharp text: %s; using pixel text\n", reason);
        fclose(log);
    }
}

bool prepareSharpTextForPresent(SDL_Surface* indexedSurface, SDL_Surface* rgbaSurface, bool enabled)
{
    const auto started = std::chrono::steady_clock::now();
    PreparedSharpTextFrame& output = preparedFrameStorage();
    output.active = false;
    output.drawn = false;
    output.cached = false;
    output.runCount = 0;
    output.glyphCount = 0;
    output.restoredPixelCount = 0;
    output.prepareMilliseconds = 0.0;
    if (settings.scene3d.sharp_text && !sharpTextLanguageSupported(settings.system.language)) {
        prepareSharpTextFrame(nullptr, 0, 0, 0, nullptr, 0, 0, 0, nullptr, 0, false);
        disableSharpText("unsupported language; using pixel text (English/Russian only)");
        return false;
    }
    if (!enabled || !scene::sharpTextWanted() || indexedSurface == nullptr || rgbaSurface == nullptr) {
        prepareSharpTextFrame(nullptr, 0, 0, 0, nullptr, 0, 0, 0, nullptr, 0, false);
        return false;
    }

    const scene::TextBufferId buffer = textCaptureBufferId(indexedSurface->pixels);
    if (buffer == 0) return false;
    // The restoration call prunes records whose pixels no longer match.
    const std::vector<scene::TextRecord> records = scene::textCaptureValidatedSharpRecords(buffer);
    if (records.empty()) {
        prepareSharpTextFrame(nullptr, 0, 0, 0, nullptr, 0, 0, 0, nullptr, 0, false);
        return false;
    }
    int physicalWidth = 0;
    int physicalHeight = 0;
    if (!sharpTextOutputSize(&physicalWidth, &physicalHeight)) {
        disableSharpText("could not determine output size");
        return false;
    }
    SDL_Palette* palette = indexedSurface->format != nullptr ? indexedSurface->format->palette : nullptr;
    if (palette == nullptr || palette->colors == nullptr || palette->ncolors <= 0) {
        disableSharpText("game palette unavailable");
        return false;
    }
    unsigned char paletteRgb[256 * 3] = {};
    const int paletteEntries = std::min(256, palette->ncolors);
    for (int index = 0; index < paletteEntries; ++index) {
        paletteRgb[index * 3] = palette->colors[index].r;
        paletteRgb[index * 3 + 1] = palette->colors[index].g;
        paletteRgb[index * 3 + 2] = palette->colors[index].b;
    }
    // 219: two cached layers. The static layer (the masked game picture in
    // the quad texture) and the glyph layer (the sharp text texture) rebuild
    // only when their own inputs change; the palette's cycling colors patch
    // their small region straight over the cached texture.
    const unsigned char* indicesData = static_cast<const unsigned char*>(indexedSurface->pixels);
    gSharpShownMask.resize(static_cast<size_t>(indexedSurface->w) * indexedSurface->h);
    gSharpShownMaskValid = scene::buildOverlayMask(gSharpShownMask.data(), indexedSurface->w, indexedSurface->h);
    TextCursorSnapshot cursor = {};
    const bool cursorAvailable = textCaptureGetCursorSnapshot(&cursor);
    const SharpFrameScan scan = gSharpScanner.scan(indicesData,
        indexedSurface->w, indexedSurface->h, indexedSurface->pitch,
        physicalWidth, physicalHeight, paletteRgb, paletteEntries,
        gSharpShownMaskValid ? gSharpShownMask.data() : nullptr, cursorAvailable ? &cursor : nullptr);
    const int* gSharpCursorBox = gSharpScanner.cursorBox();
    const int* gSharpPrevCursorBox = gSharpScanner.previousCursorBox();
    const unsigned long long glyphKey = sharpGlyphKey(scan.staticKey, records);
    // The stored keys imply the layers exist at these dims: they are stored
    // only by the full build that left the textures in place.
    const bool sameFrame = output.width == indexedSurface->w && output.height == indexedSurface->h
        && output.indexPitch == indexedSurface->pitch;
    // 157 diagnostics: F2CE_NO_SHARP_CACHE forces the full rebuild each frame.
    const bool cacheAllowed = SDL_getenv("F2CE_NO_SHARP_CACHE") == nullptr;
    const bool staticHit = scan.maskAvailable && cacheAllowed && gSharpStaticKeyValid && gSharpStaticKey == scan.staticKey && sameFrame;
    const bool glyphHit = scan.maskAvailable && cacheAllowed && gSharpGlyphKeyValid && gSharpGlyphKey == glyphKey && sameFrame;
    const auto patchChanges = [&]() {
        if (!scan.maskAvailable) return;
        if (scan.hasDynamic() && scan.cyclingPaletteChanged) {
            patchCyclingRegion(indexedSurface, rgbaSurface, output.records, output.masks,
                paletteRgb, paletteEntries, scan);
        }
        const bool sameCursorBox = std::equal(gSharpPrevCursorBox, gSharpPrevCursorBox + 4, gSharpCursorBox);
        for (const int* box : { gSharpPrevCursorBox, gSharpCursorBox }) {
            if (sameCursorBox && box == gSharpPrevCursorBox) continue;
            if (box[2] < box[0]) continue;
            SharpFrameScan cursorPatch;
            cursorPatch.dynamicX0 = box[0]; cursorPatch.dynamicY0 = box[1];
            cursorPatch.dynamicX1 = box[2]; cursorPatch.dynamicY1 = box[3];
            patchCyclingRegion(indexedSurface, rgbaSurface, output.records, output.masks,
                paletteRgb, paletteEntries, cursorPatch);
        }
    };
    if (staticHit && glyphHit) {
        // The picture is byte-for-byte the one the cached layers were built
        // from. The moving small parts patch straight over the cached
        // texture: the palette's cycling colors and the mouse cursor.
        patchChanges();
        output.active = true;
        output.drawn = false;
        output.cached = true;
        output.prepareMilliseconds = 0.0;
        gSharpTextCacheHits++;
        return true;
    }
    gSharpTextCacheMisses++;
    {
        static int reports = 0;
        if (getenv("F2CE_PERF") != nullptr && ++reports % 120 == 0) {
            printf("perf sharp cache hits=%d misses=%d static=%llx (stored %llx valid=%d) glyph=%llx (stored %llx valid=%d) maskAv=%d iso=%d\n",
                gSharpTextCacheHits, gSharpTextCacheMisses,
                scan.staticKey, gSharpStaticKey, gSharpStaticKeyValid ? 1 : 0,
                glyphKey, gSharpGlyphKey, gSharpGlyphKeyValid ? 1 : 0,
                scan.maskAvailable ? 1 : 0, gIsoWindow);
        }
    }
    if (staticHit) {
        // The game's picture is unchanged; only the text records moved. The
        // frame copies and the restore are still good - rebuild the glyphs.
        gSharpGlyphKeyValid = true;
        gSharpGlyphKey = glyphKey;
        // 233: the top of this function cleared active; without this the draw
        // below found the frame inactive and switched sharp text off.
        output.active = true;
        output.cached = true;
        if (!renderGlyphOverlay(records, output, physicalWidth, physicalHeight, paletteRgb, paletteEntries)) {
            disableSharpText("capture or glyph rendering failed");
            return false;
        }
        patchChanges();
        const PreparedSharpTextFrame& frame = preparedSharpTextFrame();
        if (!uploadSharpTextOverlay(frame.overlay)) {
            disableSharpText("OpenGL texture upload failed");
            return false;
        }
        output.prepareMilliseconds = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - started).count();
        return true;
    }
    gSharpStaticKeyValid = true;
    gSharpStaticKey = scan.staticKey;
    gSharpGlyphKeyValid = true;
    gSharpGlyphKey = glyphKey;
    if (SDL_BlitSurface(indexedSurface, nullptr, rgbaSurface, nullptr) != 0) {
        disableSharpText("palette expansion failed");
        return false;
    }
    if (!prepareSharpTextFrame(indicesData,
            indexedSurface->w, indexedSurface->h, indexedSurface->pitch,
            static_cast<const unsigned char*>(rgbaSurface->pixels), rgbaSurface->pitch,
            physicalWidth, physicalHeight, paletteRgb, paletteEntries, true)) {
        disableSharpText("capture or glyph rendering failed");
        return false;
    }
    const PreparedSharpTextFrame& frame = preparedSharpTextFrame();
    if (!frame.active) return false;
    if (!uploadSharpTextOverlay(frame.overlay)) {
        disableSharpText("OpenGL texture upload failed");
        return false;
    }
    output.prepareMilliseconds = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - started).count();
    return true;
}

bool drawPreparedSharpTextOverlay()
{
    PreparedSharpTextFrame& output = preparedFrameStorage();
    if (!output.active || !drawSharpTextOverlay()) return false;
    output.drawn = true;
    return true;
}

bool prepareSharpTextFrame(const unsigned char* indices, int width, int height, int indexPitch,
    const unsigned char* rgba, int rgbaPitch, int physicalWidth, int physicalHeight,
    const unsigned char* paletteRgb, int paletteEntries, bool enabled)
{
    PreparedSharpTextFrame& output = preparedFrameStorage();
    output.active = false;
    output.drawn = false;
    output.cached = false;
    output.runCount = 0;
    output.glyphCount = 0;
    output.restoredPixelCount = 0;
    output.prepareMilliseconds = 0.0;
    if (!enabled) return true;
    if (indices == nullptr || rgba == nullptr || width <= 0 || height <= 0
        || indexPitch < width || rgbaPitch < width * 4 || physicalWidth <= 0 || physicalHeight <= 0
        || paletteRgb == nullptr || paletteEntries <= 0) return false;
    output.width = width;
    output.height = height;
    output.indexPitch = indexPitch;
    output.rgbaPitch = rgbaPitch;
    output.originalIndices.resize(static_cast<std::size_t>(indexPitch) * height);
    output.originalRgba.resize(static_cast<std::size_t>(rgbaPitch) * height);
    output.restoredIndices.resize(static_cast<std::size_t>(indexPitch) * height);
    output.restoredRgba.resize(static_cast<std::size_t>(rgbaPitch) * height);
    for (int y = 0; y < height; ++y) {
        std::copy(indices + static_cast<std::size_t>(y) * indexPitch,
            indices + static_cast<std::size_t>(y) * indexPitch + indexPitch,
            output.originalIndices.data() + static_cast<std::size_t>(y) * indexPitch);
        std::copy(rgba + static_cast<std::size_t>(y) * rgbaPitch,
            rgba + static_cast<std::size_t>(y) * rgbaPitch + rgbaPitch,
            output.originalRgba.data() + static_cast<std::size_t>(y) * rgbaPitch);
        std::copy(output.originalIndices.data() + static_cast<std::size_t>(y) * indexPitch,
            output.originalIndices.data() + static_cast<std::size_t>(y) * indexPitch + indexPitch,
            output.restoredIndices.data() + static_cast<std::size_t>(y) * indexPitch);
        std::copy(output.originalRgba.data() + static_cast<std::size_t>(y) * rgbaPitch,
            output.originalRgba.data() + static_cast<std::size_t>(y) * rgbaPitch + rgbaPitch,
            output.restoredRgba.data() + static_cast<std::size_t>(y) * rgbaPitch);
    }

    const scene::TextBufferId buffer = textCaptureBufferId(indices);
    if (buffer == 0) return false;
    const std::vector<scene::TextRecord> records = scene::textCaptureValidatedSharpRecords(buffer);
    if (records.empty()) return true;
    if (!renderGlyphOverlay(records, output, physicalWidth, physicalHeight, paletteRgb, paletteEntries)) return false;

    for (std::size_t index = 0; index < records.size() && index < output.masks.size(); ++index) {
        const scene::TextRecord& record = records[index];
        const scene::TextVisibilityMask& mask = output.masks[index];
        for (const scene::TextPixelRecord& pixel : record.pixels) {
            if (pixel.x < 0 || pixel.y < 0 || pixel.x >= width || pixel.y >= height
                || pixel.x >= mask.bounds.x + mask.bounds.width || pixel.y >= mask.bounds.y + mask.bounds.height
                || !mask.visibleAt(pixel.x, pixel.y)
                || indices[static_cast<std::size_t>(pixel.y) * indexPitch + pixel.x] != pixel.after
                || pixel.before >= paletteEntries) continue;
            output.restoredIndices[static_cast<std::size_t>(pixel.y) * indexPitch + pixel.x] = pixel.before;
            const unsigned char* color = paletteRgb + pixel.before * 3;
            unsigned char* rgbaPixel = output.restoredRgba.data()
                + static_cast<std::size_t>(pixel.y) * rgbaPitch + pixel.x * 4;
            rgbaPixel[0] = color[0];
            rgbaPixel[1] = color[1];
            rgbaPixel[2] = color[2];
            rgbaPixel[3] = 255;
            ++output.restoredPixelCount;
        }
    }
    output.active = true;
    return true;
}

const PreparedSharpTextFrame& preparedSharpTextFrame()
{
    return preparedFrameStorage();
}

void drawSceneOverlayWithSharpText(SDL_Surface* indexedSurface, SDL_Surface* rgbaSurface, bool ready)
{
    if (indexedSurface == nullptr || rgbaSurface == nullptr) return;
    if (ready) {
        const PreparedSharpTextFrame& frame = preparedSharpTextFrame();
        if (frame.cached) {
            // 219: byte-for-byte the picture the cached layers were built
            // from - redraw both textures, nothing is rebuilt or uploaded.
            drawSceneOverlayCached();
        } else {
            static std::vector<unsigned char> overlay;
            static std::vector<unsigned char> shown;
            overlay.resize(frame.restoredRgba.size());
            shown.resize(static_cast<std::size_t>(frame.width) * frame.height);
            if (scene::buildOverlayMask(shown.data(), frame.width, frame.height)) {
                copyMaskedOverlay(frame, shown.data(), overlay);
            } else {
                std::copy(frame.restoredRgba.begin(), frame.restoredRgba.end(), overlay.begin());
            }
            drawSceneOverlay(overlay.data(), frame.width, frame.height, frame.rgbaPitch);
        }
        if (drawPreparedSharpTextOverlay()) return;

        disableSharpText("OpenGL draw failed");
        const bool glow = beginSceneCapture();
        drawStaticHeroPreview();
        if (glow) compositeGlow();
    }

    SDL_BlitSurface(indexedSurface, nullptr, rgbaSurface, nullptr);
    scene::maskOverlay(static_cast<const unsigned char*>(indexedSurface->pixels), indexedSurface->pitch,
        static_cast<unsigned char*>(rgbaSurface->pixels), rgbaSurface->pitch,
        indexedSurface->w, indexedSurface->h);
    drawSceneOverlay(static_cast<const unsigned char*>(rgbaSurface->pixels),
        rgbaSurface->w, rgbaSurface->h, rgbaSurface->pitch);
}

void presentFrameWithSharpText(SDL_Surface* indexedSurface, SDL_Surface* rgbaSurface, bool ready)
{
    if (indexedSurface == nullptr || rgbaSurface == nullptr) return;
    // 219: the full-frame present replaces the quad texture the 3D cache hit
    // redraws; the next 3D frame rebuilds its layers.
    gSharpStaticKeyValid = false;
    gSharpGlyphKeyValid = false;
    {
        static int reports = 0;
        if (getenv("F2CE_PERF") != nullptr && ++reports % 120 == 0) {
            printf("perf sharp 2d present ran view=%d shouldPresent=%d\n",
                static_cast<int>(scene::activeView()), scene::shouldPresent() ? 1 : 0);
        }
    }
    if (ready) {
        PreparedSharpTextFrame& frame = preparedFrameStorage();
        renderCompositeRgbaBackground(frame.restoredRgba.data(), frame.width, frame.height, frame.rgbaPitch);
        presentFrame(frame.restoredRgba.data(), frame.width, frame.height, frame.rgbaPitch);
        if (drawPreparedSharpTextOverlay()) return;
        disableSharpText("OpenGL draw failed");
    }

    SDL_BlitSurface(indexedSurface, nullptr, rgbaSurface, nullptr);
    renderCompositeRgbaBackground(static_cast<unsigned char*>(rgbaSurface->pixels),
        rgbaSurface->w, rgbaSurface->h, rgbaSurface->pitch);
    presentFrame(static_cast<const unsigned char*>(rgbaSurface->pixels),
        rgbaSurface->w, rgbaSurface->h, rgbaSurface->pitch);
}

} // namespace scene_renderer
} // namespace fallout
