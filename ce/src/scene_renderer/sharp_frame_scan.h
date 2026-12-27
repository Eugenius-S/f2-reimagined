// Included in the renderer's private namespace and its scanner regression test.
// The palette entries color cycling drives (cycle.cc): slime, monitors,
// fire_slow, fire_fast, shoreline and the bobber.
bool sharpCyclingIndex(int index)
{
    return index >= 229 && index <= 254;
}

struct SharpFrameScan {
    unsigned long long staticKey = 0;
    bool maskAvailable = false;
    bool cyclingPaletteChanged = false;
    // The shown pixels whose palette entry cycles, one box around them.
    int dynamicX0 = 0;
    int dynamicY0 = 0;
    int dynamicX1 = -1;
    int dynamicY1 = -1;
    bool hasDynamic() const { return dynamicX1 >= dynamicX0; }
};

// The previous frame's raw rows and per-chunk hashes: a chunk whose mask and
// index bytes repeat the previous frame's reuses its stored hash, so an idle
// frame hashes only the chunks that changed (the fps counter, once a second)
// instead of every pixel. The hash stays a pure function of the content: the
// same bytes give the same chunk hashes, copied or recomputed.
std::vector<unsigned char> gSharpPrevIndices;
std::vector<unsigned char> gSharpPrevMask;
std::vector<unsigned long long> gSharpPrevChunkHashes;
bool gSharpPrevValid = false;
unsigned char gSharpPrevStaticPalette[229 * 3] = {};
unsigned long long gSharpPrevStaticKey = 0;
bool gSharpPrevStaticKeyValid = false;
unsigned char gSharpPrevCyclingPalette[27 * 3] = {};
// The cycling pixels' box, remembered: their positions do not move (the
// interface bar's pulsing lights), and chunks that repeat the previous frame
// never re-report them.
int gSharpDynamicBox[4] = { 0, 0, -1, -1 };
// The mouse cursor's chunk-aligned box (current and previous frame, padded):
// the game's cursor animates in the iso window's own bytes, so its chunks
// never repeat. They leave the key and the patch redraws the box instead.
int gSharpCursorBox[4] = { 0, 0, -1, -1 };
int gSharpPrevCursorBox[4] = { 0, 0, -1, -1 };

void sharpAlignChunkBox(int* box, int width, int height)
{
    box[0] = std::max(0, (box[0] / 8) * 8);
    box[1] = std::max(0, (box[1] / 8) * 8);
    box[2] = std::min(width - 1, (box[2] / 8) * 8 + 7);
    box[3] = std::min(height - 1, box[3]);
}

unsigned long long sharpChunkHash(const unsigned char* index, const unsigned char* mask, int count,
    int x0, int y, SharpFrameScan& scan)
{
    unsigned long long hash = 1469598103934665603ull;
    for (int x = 0; x < count; x++) {
        hash = (hash ^ mask[x]) * 1099511628211ull;
        if (mask[x] == scene::kRoundedCorner) continue;
        const unsigned char value = index[x];
        if (sharpCyclingIndex(value)) {
            if (scan.dynamicX1 < scan.dynamicX0) {
                scan.dynamicX0 = scan.dynamicX1 = x0 + x;
                scan.dynamicY0 = scan.dynamicY1 = y;
            } else {
                if (x0 + x < scan.dynamicX0) scan.dynamicX0 = x0 + x;
                if (x0 + x > scan.dynamicX1) scan.dynamicX1 = x0 + x;
                if (y < scan.dynamicY0) scan.dynamicY0 = y;
                if (y > scan.dynamicY1) scan.dynamicY1 = y;
            }
        }
        hash = (hash ^ value) * 1099511628211ull;
    }
    return hash;
}

