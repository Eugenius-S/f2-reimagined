#include "static_scene.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <stdio.h>
#include <thread>
#include <unordered_map>

#include <lodepng.h>

#include "floor_contact.h"
#include "gl_api.h"
#include "scene_internal.h"
#include "perf.h"
#include "shadow.h"
#include "board_shadows.h"
#include "../tile.h"

namespace fallout {
namespace scene_renderer {

namespace internal {

std::vector<WallBatch> gWallBatches;
bool gWallsLoaded = false;
unsigned int gWallSeeThroughTexture = 0;
unsigned int gFloorContactTexture = 0;
float gFloorContactRect[4] = {};
bool gWallSeeThroughAny = false;

} // namespace internal

using namespace internal;

namespace {

struct BakedObject {
    // Skip: walls.bin draws it; Flat: the donor laid it on the floor; Plane: a
    // door, on its wall's plane under the fly camera.
    // FlyFlat: a low card, laid flat under the fly camera; FlySkip: a card a
    // solid made by name stands for in flight only.
    // FixedCard: a flat item's card that keeps its game-view plane in flight (task 129).
    // FlyPlane: a standing card with a wall plane and wall lighting only in flight.
    enum Mode { Skip, Lift, Flat, Plane, FlyFlat, FlySkip, FixedCard, FlyPlane } mode;
    float offset[3]; // GL x, y, z when lifted; a plane's point x, its direction, z
    bool skipInFlight = false;
    bool noCast = false; // a plant's crown: its cards throw no shadow (task 045's follow-up)
};

unsigned int gWallTriangleCount = 0;
float gHalfWallHeight = 1.6f; // half the map's wall height, until the walls load
std::unordered_map<unsigned long long, BakedObject> gBakedObjects;
int gSoloTile = -1;
int gSoloRadius = 0;
std::filesystem::path gWallsDirectory; // what loadStaticWalls last loaded, for a new solo

// The shadow pass's caster triangles (task 045), one buffer over all batches.
unsigned int gShadowVao = 0;
unsigned int gShadowVbo = 0;

int soloHexDistance(int tile1, int tile2)
{
    // Even-q cube coordinates, as scene_lights.cc counts hexes.
    const auto cube = [](int tile, int* x, int* z) {
        const int column = tile % 200;
        *x = column;
        *z = tile / 200 - (column + (column & 1)) / 2;
    };
    int x1, z1, x2, z2;
    cube(tile1, &x1, &z1);
    cube(tile2, &x2, &z2);
    const int dx = x1 - x2;
    const int dz = z1 - z2;
    return std::max({ std::abs(dx), std::abs(dz), std::abs(dx + dz) });
}

// walls.bin's object table: (tile, fid) -> row, and per row whether the hero
// stands behind it (this frame and as uploaded).
constexpr int kSeeThroughRowWidth = 1024;
std::unordered_map<unsigned long long, unsigned int> gWallObjectRows;
std::vector<unsigned char> gWallSeeThrough;
// Rows the engine paints at full light, whatever their hex (OBJECT_TRANS_WALL).
std::vector<unsigned char> gWallFullLight;
std::vector<unsigned char> gWallShadowGroup; // 241: per row, its group + 1 (0: none)
std::vector<unsigned char> gWallObjectTable; // as uploaded: R, G, B, A per row
enum class WallLight : unsigned char { Default, FullFlyOnly, LocalInFlight };
std::vector<WallLight> gWallLight;

struct WallVertex {
    DepthVertex vertex;
    float object; // row in walls.bin's object table, -1: none
    float depthNormal[3]; // the plane its face's depth points span (depthPlaneNormal)
};

unsigned long long bakedObjectKey(int tile, int fid)
{
    return (static_cast<unsigned long long>(static_cast<unsigned int>(tile)) << 32) | static_cast<unsigned int>(fid);
}

} // namespace

namespace internal {

void destroyStaticWalls()
{
    setShadowWallCasters(0, 0.0f, {});
    unloadBoardShadows();
    if (gContext != nullptr) {
        if (gShadowVbo != 0) glDeleteBuffers(1, &gShadowVbo);
        if (gShadowVao != 0) glDeleteVertexArrays(1, &gShadowVao);
        for (WallBatch& batch : gWallBatches) {
            if (batch.texture != 0 && batch.ownsTexture) glDeleteTextures(1, &batch.texture);
            if (batch.vbo != 0) glDeleteBuffers(1, &batch.vbo);
            if (batch.vao != 0) glDeleteVertexArrays(1, &batch.vao);
        }
    }
    gWallBatches.clear();
    gWallTriangleCount = 0;
    gShadowVao = 0;
    gShadowVbo = 0;
    gWallsLoaded = false;
    gBakedObjects.clear();
    gWallLight.clear();
    if (gContext != nullptr && gWallSeeThroughTexture != 0) glDeleteTextures(1, &gWallSeeThroughTexture);
    gWallSeeThroughTexture = 0;
    if (gContext != nullptr && gFloorContactTexture != 0) glDeleteTextures(1, &gFloorContactTexture);
    gFloorContactTexture = 0;
    gWallSeeThroughAny = false;
    gWallObjectRows.clear();
    gWallSeeThrough.clear();
    gWallFullLight.clear();
    gWallShadowGroup.clear();
    gWallObjectTable.clear();
}

} // namespace internal

void staticWallStats(unsigned int* triangles, unsigned int* pages)
{
    if (triangles != nullptr) *triangles = gWallTriangleCount;
    if (pages != nullptr) *pages = static_cast<unsigned int>(gWallBatches.size());
}

void staticWallSeeThroughStats(int* markedRows, bool* any)
{
    *markedRows = static_cast<int>(std::count(gWallSeeThrough.begin(), gWallSeeThrough.end(), 255));
    *any = gWallSeeThroughAny;
}

bool staticObjectBaked(int tile, int fid)
{
    const auto found = gBakedObjects.find(bakedObjectKey(tile, fid));
    if (found == gBakedObjects.end()) return false;
    double rightX, rightZ;
    return found->second.mode == BakedObject::Skip
        || (found->second.skipInFlight && flyCameraRight(&rightX, &rightZ));
}

int staticWallObjectRow(int tile, int fid)
{
    const auto found = gWallObjectRows.find(bakedObjectKey(tile, fid));
    return found == gWallObjectRows.end() ? -1 : static_cast<int>(found->second);
}

void setStaticSolo(int tile, int radius)
{
    gSoloTile = tile;
    gSoloRadius = radius;
}

bool resoloStaticWalls(int tile, int radius)
{
    setStaticSolo(tile, radius);
    if (gWallsDirectory.empty()) return false;
    const std::filesystem::path directory = gWallsDirectory;
    destroyStaticWalls();
    std::string error;
    return loadStaticWalls(directory, &error);
}

bool staticSoloKeeps(int tile)
{
    return gSoloTile < 0 || (tile >= 0 && soloHexDistance(tile, gSoloTile) <= gSoloRadius);
}

bool staticObjectPlane(int tile, int fid, float plane[3], bool includeFlyOnly)
{
    const auto found = gBakedObjects.find(bakedObjectKey(tile, fid));
    if (found == gBakedObjects.end()) return false;
    if (found->second.mode != BakedObject::Plane && !(includeFlyOnly && found->second.mode == BakedObject::FlyPlane)) return false;
    for (int index = 0; index < 3; index++) plane[index] = found->second.offset[index];
    return true;
}

bool staticObjectFixedCard(int tile, int fid)
{
    const auto found = gBakedObjects.find(bakedObjectKey(tile, fid));
    return found != gBakedObjects.end() && found->second.mode == BakedObject::FixedCard;
}

bool staticObjectFlyFlat(int tile, int fid)
{
    const auto found = gBakedObjects.find(bakedObjectKey(tile, fid));
    return found != gBakedObjects.end() && found->second.mode == BakedObject::FlyFlat;
}

float staticHalfWallHeight()
{
    return gHalfWallHeight;
}

bool staticObjectFlat(int tile, int fid)
{
    const auto found = gBakedObjects.find(bakedObjectKey(tile, fid));
    return found != gBakedObjects.end() && found->second.mode == BakedObject::Flat;
}

bool staticObjectLift(int tile, int fid, float lift[3])
{
    const auto found = gBakedObjects.find(bakedObjectKey(tile, fid));
    if (found == gBakedObjects.end() || found->second.mode != BakedObject::Lift) return false;
    for (int axis = 0; axis < 3; axis++) lift[axis] = found->second.offset[axis];
    return true;
}

bool loadStaticWalls(const std::filesystem::path& cacheDirectory, std::string* error)
{
    if (gWallsLoaded) return true;
    destroyStaticWalls();
    auto fail = [&](const std::string& message) {
        destroyStaticWalls();
        if (error != nullptr) *error = message;
        return false;
    };
    if (!gInitialized || !gFloorLoaded) return fail("static floor renderer is unavailable");

    constexpr size_t kHeaderSize = 24;
    constexpr size_t kBatchSizeV3 = 16;
    constexpr size_t kBatchSizeV4 = 20; // and flags
    constexpr unsigned int kFlyOnly = 1;
    constexpr unsigned int kGameOnly = 2; // version 5
    constexpr size_t kVertexSize = 36;
    constexpr size_t kObjectSize = 8;
    constexpr unsigned int kMaxObjects = 1000000;
    constexpr size_t kMaxSidecarBytes = 64 * 1024 * 1024;
    constexpr unsigned int kMaxPages = 16;
    constexpr unsigned int kMaxTriangles = 1000000;
    constexpr unsigned int kMaxImageDimension = 8192;
    std::vector<unsigned char> sidecar;
    if (!readBinary(cacheDirectory / "walls.bin", sidecar) || sidecar.size() > kMaxSidecarBytes) {
        return fail("walls.bin is missing, unreadable, or exceeds 64 MB");
    }
    if (sidecar.size() < kHeaderSize
        || sidecar[0] != 'F' || sidecar[1] != '2' || sidecar[2] != 'W' || sidecar[3] != 'L') {
        return fail("walls.bin has an invalid header");
    }
    const unsigned short version = readU16(sidecar.data() + 4);
    const unsigned short headerSize = readU16(sidecar.data() + 6);
    const unsigned int pageCount = readU32(sidecar.data() + 8);
    const unsigned int batchCount = readU32(sidecar.data() + 12);
    const unsigned int totalTriangles = readU32(sidecar.data() + 16);
    const unsigned int objectCount = readU32(sidecar.data() + 20);
    // A map elevation without walls has no batches and no triangles.
    // Version 4 adds batch flags: a page has up to two batches, the second
    // for the fly camera only.
    // Version 5 adds a third, for the game's camera only.
    if (version < 3 || version > 5 || headerSize != kHeaderSize || objectCount > kMaxObjects || pageCount == 0
        || pageCount > kMaxPages || batchCount > pageCount * (version - 2) || totalTriangles > kMaxTriangles
        || (batchCount == 0) != (totalTriangles == 0)) {
        return fail("walls.bin header counts or version are unsupported");
    }
    const size_t kBatchSize = version >= 4 ? kBatchSizeV4 : kBatchSizeV3;

    struct WallBatchData {
        unsigned int page;
        bool flyOnly;
        bool gameOnly;
        unsigned int triangleCount;
        unsigned int width;
        unsigned int height;
        std::vector<WallVertex> vertices;
        std::vector<unsigned char> rgba;
    };
    std::vector<WallBatchData> batches;
    batches.reserve(batchCount);
    std::vector<bool> seenPages(static_cast<size_t>(pageCount) * 3, false); // by page and flags
    std::vector<bool> decodedPages(pageCount, false);
    std::vector<WallLight> wallLight(objectCount, WallLight::Default);
    std::vector<unsigned int> rowTotalRefs(objectCount, 0);
    std::vector<unsigned int> rowFlyRefs(objectCount, 0);
    // One decode per page (172): the batch loop registers them, the workers
    // below read and decode on private buffers, and the first batch naming
    // the page takes the bytes. The file reads moved into the workers, so
    // the stage scope covers read + decode.
    struct PageDecode {
        unsigned int page;
        std::string name;
        unsigned int width;
        unsigned int height;
        std::filesystem::path path;
        std::vector<unsigned char> rgba;
        std::string error;
    };
    std::vector<PageDecode> pageDecodes;
    std::unordered_map<unsigned int, size_t> pageDecodeIndex;
    size_t offset = kHeaderSize;
    unsigned long long observedTriangles = 0;
    unsigned long long totalDecodedBytes = 0;
    for (unsigned int batchIndex = 0; batchIndex < batchCount; batchIndex++) {
        if (offset > sidecar.size() || sidecar.size() - offset < kBatchSize) {
            return fail("walls.bin has a truncated batch header");
        }
        const unsigned int page = readU32(sidecar.data() + offset);
        const unsigned int width = readU32(sidecar.data() + offset + 4);
        const unsigned int height = readU32(sidecar.data() + offset + 8);
        const unsigned int triangleCount = readU32(sidecar.data() + offset + 12);
        const unsigned int flags = version >= 4 ? readU32(sidecar.data() + offset + 16) : 0;
        offset += kBatchSize;
        if (page >= pageCount || flags > (version == 5 ? kGameOnly : kFlyOnly) || seenPages[page * 3 + flags] || width == 0 || height == 0
            || width > kMaxImageDimension || height > kMaxImageDimension
            || triangleCount == 0 || triangleCount > kMaxTriangles) {
            return fail("walls.bin contains an invalid page batch");
        }
        seenPages[page * 3 + flags] = true;
        const unsigned long long vertexCount = static_cast<unsigned long long>(triangleCount) * 3;
        const unsigned long long vertexBytes = vertexCount * kVertexSize;
        if (vertexBytes > sidecar.size() - offset) {
            return fail("walls.bin has truncated triangle data");
        }
        observedTriangles += triangleCount;
        if (observedTriangles > totalTriangles || observedTriangles > kMaxTriangles) {
            return fail("walls.bin triangle counts overflow the header");
        }
        WallBatchData batch;
        batch.page = page;
        batch.flyOnly = flags == kFlyOnly;
        batch.gameOnly = flags == kGameOnly;
        batch.triangleCount = triangleCount;
        batch.width = width;
        batch.height = height;
        batch.vertices.resize(static_cast<size_t>(vertexCount));
        for (size_t vertexIndex = 0; vertexIndex < batch.vertices.size(); vertexIndex++) {
            const unsigned char* vertexData = sidecar.data() + offset + vertexIndex * kVertexSize;
            DepthVertex& vertex = batch.vertices[vertexIndex].vertex;
            const float object = readF32(vertexData + 32);
            if (object != -1.0f && !(object >= 0.0f && object < static_cast<float>(objectCount)
                    && object == std::floor(object))) {
                return fail("walls.bin names an object outside its table");
            }
            batch.vertices[vertexIndex].object = object;
            vertex.x = readF32(vertexData);
            vertex.y = readF32(vertexData + 4);
            vertex.z = readF32(vertexData + 8);
            vertex.u = readF32(vertexData + 12);
            vertex.v = readF32(vertexData + 16);
            vertex.depthX = readF32(vertexData + 20);
            vertex.depthY = readF32(vertexData + 24);
            vertex.depthZ = readF32(vertexData + 28);
            if (!std::isfinite(vertex.x) || !std::isfinite(vertex.y) || !std::isfinite(vertex.z)
                || !std::isfinite(vertex.u) || !std::isfinite(vertex.v) || !std::isfinite(vertex.depthX)
                || !std::isfinite(vertex.depthY) || !std::isfinite(vertex.depthZ)
                || vertex.u < 0.0f || vertex.u > 1.0f || vertex.v < 0.0f || vertex.v > 1.0f) {
                return fail("walls.bin contains non-finite positions or out-of-range UVs");
            }
        }
        for (size_t index = 0; index + 2 < batch.vertices.size(); index += 3) {
            double points[3][3], normal[3];
            for (int corner = 0; corner < 3; corner++) {
                const DepthVertex& vertex = batch.vertices[index + corner].vertex;
                points[corner][0] = vertex.depthX;
                points[corner][1] = vertex.depthY;
                points[corner][2] = vertex.depthZ;
            }
            depthPlaneNormal(points, normal);
            for (int corner = 0; corner < 3; corner++) {
                for (int axis = 0; axis < 3; axis++) {
                    batch.vertices[index + corner].depthNormal[axis] = static_cast<float>(normal[axis]);
                }
            }
        }
        offset += static_cast<size_t>(vertexBytes);

        // A page's second batch draws with the first one's texture.
        for (const WallVertex& vertex : batch.vertices) {
            if (vertex.object < 0.0f) continue;
            const size_t row = static_cast<size_t>(vertex.object);
            rowTotalRefs[row]++;
            if (batch.flyOnly) rowFlyRefs[row]++;
        }
        if (decodedPages[page]) {
            for (const WallBatchData& other : batches) {
                if (other.page == page && (other.width != width || other.height != height)) {
                    return fail("walls.bin batches of one page disagree on its size");
                }
            }
            batches.push_back(std::move(batch));
            continue;
        }
        decodedPages[page] = true;

        char textureName[32];
        snprintf(textureName, sizeof(textureName), "sprites%u.png", page);
        pageDecodeIndex.emplace(page, pageDecodes.size());
        {
            PageDecode& decode = pageDecodes.emplace_back();
            decode.page = page;
            decode.name = textureName;
            decode.width = width;
            decode.height = height;
            decode.path = cacheDirectory / textureName;
        }
        batches.push_back(std::move(batch));
    }

    {
        PerfScope stage("walls_decode");
        auto decodePage = [&pageDecodes, kMaxImageDimension](size_t index) {
            PageDecode& decode = pageDecodes[index];
            std::vector<unsigned char> png;
            if (!readBinary(decode.path, png)) {
                decode.error = decode.name + " is missing, unreadable, or exceeds 64 MB";
                return;
            }
            if (png.empty()) {
                decode.error = decode.name + " is empty";
                return;
            }
            lodepng::State pngState;
            unsigned pngWidth = 0;
            unsigned pngHeight = 0;
            const unsigned pngError = lodepng_inspect(&pngWidth, &pngHeight, &pngState, png.data(), png.size());
            if (pngError != 0) {
                decode.error = decode.name + " PNG header is invalid: " + lodepng_error_text(pngError);
                return;
            }
            if (pngWidth == 0 || pngHeight == 0 || pngWidth > kMaxImageDimension || pngHeight > kMaxImageDimension
                || pngWidth != decode.width || pngHeight != decode.height) {
                decode.error = decode.name + " dimensions do not match walls.bin batch";
                return;
            }
            if (static_cast<unsigned long long>(pngWidth) * pngHeight * 4 > 256ULL * 1024 * 1024) {
                decode.error = decode.name + " decoded size is too large";
                return;
            }
            if (lodepng::decode(decode.rgba, pngWidth, pngHeight, pngState, png) != 0) {
                decode.error = decode.name + " decode failed: " + lodepng_error_text(pngError);
                return;
            }
            if (decode.rgba.size() != static_cast<unsigned long long>(pngWidth) * pngHeight * 4) {
                decode.error = decode.name + " decoded byte count is inconsistent";
                return;
            }
            for (size_t alphaOffset = 3; alphaOffset < decode.rgba.size(); alphaOffset += 4) {
                // The exporter marks the engine's animated colours 254 (they glow)
                // or 252 (they only glow: tiles and walls); the shader reads it.
                const unsigned char alpha = decode.rgba[alphaOffset];
                if (alpha != 0 && alpha != 255 && alpha < 252) {
                    decode.error = decode.name + " alpha is not binary cutout data";
                    return;
                }
            }
        };

        unsigned int decodeThreads = std::thread::hardware_concurrency();
        if (decodeThreads > 4) decodeThreads = 4;
        if (decodeThreads < 1) decodeThreads = 1;
        if (decodeThreads <= 1 || pageDecodes.size() <= 1) {
            for (size_t index = 0; index < pageDecodes.size(); index++) {
                decodePage(index);
            }
        } else {
            std::vector<std::thread> threads;
            threads.reserve(pageDecodes.size());
            for (size_t index = 0; index < pageDecodes.size(); index++) {
                threads.emplace_back([&decodePage, index]() {
                    decodePage(index);
                });
            }
            for (auto& thread : threads) {
                thread.join();
            }
        }
    }
    for (PageDecode& decode : pageDecodes) {
        if (!decode.error.empty()) {
            return fail(decode.error);
        }
        // The size caps from the inline path: 256 MB per page held in the
        // worker, 512 MB per scene checked here.
        totalDecodedBytes += decode.rgba.size();
        if (decode.rgba.size() > 0 && totalDecodedBytes > 512ULL * 1024 * 1024) {
            return fail(decode.name + " decoded size is too large");
        }
    }
    // The first batch naming the page carries its bytes; the page's other
    // batches draw with its texture (their rgba stays empty, as before).
    for (WallBatchData& batch : batches) {
        const auto found = pageDecodeIndex.find(batch.page);
        if (found == pageDecodeIndex.end()) continue;
        PageDecode& decode = pageDecodes[found->second];
        if (!decode.rgba.empty()) {
            batch.rgba = std::move(decode.rgba);
        }
    }
    if (sidecar.size() - offset < static_cast<size_t>(objectCount) * kObjectSize) {
        return fail("walls.bin has a truncated object table");
    }
    std::unordered_map<unsigned long long, unsigned int> objectRows;
    std::vector<bool> soloRows(objectCount, false);
    for (unsigned int row = 0; row < objectCount; row++) {
        const unsigned char* entry = sidecar.data() + offset + row * kObjectSize;
        const int tile = static_cast<int>(readU32(entry));
        const int fid = static_cast<int>(readU32(entry + 4));
        objectRows[bakedObjectKey(tile, fid)] = row;
        if (rowTotalRefs[row] > 0 && rowFlyRefs[row] == rowTotalRefs[row]) wallLight[row] = WallLight::FullFlyOnly;
        soloRows[row] = ((fid >> 24) & 0xF) != 3 && staticSoloKeeps(tile); // 3: walls
    }
    if (gSoloTile >= 0) {
        for (WallBatchData& batch : batches) {
            std::vector<WallVertex> kept;
            for (size_t index = 0; index + 2 < batch.vertices.size(); index += 3) {
                const float object = batch.vertices[index].object;
                if (object < 0.0f || !soloRows[static_cast<size_t>(object)]) continue;
                kept.insert(kept.end(), batch.vertices.begin() + index, batch.vertices.begin() + index + 3);
            }
            batch.triangleCount = static_cast<unsigned int>(kept.size() / 3);
            batch.vertices = std::move(kept);
        }
    }

    // Objects walls.bin draws; live sprite cards skip them. Parsed before the
    // shadow casters: a plant's crown is marked here and must not cast.
    constexpr size_t kBakedHeaderSize = 12;
    constexpr size_t kBakedEntrySize = 24;
    constexpr unsigned int kMaxBakedEntries = 1000000;
    std::vector<unsigned char> baked;
    if (!readBinary(cacheDirectory / "baked.bin", baked)) {
        return fail("baked.bin is missing or unreadable; re-run the scene exporter");
    }
    if (baked.size() < kBakedHeaderSize || baked[0] != 'F' || baked[1] != '2' || baked[2] != 'B' || baked[3] != 'K'
        || readU16(baked.data() + 4) < 2 || readU16(baked.data() + 4) > 9
        || readU16(baked.data() + 6) != kBakedHeaderSize) {
        return fail("baked.bin has an invalid header");
    }
    const unsigned int bakedVersion = readU16(baked.data() + 4); // 3 adds Flat, 4 Plane and FlyFlat, 5 FlySkip,
                                                                 // 6 the no-cast flag in the mode's high bit,
                                                                 // 7 FixedCard, 8 FlyPlane, 9 local flight lighting
    const unsigned int bakedCount = readU32(baked.data() + 8);
    if (bakedCount > kMaxBakedEntries || baked.size() != kBakedHeaderSize + bakedCount * kBakedEntrySize) {
        return fail("baked.bin has a bad length");
    }
    std::unordered_map<unsigned long long, BakedObject> bakedObjects;
    for (unsigned int index = 0; index < bakedCount; index++) {
        const unsigned char* entry = baked.data() + kBakedHeaderSize + index * kBakedEntrySize;
        const int tile = static_cast<int>(readU32(entry));
        const unsigned int rawMode = readU32(entry + 8);
        const bool localLight = bakedVersion >= 9 && (rawMode & 0x40000000u) != 0;
        const unsigned int mode = rawMode & (bakedVersion >= 9 ? 0x3FFFFFFFu : 0x7FFFFFFFu);
        const float du = readF32(entry + 12);
        const float dv = readF32(entry + 16);
        const float dz = readF32(entry + 20);
        if (tile < 0 || tile >= HEX_GRID_SIZE) return fail("baked.bin names a tile outside the hex grid");
        const float reach = mode == BakedObject::Plane || mode == BakedObject::FlyPlane ? 1000.0f : 10.0f;
        const unsigned int maxMode = bakedVersion == 4 || bakedVersion == 5 ? bakedVersion : std::min(bakedVersion, 8u) - 1;
        if (mode > maxMode || !std::isfinite(du) || !std::isfinite(dv) || !std::isfinite(dz)
            || std::abs(du) > reach || std::abs(dv) > reach || std::abs(dz) > 10.0f) {
            return fail("baked.bin has an unknown mode or a bad lift");
        }
        const auto key = bakedObjectKey(tile, static_cast<int>(readU32(entry + 4)));
        bool skipInFlight = mode == BakedObject::FlySkip;
        if (mode == BakedObject::Flat || localLight) {
            const auto row = objectRows.find(key);
            // A flat card yields only to its own flight-only mesh.
            if (mode == BakedObject::Flat) {
                skipInFlight = row != objectRows.end() && wallLight[row->second] == WallLight::FullFlyOnly;
            }
            if (localLight) {
                if (row == objectRows.end()) return fail("baked.bin requests local light for a missing mesh");
                wallLight[row->second] = WallLight::LocalInFlight;
            }
        }
        // Lifts are donor (u, v, z); GL is (u, z, v).
        bakedObjects[key] = { static_cast<BakedObject::Mode>(mode), { du, dz, dv }, skipInFlight, (rawMode & 0x80000000u) != 0 };
    }

    // The shadow casters (task 045): the walls (object type 3) always, with
    // their backs and ends; other baked objects when they span two hexes or
    // stand taller than half a wall. Doors are tall, so they come along.
    // Half a wall comes from the walls themselves, so the rule needs no
    // constant from the exporter.
    std::vector<float> rowMinX(objectCount, 0.0f), rowMaxX(objectCount, 0.0f);
    std::vector<float> rowMinY(objectCount, 0.0f), rowMaxY(objectCount, 0.0f);
    std::vector<float> rowMinZ(objectCount, 0.0f), rowMaxZ(objectCount, 0.0f);
    std::vector<unsigned char> rowType(objectCount, 0);
    std::vector<bool> rowSeen(objectCount, false);
    std::vector<unsigned int> rowByIndex(objectCount, 0); // the object's fid per walls.bin row
    std::vector<int> rowTileOf(objectCount, -1); // the object's tile per walls.bin row
    {
        for (const auto& [key, row] : objectRows) {
            rowByIndex[row] = static_cast<unsigned int>(key & 0xFFFFFFFFu);
            rowTileOf[row] = static_cast<int>(key >> 32);
        }
        for (unsigned int row = 0; row < objectCount && row < rowByIndex.size(); row++) {
            rowType[row] = static_cast<unsigned char>((rowByIndex[row] >> 24) & 0xF);
        }
    }
    for (const WallBatchData& batch : batches) {
        for (size_t index = 0; index + 2 < batch.vertices.size(); index += 3) {
            const float object = batch.vertices[index].object;
            if (object < 0.0f) continue;
            const size_t row = static_cast<size_t>(object);
            for (int corner = 0; corner < 3; corner++) {
                const DepthVertex& vertex = batch.vertices[index + corner].vertex;
                if (!rowSeen[row]) {
                    rowSeen[row] = true;
                    rowMinX[row] = rowMaxX[row] = vertex.x;
                    rowMinY[row] = rowMaxY[row] = vertex.y;
                    rowMinZ[row] = rowMaxZ[row] = vertex.z;
                } else {
                    rowMinX[row] = std::min(rowMinX[row], vertex.x);
                    rowMaxX[row] = std::max(rowMaxX[row], vertex.x);
                    rowMinY[row] = std::min(rowMinY[row], vertex.y);
                    rowMaxY[row] = std::max(rowMaxY[row], vertex.y);
                    rowMinZ[row] = std::min(rowMinZ[row], vertex.z);
                    rowMaxZ[row] = std::max(rowMaxZ[row], vertex.z);
                }
            }
        }
    }
    // A card hung flat on a wall (a sign, graffiti, a shelf or a stack of
    // boxes drawn against it) is the wall's painting: the wall's own shadow
    // covers it, and its quad, lifted a hair off the wall, threw a second
    // shadow of the sign onto the wall and the sidewalk (090, the owner's
    // Buckner sign). Such an object lies in one upright plane within
    // kFlushGap of a wall face that overlaps it; the cards on kladwtwn sit
    // 0.03 to 0.12 off their walls, the nearest free-standing card 0.16.
    constexpr float kFlushGap = 0.14f;
    std::map<size_t, FloorContact> contacts;
    std::vector<WallFace> wallFaces;
    std::vector<unsigned char> rowPlane(objectCount, 0); // 1 x plane, 2 z plane, 3 neither
    std::vector<float> rowPlaneAt(objectCount, 0.0f);
    for (const WallBatchData& batch : batches) {
        if (batch.gameOnly) continue;
        for (size_t index = 0; index + 2 < batch.vertices.size(); index += 3) {
            const float object = batch.vertices[index].object;
            float minX = 1e9f, maxX = -1e9f, minY = 1e9f, maxY = -1e9f, minZ = 1e9f, maxZ = -1e9f;
            for (int corner = 0; corner < 3; corner++) {
                const DepthVertex& vertex = batch.vertices[index + corner].vertex;
                minX = std::min(minX, vertex.x);
                maxX = std::max(maxX, vertex.x);
                minY = std::min(minY, vertex.y);
                maxY = std::max(maxY, vertex.y);
                minZ = std::min(minZ, vertex.z);
                maxZ = std::max(maxZ, vertex.z);
            }
            const bool xPlane = maxX - minX < 1e-3f;
            const bool zPlane = maxZ - minZ < 1e-3f;
            const bool wall = object < 0.0f || rowType[static_cast<size_t>(object)] == 3;
            if (wall) {
                if (maxY - minY >= 0.3f && (xPlane || zPlane)) {
                    wallFaces.push_back(xPlane ? WallFace { true, minX, minZ, maxZ } : WallFace { false, minZ, minX, maxX });
                }
                continue;
            }
            const size_t row = static_cast<size_t>(object);
            // LocalInFlight marks the fitted furniture. Its lower faces have
            // positive GL normal Y because the exporter swaps height and depth.
            if (batch.flyOnly && wallLight[row] == WallLight::LocalInFlight
                && minY == maxY && batch.vertices[index].depthNormal[1] > 0.0f) {
                contacts[row].add({ minX, minZ, maxX, maxZ }, minY);
            }
            const unsigned char plane = xPlane ? 1 : zPlane ? 2 : 3;
            const float at = xPlane ? minX : minZ;
            if (rowPlane[row] == 0) {
                rowPlane[row] = plane;
                rowPlaneAt[row] = at;
            } else if (rowPlane[row] != plane || std::abs(rowPlaneAt[row] - at) > 1e-3f) {
                rowPlane[row] = 3;
            }
        }
    }
    std::vector<bool> rowOnWall(objectCount, false);
    for (unsigned int row = 0; row < objectCount; row++) {
        if (!rowSeen[row] || rowPlane[row] == 0 || rowPlane[row] == 3) continue;
        const bool alongZ = rowPlane[row] == 1;
        const float lo = alongZ ? rowMinZ[row] : rowMinX[row];
        const float hi = alongZ ? rowMaxZ[row] : rowMaxX[row];
        for (const WallFace& face : wallFaces) {
            if (face.alongZ == alongZ && std::abs(face.at - rowPlaneAt[row]) <= kFlushGap && face.lo < hi && face.hi > lo) {
                rowOnWall[row] = true;
                break;
            }
        }
    }
    float wallHeight = 0.0f;
    for (unsigned int row = 0; row < objectCount; row++) {
        if (rowType[row] == 3 && rowSeen[row]) wallHeight = std::max(wallHeight, rowMaxY[row]);
    }
    if (wallHeight <= 0.0f) wallHeight = 3.2f; // a wall with no walls on the map
    const float halfWall = wallHeight * 0.5f;
    gHalfWallHeight = halfWall; // the cards' whole-verdict bound (109)
    // The caster triangles gather per atlas page, positions with UVs: the
    // shadow pass binds each page's texture and cuts the art's transparent
    // holes out of the depth map (063). The buffer and ranges are built after
    // the wall batches own their GL textures, below.
    std::map<unsigned int, std::vector<float>> casterPages;
    for (const WallBatchData& batch : batches) {
        // The casters are the things as the free camera sees them: a game-only
        // face (a corner's overrun, a drum's near half) has its 3D twin among
        // the fly batches (071).
        if (batch.gameOnly) continue;
        for (size_t index = 0; index + 2 < batch.vertices.size(); index += 3) {
            const float object = batch.vertices[index].object;
            bool casts = false;
            if (object < 0.0f) {
                casts = true; // walls' own unattributed triangles
            } else {
                const size_t row = static_cast<size_t>(object);
                casts = rowType[row] == 3
                    || (rowMaxX[row] - rowMinX[row]) >= 2.0f || (rowMaxZ[row] - rowMinZ[row]) >= 2.0f
                    || (rowMaxY[row] - rowMinY[row]) >= halfWall;
                // A plant's crown throws no shadow (045's follow-up), whatever its size.
                const auto known = gBakedObjects.find(bakedObjectKey(rowTileOf[row], static_cast<int>(rowByIndex[row])));
                if (known != gBakedObjects.end() && known->second.noCast) casts = false;
                if (rowOnWall[row]) casts = false;
            }
            // Low flat cards (sidewalk slabs, path patches) stop casting: at
            // the sun's 60-90 degrees their own shadow is a sliver, while
            // their depth in the map screens the wall's floor copy behind
            // them, and the wall's shadow then cannot reach its own foot
            // (082 round 4, the owner's lit strip along the base).
            float lowest = 1e9f;
            float top = -1e9f;
            for (int corner = 0; corner < 3; corner++) {
                const float y = batch.vertices[index + corner].vertex.y;
                lowest = std::min(lowest, y);
                top = std::max(top, y);
            }
            if (top < 0.6f) casts = false;
            if (!casts) continue;
            std::vector<float>& page = casterPages[batch.page];
            for (int pass = 0; pass < 2; pass++) {
                // Pass 0 draws the triangle as it is. Pass 1 draws a copy
                // shifted straight down to the floor (never under it): the
                // art's quads sit about 0.37 GL units up, and the gap left a
                // lit strip between a wall and its own shadow. Near-floor
                // casters drop all the way: the old 0.4 cap (062 round 6)
                // left a fraction of the gap, and at the sun's lowest 60
                // degrees (082 round 2) that fraction read as a pixel-wide
                // lit stripe at the building's base. Walls standing on a
                // raised slab have their quads higher still (0.74 and up on
                // kladwtwn), so the cutoff has to sit above the slab plus
                // the art lift; 1.0 covers slabs to about half a wall's
                // height and keeps roofs (lowest above 2) out: a roof
                // dropped onto the floor would cover the whole floor under
                // it in the depth map. The copy stays in the triangle's
                // plane, so the shadow's measured distance from the caster
                // does not change.
                float lowest = 1e9f;
                for (int corner = 0; corner < 3; corner++) {
                    lowest = std::min(lowest, batch.vertices[index + corner].vertex.y);
                }
                const bool nearFloor = lowest <= 1.0f;
                const float drop = pass == 0 || !nearFloor ? 0.0f : lowest;
                // A negative drop lifts an undersunk caster's copy up to the
                // floor (the foundation stones sit below y=0); only a zero
                // gap needs no copy.
                if (pass == 1 && drop == 0.0f) break;
                for (int corner = 0; corner < 3; corner++) {
                    const DepthVertex& vertex = batch.vertices[index + corner].vertex;
                    page.push_back(vertex.x);
                    page.push_back(vertex.y - drop);
                    page.push_back(vertex.z);
                    page.push_back(vertex.u);
                    page.push_back(vertex.v);
                    // Pass 0 draws with the plain alpha cutoff: the map-fill
                    // pass (082 round 6) closes the art's soft-border gaps,
                    // and the r5 special rules - the flat elevated card
                    // written solid, the bottom 0.35 band solid - measured
                    // unnecessary on top of it and are gone. Pass 1 still
                    // draws solid: the floor copy exists to close the
                    // lifted-quad gap, the art's antialiased bottom edge
                    // would cut pixel holes out of it (082 round 4).
                    float solid = pass == 1 ? 1.0f : 0.0f;
                    page.push_back(solid);
                    // The caster's object number for the map's id channel
                    // (082 round 6, mechanism 2): rows count from 1, 0 means
                    // no id - the scene's reads of these texels never exclude
                    // them. Unattributed caster triangles carry no id.
                    page.push_back(object >= 0.0f ? object + 1.0f : 0.0f);
                }
            }
        }
    }
    offset += static_cast<size_t>(objectCount) * kObjectSize;
    if (offset != sidecar.size() || observedTriangles != totalTriangles) {
        return fail("walls.bin has trailing data or a mismatched triangle count");
    }

    PerfScope stage("walls_upload");
    while (glGetError() != 0) {
    }
    glPixelStorei(kUnpackAlignment, 1);
    for (const WallBatchData& source : batches) {
        gWallBatches.emplace_back();
        WallBatch& batch = gWallBatches.back();
        batch.page = source.page;
        batch.flyOnly = source.flyOnly;
        batch.gameOnly = source.gameOnly;
        batch.triangleCount = source.triangleCount;
        glGenVertexArrays(1, &batch.vao);
        glBindVertexArray(batch.vao);
        glGenBuffers(1, &batch.vbo);
        glBindBuffer(kArrayBuffer, batch.vbo);
        glBufferData(kArrayBuffer,
            static_cast<long long>(source.vertices.size() * sizeof(WallVertex)), source.vertices.data(), kStaticDraw);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, 0x1406 /* GL_FLOAT */, 0, sizeof(WallVertex), reinterpret_cast<const void*>(0));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, 0x1406, 0, sizeof(WallVertex), reinterpret_cast<const void*>(3 * sizeof(float)));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 3, 0x1406, 0, sizeof(WallVertex), reinterpret_cast<const void*>(5 * sizeof(float)));
        glEnableVertexAttribArray(3);
        glVertexAttribPointer(3, 1, 0x1406, 0, sizeof(WallVertex), reinterpret_cast<const void*>(8 * sizeof(float)));
        glEnableVertexAttribArray(5);
        glVertexAttribPointer(5, 3, 0x1406, 0, sizeof(WallVertex), reinterpret_cast<const void*>(9 * sizeof(float)));
        if (source.rgba.empty()) {
            for (const WallBatch& other : gWallBatches) {
                if (other.ownsTexture && other.page == source.page) batch.texture = other.texture;
            }
            if (batch.texture == 0) return fail("walls.bin page batch has no texture");
            continue;
        }
        glGenTextures(1, &batch.texture);
        batch.ownsTexture = true;
        glBindTexture(kTexture2D, batch.texture);
        glTexImage2D(kTexture2D, 0, kRgba8, source.width, source.height, 0, kRGBA, kUnsignedByte, source.rgba.data());
        glTexParameteri(kTexture2D, kTextureMinFilter, kNearest);
        glTexParameteri(kTexture2D, kTextureMagFilter, kNearest);
        glTexParameteri(kTexture2D, kTextureWrapS, kClampToEdge);
        glTexParameteri(kTexture2D, kTextureWrapT, kClampToEdge);
        if (glGetError() != 0) {
            glPixelStorei(kUnpackAlignment, 4);
            return fail("OpenGL failed to upload a wall atlas batch");
        }
    }
    glPixelStorei(kUnpackAlignment, 4);
    glBindVertexArray(0);
    if (!casterPages.empty()) {
        std::vector<float> casterData;
        struct PageRange {
            unsigned int page;
            int first;
            int count;
        };
        std::vector<PageRange> pageRanges;
        for (auto& [page, vertices] : casterPages) {
            pageRanges.push_back({ page, static_cast<int>(casterData.size() / 7),
                static_cast<int>(vertices.size() / 7) });
            casterData.insert(casterData.end(), vertices.begin(), vertices.end());
        }
        if (gShadowVao == 0) glGenVertexArrays(1, &gShadowVao);
        if (gShadowVbo == 0) glGenBuffers(1, &gShadowVbo);
        glBindVertexArray(gShadowVao);
        glBindBuffer(kArrayBuffer, gShadowVbo);
        glBufferData(kArrayBuffer,
            static_cast<long long>(casterData.size() * sizeof(float)), casterData.data(), kStaticDraw);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, 0x1406 /* GL_FLOAT */, 0, 7 * sizeof(float), nullptr);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, 0x1406, 0, 7 * sizeof(float),
            reinterpret_cast<const void*>(3 * sizeof(float)));
        glEnableVertexAttribArray(4);
        glVertexAttribPointer(4, 1, 0x1406, 0, 7 * sizeof(float),
            reinterpret_cast<const void*>(5 * sizeof(float)));
        glEnableVertexAttribArray(6);
        glVertexAttribPointer(6, 1, 0x1406, 0, 7 * sizeof(float),
            reinterpret_cast<const void*>(6 * sizeof(float)));
        glBindVertexArray(0);
        std::vector<WallCasterRange> ranges;
        for (const PageRange& pageRange : pageRanges) {
            unsigned int texture = 0;
            for (const WallBatch& batch : gWallBatches) {
                if (batch.page == pageRange.page && batch.texture != 0) {
                    texture = batch.texture;
                    break;
                }
            }
            if (texture == 0) continue; // the page's texture never loaded
            ranges.push_back({ texture, pageRange.first, pageRange.count });
        }
        // One-shot load diagnostics (082 round 6): what the caster buffer
        // holds, printed before the ranges move into the shadow module.
        float minX = 1e9f, maxX = -1e9f, minZ = 1e9f, maxZ = -1e9f;
        for (size_t v = 0; v + 2 < casterData.size(); v += 7) {
            minX = std::min(minX, casterData[v]);
            maxX = std::max(maxX, casterData[v]);
            minZ = std::min(minZ, casterData[v + 2]);
            maxZ = std::max(maxZ, casterData[v + 2]);
        }
        fprintf(stderr, "CASTERS: pages %zu, ranges %zu, vertices %zu, x %.2f..%.2f, z %.2f..%.2f, wall cards %zu\n",
            casterPages.size(), ranges.size(), casterData.size() / 7, minX, maxX, minZ, maxZ,
            static_cast<size_t>(std::count(rowOnWall.begin(), rowOnWall.end(), true)));
        fflush(stderr);
        setShadowWallCasters(gShadowVao, wallHeight, std::move(ranges));
        prepareStaticShadows();
    }
    if (objectCount > 0) {
        const unsigned int rows = (objectCount + kSeeThroughRowWidth - 1) / kSeeThroughRowWidth;
        gWallSeeThrough.assign(static_cast<size_t>(rows) * kSeeThroughRowWidth, 0);
        gWallFullLight.assign(gWallSeeThrough.size(), 0);
        gWallShadowGroup.assign(gWallSeeThrough.size(), 0);
        gWallObjectTable.assign(gWallSeeThrough.size() * 4, 255);
        glGenTextures(1, &gWallSeeThroughTexture);
        glBindTexture(kTexture2D, gWallSeeThroughTexture);
        glTexImage2D(kTexture2D, 0, kRgba8, kSeeThroughRowWidth, rows, 0, kRGBA, kUnsignedByte,
            gWallObjectTable.data());
        glTexParameteri(kTexture2D, kTextureMinFilter, kNearest);
        glTexParameteri(kTexture2D, kTextureMagFilter, kNearest);
        if (glGetError() != 0) return fail("OpenGL failed to upload the wall object table");
    }
    const FloorContactMap contact(contacts, wallFaces);
    if (!contact.shade.empty()) {
        glGenTextures(1, &gFloorContactTexture);
        glBindTexture(kTexture2D, gFloorContactTexture);
        glPixelStorei(kUnpackAlignment, 1);
        glPixelStorei(kUnpackRowLength, 0);
        glTexImage2D(kTexture2D, 0, kR8, contact.width, contact.height, 0, kRed, kUnsignedByte, contact.shade.data());
        glPixelStorei(kUnpackAlignment, 4);
        glTexParameteri(kTexture2D, kTextureMinFilter, kLinear);
        glTexParameteri(kTexture2D, kTextureMagFilter, kLinear);
        glTexParameteri(kTexture2D, kTextureWrapS, kClampToEdge);
        glTexParameteri(kTexture2D, kTextureWrapT, kClampToEdge);
        if (glGetError() != 0) {
            fprintf(stderr, "scene_renderer: floor contact texture failed, skipping contact shadows\n");
            glDeleteTextures(1, &gFloorContactTexture);
            gFloorContactTexture = 0;
        }
        gFloorContactRect[0] = static_cast<float>(contact.left) / contact.scale;
        gFloorContactRect[1] = static_cast<float>(contact.top) / contact.scale;
        gFloorContactRect[2] = static_cast<float>(contact.width) / contact.scale;
        gFloorContactRect[3] = static_cast<float>(contact.height) / contact.scale;
    }
    gWallObjectRows = std::move(objectRows);
    gWallLight = std::move(wallLight);
    gWallTriangleCount = totalTriangles;
    gBakedObjects = std::move(bakedObjects);
    gWallsLoaded = true;
    loadBoardShadows(cacheDirectory, nullptr); // optional: a cache without it keeps the painted shadows
    if (error != nullptr) error->clear();
    gWallsDirectory = cacheDirectory;
    return true;
}

void beginStaticWallSeeThrough()
{
    std::fill(gWallSeeThrough.begin(), gWallSeeThrough.end(), 0);
    std::fill(gWallFullLight.begin(), gWallFullLight.end(), 0);
    std::fill(gWallShadowGroup.begin(), gWallShadowGroup.end(), 0);
}

void markStaticWallFullLight(int tile, int fid, bool transWall, bool flyCamera)
{
    const auto found = gWallObjectRows.find(bakedObjectKey(tile, fid));
    if (found == gWallObjectRows.end()) return;
    const unsigned int row = found->second;
    if (flyCamera && gWallLight[row] == WallLight::LocalInFlight) return;
    if (transWall || gWallLight[row] == WallLight::FullFlyOnly) gWallFullLight[row] = 1;
}

void markStaticWallEmissive(int tile, int fid)
{
    const auto found = gWallObjectRows.find(bakedObjectKey(tile, fid));
    if (found != gWallObjectRows.end()) gWallFullLight[found->second] = 3;
}

void markStaticWallSeeThrough(int tile, int fid)
{
    const auto found = gWallObjectRows.find(bakedObjectKey(tile, fid));
    if (found != gWallObjectRows.end()) gWallSeeThrough[found->second] = 255;
}

void endStaticWallSeeThrough()
{
    gWallSeeThroughAny = std::find(gWallSeeThrough.begin(), gWallSeeThrough.end(), 255) != gWallSeeThrough.end();
}