// The static layer's key: the sizes, the mask and index bytes the iso window
// shows (chunk-hashed, unchanged chunks reused), the non-cycling palette
// entries. The world's own pixels (tiles, critters) are never shown, so
// neither their bytes key it.
SharpFrameScan sharpScanFrame(const unsigned char* indices, int width, int height, int indexPitch,
    int physicalWidth, int physicalHeight, const unsigned char* paletteRgb, int paletteEntries)
{
    SharpFrameScan scan;
    unsigned char cyclingPalette[27 * 3] = {};
    if (paletteRgb != nullptr && paletteEntries > 229) {
        std::memcpy(cyclingPalette, paletteRgb + 229 * 3,
            static_cast<size_t>(std::min(paletteEntries - 229, 27)) * 3);
    }
    scan.cyclingPaletteChanged = !gSharpPrevValid
        || std::memcmp(cyclingPalette, gSharpPrevCyclingPalette, sizeof(cyclingPalette)) != 0;
    std::memcpy(gSharpPrevCyclingPalette, cyclingPalette, sizeof(cyclingPalette));
    unsigned long long hash = 1469598103934665603ull;
    auto mix = [&hash](const void* data, size_t size) {
        const unsigned char* bytes = static_cast<const unsigned char*>(data);
        for (size_t index = 0; index < size; index++) {
            hash = (hash ^ bytes[index]) * 1099511628211ull;
        }
    };
    const int dims[5] = { width, height, indexPitch, physicalWidth, physicalHeight };
    mix(dims, sizeof(dims));
    gSharpShownMask.resize(static_cast<size_t>(width) * height); // windowShownMask clears it
    gSharpShownMaskValid = false;
    if (!scene::buildOverlayMask(gSharpShownMask.data(), width, height)) {
        // No mask: the overlay would show the whole frame (maskOverlay gives
        // up the same way), so key everything and never take the cached path.
        for (int y = 0; y < height; y++) {
            mix(indices + static_cast<size_t>(y) * indexPitch, static_cast<size_t>(width));
        }
        if (paletteRgb != nullptr) mix(paletteRgb, static_cast<size_t>(paletteEntries) * 3);
        scan.staticKey = hash;
        gSharpPrevValid = false;
        gSharpDynamicBox[3] = -1;
        return scan;
    }
    gSharpShownMaskValid = true;
    scan.maskAvailable = true;
    // The mouse cursor's box: chunk-aligned, the union of this frame's and
    // the previous one's, so a moved cursor patches both places.
    gSharpPrevCursorBox[0] = gSharpCursorBox[0];
    gSharpPrevCursorBox[1] = gSharpCursorBox[1];
    gSharpPrevCursorBox[2] = gSharpCursorBox[2];
    gSharpPrevCursorBox[3] = gSharpCursorBox[3];
    TextCursorSnapshot cursor;
    if (textCaptureGetCursorSnapshot(&cursor) && cursor.visible
        && cursor.x + cursor.width > 0 && cursor.y + cursor.height > 0
        && cursor.x < width && cursor.y < height) {
        gSharpCursorBox[0] = cursor.x;
        gSharpCursorBox[1] = cursor.y;
        gSharpCursorBox[2] = cursor.x + cursor.width - 1;
        gSharpCursorBox[3] = cursor.y + cursor.height - 1;
    } else {
        gSharpCursorBox[0] = 0;
        gSharpCursorBox[1] = 0;
        gSharpCursorBox[2] = -1;
        gSharpCursorBox[3] = -1;
    }
    if (gSharpCursorBox[2] >= gSharpCursorBox[0]) {
        const int pad = 2;
        gSharpCursorBox[0] = std::max(0, gSharpCursorBox[0] - pad);
        gSharpCursorBox[1] = std::max(0, gSharpCursorBox[1] - pad);
        gSharpCursorBox[2] = std::min(width - 1, gSharpCursorBox[2] + pad);
        gSharpCursorBox[3] = std::min(height - 1, gSharpCursorBox[3] + pad);
        sharpAlignChunkBox(gSharpCursorBox, width, height);
    }
    const auto inCursorRow = [](const int* box, int y) {
        return box[2] >= box[0] && y >= box[1] && y <= box[3];
    };
    // The cycling pixels sit still (the bar's pulsing lights): their last box
    // stays the patch's target on frames whose chunks all repeat.
    scan.dynamicX0 = gSharpDynamicBox[0];
    scan.dynamicY0 = gSharpDynamicBox[1];
    scan.dynamicX1 = gSharpDynamicBox[2];
    scan.dynamicY1 = gSharpDynamicBox[3];
    const int chunkWidth = 8;
    const int chunksPerRow = (width + chunkWidth - 1) / chunkWidth;
    // The previous frame's rows are updated in place, chunk by chunk, only
    // where they differ: an idle frame copies nothing.
    const size_t indexBytes = static_cast<size_t>(indexPitch) * height;
    const size_t chunkCount = static_cast<size_t>(chunksPerRow) * height;
    if (gSharpPrevIndices.size() != indexBytes || gSharpPrevMask.size() != gSharpShownMask.size()
        || gSharpPrevChunkHashes.size() != chunkCount) {
        gSharpPrevIndices.assign(indices, indices + indexBytes);
        gSharpPrevMask = gSharpShownMask;
        gSharpPrevChunkHashes.assign(chunkCount, 0);
        gSharpPrevValid = false;
    }
    // The static palette bytes this key covers; when neither they nor any
    // chunk moved, the key is the previous frame's and the mixing is skipped.
    unsigned char staticPalette[229 * 3] = {};
    if (paletteRgb != nullptr) {
        std::memcpy(staticPalette, paletteRgb, sizeof(staticPalette));
    }
    const bool paletteSame = gSharpPrevValid
        && std::memcmp(staticPalette, gSharpPrevStaticPalette, sizeof(staticPalette)) == 0;
    bool anyChunkChanged = !gSharpPrevValid || !paletteSame;
    for (int y = 0; y < height; y++) {
        const unsigned char* index = indices + static_cast<size_t>(y) * indexPitch;
        unsigned char* prevIndex = gSharpPrevIndices.data() + static_cast<size_t>(y) * indexPitch;
        const unsigned char* mask = gSharpShownMask.data() + static_cast<size_t>(y) * width;
        unsigned char* prevMask = gSharpPrevMask.data() + static_cast<size_t>(y) * width;
        // A row whose bytes all repeat reuses every chunk hash, as the chunk
        // branches below would: two row compares instead of a chunk loop.
        const bool rowExcluded = inCursorRow(gSharpCursorBox, y) || inCursorRow(gSharpPrevCursorBox, y);
        if (gSharpPrevValid && !rowExcluded && std::memcmp(mask, prevMask, width) == 0
            && std::memcmp(index, prevIndex, width) == 0) {
            continue;
        }
        for (int chunk = 0; chunk < chunksPerRow; chunk++) {
            const int x0 = chunk * chunkWidth;
            const int count = std::min(chunkWidth, width - x0);
            unsigned long long chunkHash;
            // Cursor chunks are patched without changing their baseline.
            const auto intersectsChunk = [&](const int* box) {
                return inCursorRow(box, y) && x0 + count > box[0] && x0 <= box[2];
            };
            const bool excluded = intersectsChunk(gSharpCursorBox) || intersectsChunk(gSharpPrevCursorBox);
            // Retain the last unpatched baseline. Once the cursor leaves,
            // changed content is compared against it and invalidates the key.
            if (excluded && gSharpPrevValid) continue;
            const bool maskBytesSame = std::memcmp(mask + x0, prevMask + x0, count) == 0;
            const bool indexBytesSame = std::memcmp(index + x0, prevIndex + x0, count) == 0;
            const bool maskSame = !gSharpPrevValid || maskBytesSame;
            bool allHidden = true;
            for (int x = x0; allHidden && x < x0 + count; x++) allHidden = mask[x] == scene::kRoundedCorner;
            if (allHidden && maskSame) {
                // Rounded corners are always transparent.
                chunkHash = gSharpPrevValid
                    ? gSharpPrevChunkHashes[static_cast<size_t>(y) * chunksPerRow + chunk]
                    : 1469598103934665603ull;
            } else if (maskSame && gSharpPrevValid && indexBytesSame) {
                chunkHash = gSharpPrevChunkHashes[static_cast<size_t>(y) * chunksPerRow + chunk];
            } else {
                anyChunkChanged = true;
                chunkHash = sharpChunkHash(index + x0, mask + x0, count, x0, y, scan);
            }
            gSharpPrevChunkHashes[static_cast<size_t>(y) * chunksPerRow + chunk] = chunkHash;
            if (!maskBytesSame) std::memcpy(prevMask + x0, mask + x0, count);
            if (!indexBytesSame) std::memcpy(prevIndex + x0, index + x0, count);
        }
    }
    std::memcpy(gSharpPrevStaticPalette, staticPalette, sizeof(gSharpPrevStaticPalette));
    gSharpPrevValid = true;
    // A hit uses the previous key. Only fold the chunk hashes when the
    // result is needed, in the same row-major order as the scan above.
    if (anyChunkChanged || !gSharpPrevStaticKeyValid) {
        for (const auto chunkHash : gSharpPrevChunkHashes) {
            hash = hash * 1099511628211ull ^ chunkHash;
        }
        scan.staticKey = hash * 1099511628211ull;
    } else {
        scan.staticKey = gSharpPrevStaticKey;
    }
    gSharpPrevStaticKey = scan.staticKey;
    gSharpPrevStaticKeyValid = true;
    gSharpDynamicBox[0] = scan.dynamicX0;
    gSharpDynamicBox[1] = scan.dynamicY0;
    gSharpDynamicBox[2] = scan.dynamicX1;
    gSharpDynamicBox[3] = scan.dynamicY1;
    return scan;
}