namespace internal {

void markStaticWallShadowGroup(int row, int group)
{
    if (row >= 0 && static_cast<size_t>(row) < gWallShadowGroup.size() && group >= 0 && group < 255) {
        gWallShadowGroup[row] = static_cast<unsigned char>(group + 1);
    }
}

void flushWallObjectTable()
{
    if (gWallSeeThroughTexture == 0) return;
    std::vector<unsigned char> table(gWallSeeThrough.size() * 4);
    for (size_t row = 0; row < gWallSeeThrough.size(); row++) {
        table[row * 4] = gWallSeeThrough[row];
        table[row * 4 + 2] = gWallShadowGroup[row];
        table[row * 4 + 1] = gWallFullLight[row] == 3 ? 64 : (gWallFullLight[row] == 2 ? 128 : (gWallFullLight[row] != 0 ? 255 : 0));
    }
    if (table == gWallObjectTable) return;
    gWallObjectTable = std::move(table);
    glBindTexture(kTexture2D, gWallSeeThroughTexture);
    glTexSubImage2D(kTexture2D, 0, 0, 0, kSeeThroughRowWidth,
        static_cast<int>(gWallSeeThrough.size() / kSeeThroughRowWidth), kRGBA, kUnsignedByte, gWallObjectTable.data());
}

} // namespace internal

} // namespace scene_renderer
} // namespace fallout
