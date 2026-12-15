#include "static_scene.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "gl_api.h"
#include "scene_internal.h"
#include "shadow.h"

namespace fallout {
namespace scene_renderer {

using namespace internal;

namespace {

constexpr int kSquareCount = 100 * 100;
// The engine draws roofs 96 game pixels above the floor (squareTileToRoofScreenXY).
constexpr double kRoofPixels = 96.0;

std::vector<RoofSquare> gRoofSquares;
unsigned char gRoofVisible[kSquareCount] = {};
bool gRoofVisibilityKnown = false;
bool gRoofBufferStale = true;
// Whether the buffer was built for a fly camera (the wall-top bands stand there).
bool gRoofBufferFlying = false;
// What the roofs cover right now, for the cards' roof cut (114): a square per
// byte, 255 covered, as the shader's uRoofGrid reads it.
unsigned char gRoofGrid[kSquareCount] = {};
bool gRoofGridStale = true;
unsigned int gRoofGridTexture = 0;
unsigned int gRoofVao = 0;
unsigned int gRoofVbo = 0;
int gRoofVertexCount = 0;
// The wall-top bands (fly camera only) follow the flat squares in the buffer, from their own texture.
int gRoofFlatVertexCount = 0;
int gRoofPatchVertexCount = 0;
int gRoofCapVertexCount = 0;
unsigned int gRoofFringeTexture = 0;
// All squares, hidden ones included, for the sun's shadow map (task 045).
unsigned int gRoofShadowVao = 0;
unsigned int gRoofShadowVbo = 0;
int gRoofShadowVertexCount = 0;
bool gRoofShadowStale = true;

// The see-through circle around the hero (the engine's egg).
unsigned int gEggTexture = 0;
const unsigned char* gEggMask = nullptr;
int gEggWidth = 0;
int gEggHeight = 0;
int gEggLeft = 0;
int gEggTop = 0;
bool gEggShown = false;
// The egg's rect in GL window pixels as bindEgg last set it (x, y, w, h).
int gEggScissor[4] = {};

// The broken top of a wall (task 129, find 6), under the fly camera. The roof
// edge tiles that carry it are told by their art (roof_fringe.py), which
// unrolls each run of them into a strip, the way a wall's art is unrolled along
// the wall: concrete along the bottom, rebar and ragged concrete above. Here the
// strip stands on the wall under the roof edge, as one band along the run in
// the plane of the wall's outer face, its bottom on the wall's top and its
// ends where the wall's are (the exporter matches each run to its wall), a
// stretch of it per square so a hidden roof square hides its stretch. The texels the art leaves empty are cut out (the roofs' alpha
// cutoff), so the band's top edge is the ragged one. Drawn from both sides.
// The game's camera keeps the flat squares, as the game painted them.
constexpr float kBandStorey = 0.5f; // of the wall's storey (the roof stands one storey up)

void pushFringeBand(std::vector<FloorVertex>& vertices, const RoofSquare& square, float roofY)
{
    for (int n = 0; n < square.pieceCount; n++) {
        const RoofSquare::FringePiece& piece = square.pieces[n];
        const bool alongU = piece.edge < 2;
        const float span0 = piece.span0, span1 = piece.span1;
        const float top = piece.bottom + roofY * (piece.rows / static_cast<float>(kRoofPixels));
        auto at = [&](float along, float y, float tu, float tv) {
            return alongU ? FloorVertex { along, y, piece.plane, tu, tv } : FloorVertex { piece.plane, y, along, tu, tv };
        };
        const FloorVertex a = at(span0, piece.bottom, piece.uLow, piece.vBottom);
        const FloorVertex b = at(span1, piece.bottom, piece.uHigh, piece.vBottom);
        const FloorVertex c = at(span1, top, piece.uHigh, piece.vTop);
        const FloorVertex d = at(span0, top, piece.uLow, piece.vTop);
        const FloorVertex quad[6] = { a, b, c, a, c, d };
        for (const FloorVertex& vertex : quad) vertices.push_back(vertex);
        for (int i = 5; i >= 0; i--) vertices.push_back(quad[i]);
    }
}

// All tiles touching a corner share its outline and inset, including the
// third tile at a re-entrant corner. Build from the full roof before hiding
// any squares, so opening a roof never moves the remaining edges.
struct CapCorner {
    float x, z, insetX, insetZ;
    float shiftX, shiftZ, rise;
};

constexpr int kCapStride = 101;
constexpr int kCapEdges[4][2] = { { 0, 1 }, { 2, 3 }, { 0, 2 }, { 1, 3 } };

int capIndex(int square, int corner)
{
    return (square / 100 + corner / 2) * kCapStride + square % 100 + corner % 2;
}

std::vector<CapCorner> capCorners()
{
    std::vector<CapCorner> corners;
    for (const RoofSquare& square : gRoofSquares) {
        if (!square.profile) continue;
        if (corners.empty()) corners.resize(kCapStride * kCapStride);
        for (int i = 0; i < square.pieceCount; ++i) {
            const auto& side = square.pieces[i];
            const float width = square.profile == 10 ? 0.35f : square.profile == 11 ? 0.09f : 0.25f;
            const float inset = (side.edge & 1) ? -width : width;
            for (int c : kCapEdges[side.edge]) {
                CapCorner& corner = corners[capIndex(square.index, c)];
                if (square.profile == 10) {
                    // GROF's rear parapet drops between art columns 108 and 76.
                    // Its low side only rises again in the last 24 pixels.
                    const int left = side.remaining - (side.edge < 2 ? c % 2 : c / 2);
                    if (side.edge == 0) {
                        if (left == 1) corner.shiftX = 1 - 76.0f / 48;
                        if (left == 2) corner.shiftX = 2 - 108.0f / 48;
                    }
                    if (side.edge == 3 && left == 1) corner.shiftZ = 1 - 24.0f / 32;
                    const bool low = (side.edge == 0 && left < 2) || (side.edge == 3 && left > 0);
                    corner.rise = low ? 14.0f : 68.0f;
                }
                if (square.profile == 13) corner.rise = 16.0f;
                if (side.edge < 2) {
                    corner.z = side.plane;
                    corner.insetZ = inset;
                } else {
                    corner.x = side.plane;
                    corner.insetX = inset;
                }
            }
        }
    }
    return corners;
}

void pushCap(std::vector<FloorVertex>& vertices, const RoofSquare& square,
    const std::vector<CapCorner>& corners, float roofY)
{
    auto quad = [&](FloorVertex a, FloorVertex b, FloorVertex c, FloorVertex d) {
        vertices.insert(vertices.end(), { a, b, c, a, c, d });
    };
    const bool upright = (square.profile >= 2 && square.profile <= 9) || square.profile >= 14;
    FloorVertex top[4], rim[4];
    for (int c = 0; c < 4; ++c) {
        const CapCorner& corner = corners[capIndex(square.index, c)];
        const float x = corner.insetX ? corner.x : square.tileX + c % 2 + corner.shiftX;
        const float z = corner.insetZ ? corner.z : square.tileZ + c / 2 + corner.shiftZ;
        const bool parapet = square.profile == 10 || square.profile == 13;
        if (parapet || square.profile == 12) {
            rim[c] = { x, roofY + (corner.rise - 4) * roofY / 96, z, 0, 0 };
            top[c] = { x + (parapet ? corner.insetX : 0), roofY, z + (parapet ? corner.insetZ : 0),
                c % 2 ? square.patchU1 : square.patchU0, c / 2 ? square.patchV1 : square.patchV0 };
            continue;
        }
        if (upright) {
            // Both spans meet over the middle seam. Tents have four
            // columns and CHUR has six, with a steeper pitch.
            float height = roofY * square.profile;
            if (square.profile >= 4) {
                const int column = square.profile + c % 2;
                const int rise = square.profile >= 14 ? 24 - 10 * std::abs(column - 16)
                                                     : 71 - 21 * std::abs(column - 7);
                height = roofY * (1.0f + rise / static_cast<float>(kRoofPixels));
            }
            top[c] = { x, height, z,
                c % 2 ? square.patchU1 : square.patchU0, c / 2 ? square.patchV1 : square.patchV0 };
            continue;
        }
        rim[c] = { x, roofY + 0.22f, z, 0, 0 };
        top[c] = { x + corner.insetX, roofY + 0.38f, z + corner.insetZ,
            c % 2 ? square.patchU1 : square.patchU0, c / 2 ? square.patchV1 : square.patchV0 };
    }
    quad(top[0], top[1], top[3], top[2]);
    for (int i = 0; i < square.pieceCount; ++i) {
        const auto& side = square.pieces[i];
        const int a = kCapEdges[side.edge][0], b = kCapEdges[side.edge][1];
        if (square.profile == 10 || square.profile == 13) {
            // The outside, coping and inside sample separate rows of one strip.
            auto section = [&](int c, float u, float inset, float y, float row) {
                return FloorVertex { rim[c].x + inset * (top[c].x - rim[c].x), y,
                    rim[c].z + inset * (top[c].z - rim[c].z), u,
                    side.vTop + row / side.rows * (side.vBottom - side.vTop) };
            };
            auto span = [&](float inset0, float inset1, float y0, float y1, float row0, float row1) {
                quad(section(a, side.uLow, inset0, rim[a].y + y0, row0),
                    section(b, side.uHigh, inset0, rim[b].y + y0, row0),
                    section(b, side.uHigh, inset1, rim[b].y + y1, row1),
                    section(a, side.uLow, inset1, rim[a].y + y1, row1));
            };
            const float rows = (side.rows - 8) / 2;
            quad(section(a, side.uLow, 0, side.bottom, rows), section(b, side.uHigh, 0, side.bottom, rows),
                section(b, side.uHigh, 0, rim[b].y, 0), section(a, side.uLow, 0, rim[a].y, 0));
            const float bevel = roofY / 24;
            span(0, 0.2f, 0, bevel, rows, rows + 2);
            span(0.2f, 0.8f, bevel, bevel, rows + 2, rows + 6);
            span(0.8f, 1, bevel, 0, rows + 6, rows + 8);
            quad(section(a, side.uLow, 1, rim[a].y, rows + 8), section(b, side.uHigh, 1, rim[b].y, rows + 8),
                section(b, side.uHigh, 1, roofY, side.rows), section(a, side.uLow, 1, roofY, side.rows));
            continue;
        }
        // The first 12 rows in roof_fringe.py are the original stone bevel.
        const float split = side.vTop + (side.vBottom - side.vTop) * std::min(1.0f, 12.0f / side.rows);
        FloorVertex left = upright ? top[a] : rim[a], right = upright ? top[b] : rim[b];
        left.u = top[a].u = side.uLow;
        right.u = top[b].u = side.uHigh;
        left.v = right.v = upright ? side.vTop : split;
        top[a].v = top[b].v = side.vTop;
        if (!upright) quad(left, right, top[b], top[a]);
        // The front of a complete CHUR steeple has two extra texture
        // bays below the gable. The ridge square owns the whole tower.
        const bool tower = square.profile >= 4 && square.profile <= 9 && side.edge == 1 && side.rows == 264;
        const float row = (side.vBottom - side.vTop) / side.rows;
        const float bottomV = tower ? side.vTop + 72 * row : side.vBottom;
        quad(left, right, { right.x, side.bottom, right.z, right.u, bottomV },
            { left.x, side.bottom, left.z, left.u, bottomV });
        if (tower && square.profile == 7) {
            const float x = left.x, z = left.z - 0.6f;
            const float rise = roofY / static_cast<float>(kRoofPixels);
            auto face = [&](float x0, float z0, float x1, float z1, float u0, float u1) {
                const float foot = roofY + 55 * rise, eave = roofY + 135 * rise;
                const FloorVertex l = { x + x0, eave, z + z0, u0, bottomV + 112 * row };
                const FloorVertex r = { x + x1, eave, z + z1, u1, l.v };
                quad(l, r, { r.x, foot, r.z, u1, side.vBottom }, { l.x, foot, l.z, u0, side.vBottom });
                vertices.insert(vertices.end(), { l, r, { x, roofY + 247 * rise, z, (u0 + u1) / 2, bottomV } });
            };
            const float u = side.uLow, w = u - side.uHigh;
            for (float sign : { -1.0f, 1.0f }) {
                const float dx = sign * 0.625f, dz = sign * 0.5f;
                face(dx, -dz, dx, dz, u - w, u);
                face(dx, dz, -dx, dz, u, u + w);
            }
        }
    }
}

void rebuildRoofBuffer()
{
    std::vector<FloorVertex> vertices;
    std::vector<FloorVertex> patches;
    std::vector<FloorVertex> caps;
    std::vector<FloorVertex> bands;
    const float y = static_cast<float>(kRoofPixels / gHeroProjection.hpx);
    const bool flying = staticFlyCameraActive();
    const auto corners = flying ? capCorners() : std::vector<CapCorner>();
    gRoofBufferFlying = flying;
    for (const RoofSquare& square : gRoofSquares) {
        if (gRoofVisibilityKnown && gRoofVisible[square.index] == 0) continue;
        // Only the fly camera sees the bands: the game's view is slightly
        // in perspective and keeps the game's own pixels on the flat square.
        if ((square.fringe || square.patch) && flying && gRoofFringeTexture != 0) {
            if (square.profile) {
                pushCap(caps, square, corners, y);
                continue;
            }
            pushFringeBand(bands, square, y);
            if (square.patch) {
                // The mixed tile's roof, its wall-top part cut out: a flat square
                // drawn from the fringe texture.
                patches.push_back({ square.x0, y, square.z0, square.patchU0, square.patchV0 });
                patches.push_back({ square.x1, y, square.z0, square.patchU1, square.patchV0 });
                patches.push_back({ square.x1, y, square.z1, square.patchU1, square.patchV1 });
                patches.push_back({ square.x0, y, square.z0, square.patchU0, square.patchV0 });
                patches.push_back({ square.x1, y, square.z1, square.patchU1, square.patchV1 });
                patches.push_back({ square.x0, y, square.z1, square.patchU0, square.patchV1 });
            }
            continue;
        }
        vertices.push_back({ square.x0, y, square.z0, square.u0, square.v0 });
        vertices.push_back({ square.x1, y, square.z0, square.u1, square.v0 });
        vertices.push_back({ square.x1, y, square.z1, square.u1, square.v1 });
        vertices.push_back({ square.x0, y, square.z0, square.u0, square.v0 });
        vertices.push_back({ square.x1, y, square.z1, square.u1, square.v1 });
        vertices.push_back({ square.x0, y, square.z1, square.u0, square.v1 });
    }
    gRoofFlatVertexCount = static_cast<int>(vertices.size());
    gRoofPatchVertexCount = static_cast<int>(patches.size());
    gRoofCapVertexCount = static_cast<int>(caps.size());
    vertices.insert(vertices.end(), patches.begin(), patches.end());
    vertices.insert(vertices.end(), caps.begin(), caps.end());
    vertices.insert(vertices.end(), bands.begin(), bands.end());
    if (gRoofVao == 0) glGenVertexArrays(1, &gRoofVao);
    if (gRoofVbo == 0) glGenBuffers(1, &gRoofVbo);
    glBindVertexArray(gRoofVao);
    glBindBuffer(kArrayBuffer, gRoofVbo);
    glBufferData(kArrayBuffer, static_cast<long long>(vertices.size() * sizeof(FloorVertex)), vertices.data(),
        0x88E8 /* GL_DYNAMIC_DRAW */);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, 0x1406 /* GL_FLOAT */, 0, sizeof(FloorVertex), reinterpret_cast<const void*>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, 0x1406, 0, sizeof(FloorVertex), reinterpret_cast<const void*>(3 * sizeof(float)));
    glBindVertexArray(0);
    gRoofVertexCount = static_cast<int>(vertices.size());
    gRoofBufferStale = false;
}

// The grid as the shader reads it: a square's roof, less where the egg shows
// through it right now.
void rebuildRoofGrid()
{
    std::memset(gRoofGrid, 0, sizeof(gRoofGrid));
    for (const RoofSquare& square : gRoofSquares) {
        if (gRoofVisibilityKnown && gRoofVisible[square.index] == 0) continue;
        gRoofGrid[square.index] = 255;
    }
    if (gRoofGridTexture == 0) glGenTextures(1, &gRoofGridTexture);
    glBindTexture(kTexture2D, gRoofGridTexture);
    glPixelStorei(kUnpackAlignment, 1);
    glPixelStorei(kUnpackRowLength, 0);
    glTexImage2D(kTexture2D, 0, 0x8229 /* GL_R8 */, 100, 100, 0, 0x1903 /* GL_RED */, kUnsignedByte, gRoofGrid);
    glPixelStorei(kUnpackAlignment, 4);
    glTexParameteri(kTexture2D, kTextureMinFilter, kNearest);
    glTexParameteri(kTexture2D, kTextureMagFilter, kNearest);
    glTexParameteri(kTexture2D, kTextureWrapS, kClampToEdge);
    glTexParameteri(kTexture2D, kTextureWrapT, kClampToEdge);
    gRoofGridStale = false;
}

} // namespace

namespace internal {

void setRoofSquares(std::vector<RoofSquare> squares)
{
    gRoofSquares = std::move(squares);
    gRoofVisibilityKnown = false;
    gRoofBufferStale = true;
    gRoofGridStale = true;
    gRoofShadowStale = true;
}

void setRoofFringeTexture(unsigned int texture)
{
    if (gRoofFringeTexture != 0 && gContext != nullptr) glDeleteTextures(1, &gRoofFringeTexture);
    gRoofFringeTexture = texture;
    gRoofBufferStale = true;
}

void roofShadowCasters(unsigned int* vao, int* vertexCount)
{
    *vao = 0;
    *vertexCount = 0;
    if (gRoofSquares.empty() || !gHeroProjectionLoaded) return;
    if (gRoofShadowStale) {
        if (gRoofShadowVao == 0) glGenVertexArrays(1, &gRoofShadowVao);
        if (gRoofShadowVbo == 0) glGenBuffers(1, &gRoofShadowVbo);
        const float y = static_cast<float>(kRoofPixels / gHeroProjection.hpx);
        std::vector<float> positions;
        positions.reserve(gRoofSquares.size() * 6 * 3);
        for (const RoofSquare& square : gRoofSquares) {
            const float x0 = square.x0, z0 = square.z0, x1 = square.x1, z1 = square.z1;
            const float corners[6][3] = {
                { x0, y, z0 }, { x1, y, z0 }, { x1, y, z1 },
                { x0, y, z0 }, { x1, y, z1 }, { x0, y, z1 },
            };
            for (const auto& corner : corners) {
                positions.push_back(corner[0]);
                positions.push_back(corner[1]);
                positions.push_back(corner[2]);
            }
        }
        glBindVertexArray(gRoofShadowVao);
        glBindBuffer(kArrayBuffer, gRoofShadowVbo);
        glBufferData(kArrayBuffer,
            static_cast<long long>(positions.size() * sizeof(float)), positions.data(), kStaticDraw);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, 0x1406 /* GL_FLOAT */, 0, 3 * sizeof(float), nullptr);
        glBindVertexArray(0);
        gRoofShadowVertexCount = static_cast<int>(positions.size() / 3);
        gRoofShadowStale = false;
        shadowCastersChanged();
        // One-shot load diagnostics (082 round 6), alongside the walls'
        // CASTERS print: the shadow map's content vs the receivers' lookups.
        float rx0 = 1e9f, rx1 = -1e9f, rz0 = 1e9f, rz1 = -1e9f;
        for (size_t p = 0; p + 2 < positions.size(); p += 3) {
            rx0 = std::min(rx0, positions[p]);
            rx1 = std::max(rx1, positions[p]);
            rz0 = std::min(rz0, positions[p + 2]);
            rz1 = std::max(rz1, positions[p + 2]);
        }
        fprintf(stderr, "ROOF CASTERS: squares %zu, vertices %d, y %.2f, x %.2f..%.2f, z %.2f..%.2f\n",
            gRoofSquares.size(), gRoofShadowVertexCount, y, rx0, rx1, rz0, rz1);
        fflush(stderr);
    }
    if (gRoofShadowVertexCount == 0) return;
    *vao = gRoofShadowVao;
    *vertexCount = gRoofShadowVertexCount;
}

void destroyRoofs()
{
    if (gContext != nullptr) {
        if (gRoofVbo != 0) glDeleteBuffers(1, &gRoofVbo);
        if (gRoofVao != 0) glDeleteVertexArrays(1, &gRoofVao);
        if (gRoofShadowVbo != 0) glDeleteBuffers(1, &gRoofShadowVbo);
        if (gRoofShadowVao != 0) glDeleteVertexArrays(1, &gRoofShadowVao);
        if (gRoofGridTexture != 0) glDeleteTextures(1, &gRoofGridTexture);
        if (gEggTexture != 0) glDeleteTextures(1, &gEggTexture);
        if (gRoofFringeTexture != 0) glDeleteTextures(1, &gRoofFringeTexture);
    }
    gRoofFringeTexture = 0;
    gRoofFlatVertexCount = 0;
    gRoofPatchVertexCount = 0;
    gRoofCapVertexCount = 0;
    setShadowRoofCasters(0, 0);
    gRoofVbo = 0;
    gRoofVao = 0;
    gRoofVertexCount = 0;
    gRoofShadowVbo = 0;
    gRoofShadowVao = 0;
    gRoofShadowVertexCount = 0;
    gRoofShadowStale = true;
    gRoofSquares.clear();
    gRoofVisibilityKnown = false;
    gRoofBufferStale = true;
    gRoofGridTexture = 0;
    gRoofGridStale = true;
    gEggTexture = 0;
    gEggMask = nullptr;
    gEggShown = false;
}

void drawRoofs(int viewportX, int viewportY, int viewportWidth, int viewportHeight)
{
    if (gRoofSquares.empty() || !gHeroProjectionLoaded) return;
    if (gRoofBufferStale || gRoofBufferFlying != staticFlyCameraActive()) rebuildRoofBuffer();
    if (gRoofVertexCount == 0) return;

    // The engine paints roofs over everything on the map, so they come last
    // and are not hidden by anything. A fly camera sees them from any side:
    // there what is nearer hides them.
    const bool flying = staticFlyCameraActive();
    if (flying) {
        glEnable(kDepthTest);
        glDepthMask(0);
    } else {
        glDisable(kDepthTest);
    }
    glEnable(kBlend);
    glBlendFunc(kSrcAlpha, kOneMinusSrcAlpha);
    glUniform1i(gSceneDepthAtLocation, 0);
    glUniform1i(gSceneTranslucentLocation, 0);
    glUniform1i(gScenePickLocation, 0);
    glUniform1i(gSceneTexturedLocation, 1);
    glUniform1f(gSceneCutoffLocation, 0.01f);
    if (bindEgg(viewportX, viewportY, viewportWidth, viewportHeight)) glUniform1i(gSceneEggLocation, 1);
    glBindTexture(kTexture2D, gFloorTexture);
    glBindVertexArray(gRoofVao);
    glDrawArrays(kTriangles, 0, gRoofFlatVertexCount);
    if (gRoofVertexCount > gRoofFlatVertexCount) {
        // The mixed tiles' roofs (cells of the fringe texture) go after the flat ones.
        glBindTexture(kTexture2D, gRoofFringeTexture);
        if (gRoofPatchVertexCount > 0) glDrawArrays(kTriangles, gRoofFlatVertexCount, gRoofPatchVertexCount);
        // The flat roofs do not write depth, so a wall-top band behind a nearer
        // roof would paint over it: the opaque roof texels (the cutoff drops
        // the rest) go into the depth buffer, colors off, before the bands.
        glColorMask(0, 0, 0, 0);
        glDepthMask(1);
        glDepthFunc(kLess);
        if (gRoofPatchVertexCount > 0) glDrawArrays(kTriangles, gRoofFlatVertexCount, gRoofPatchVertexCount);
        glBindTexture(kTexture2D, gFloorTexture);
        glDrawArrays(kTriangles, 0, gRoofFlatVertexCount);
        glColorMask(1, 1, 1, 1);
        glBindTexture(kTexture2D, gRoofFringeTexture);
        const int capStart = gRoofFlatVertexCount + gRoofPatchVertexCount;
        if (gRoofCapVertexCount > 0) glDrawArrays(kTriangles, capStart, gRoofCapVertexCount);
        glDepthMask(0);
        const int bandStart = capStart + gRoofCapVertexCount;
        glDrawArrays(kTriangles, bandStart, gRoofVertexCount - bandStart);
        glBindTexture(kTexture2D, gFloorTexture);
    }
    glUniform1i(gSceneEggLocation, 0);
    glDisable(kBlend);
    if (flying) glDepthMask(1);
}

// The height the cards are cut at where a roof covers them (114): the roofs'
// plane, 0 with no roofs on the map.
float roofClipHeight()
{
    return gRoofSquares.empty() || !gHeroProjectionLoaded
        ? 0.0f
        : static_cast<float>(kRoofPixels / gHeroProjection.hpx);
}

void bindRoofGrid(int unit)
{
    if (gRoofGridStale) rebuildRoofGrid();
    glActiveTexture(kTexture0 + unit);
    glBindTexture(kTexture2D, gRoofGridTexture);
    glUniform1i(gSceneRoofGridLocation, unit);
    glActiveTexture(kTexture0);
}

bool bindEgg(int viewportX, int viewportY, int viewportWidth, int viewportHeight)
{
    // The egg is a place on the game's screen: a fly camera has none.
    if (!gEggShown || gEggTexture == 0 || staticFlyCameraActive()) return false;
    // The zoom shows the game's own picture scaled around the screen center,
    // and the egg belongs to that picture: its rect scales with the shown
    // zoom around the mask's sprite anchor (half across, one pixel up from
    // the bottom, the point updateRoofsFromGame projected), so the circle
    // keeps the hero's on-screen size at any zoom.
    double zoom = 1.0;
    GameView view;
    if (currentGameView(&view) && view.zoom > 0.01) zoom = view.zoom;
    const float zx = static_cast<float>(static_cast<double>(gEggWidth) * zoom);
    const float zy = static_cast<float>(static_cast<double>(gEggHeight) * zoom);
    const float anchorX = static_cast<float>(gEggLeft) + static_cast<float>(gEggWidth) * 0.5f;
    const float anchorY = static_cast<float>(gEggTop) + static_cast<float>(gEggHeight) - 1.0f;
    glActiveTexture(kTexture0 + 1);
    glBindTexture(kTexture2D, gEggTexture);
    glUniform1i(gSceneEggMaskLocation, 1);
    const float left = anchorX - zx * 0.5f;
    const float top = anchorY - (zy - 1.0f);
    glUniform4f(gSceneEggRectLocation, left, top, zx, zy);
    // The same rect in window pixels, the inverse of eggShare's mapping (GL y
    // runs up), one pixel wider on each side for the rounding.
    const double sx = static_cast<double>(viewportWidth) / gLogicalWidth;
    const double sy = static_cast<double>(viewportHeight) / gLogicalHeight;
    const int x0 = viewportX + static_cast<int>(std::floor(left * sx)) - 1;
    const int x1 = viewportX + static_cast<int>(std::ceil((left + zx) * sx)) + 1;
    const int y0 = viewportY + static_cast<int>(std::floor((gLogicalHeight - top - zy) * sy)) - 1;
    const int y1 = viewportY + static_cast<int>(std::ceil((gLogicalHeight - top) * sy)) + 1;
    gEggScissor[0] = x0;
    gEggScissor[1] = y0;
    gEggScissor[2] = std::max(0, x1 - x0);
    gEggScissor[3] = std::max(0, y1 - y0);
    glUniform4f(gSceneViewportLocation, static_cast<float>(viewportX), static_cast<float>(viewportY),
        static_cast<float>(viewportWidth), static_cast<float>(viewportHeight));
    glUniform2f(gSceneLogicalLocation, static_cast<float>(gLogicalWidth), static_cast<float>(gLogicalHeight));
    glActiveTexture(kTexture0);
    return true;
}

void scissorToEgg()
{
    glEnable(kScissorTest);
    glScissor(gEggScissor[0], gEggScissor[1], gEggScissor[2], gEggScissor[3]);
}

} // namespace internal

void setStaticRoofVisibility(const unsigned char* visible)
{
    if (gRoofVisibilityKnown && std::memcmp(gRoofVisible, visible, kSquareCount) == 0) return;
    std::memcpy(gRoofVisible, visible, kSquareCount);
    gRoofVisibilityKnown = true;
    gRoofBufferStale = true;
    gRoofGridStale = true;
}

void setStaticEgg(const unsigned char* mask, int width, int height, int left, int top)
{
    // F2CE_NO_EGG: a test switch, the egg off for an egg on/off capture pair.
    if (!gInitialized || mask == nullptr || width <= 0 || height <= 0
        || SDL_getenv("F2CE_NO_EGG") != nullptr) {
        gEggShown = false;
        return;
    }
    if (mask != gEggMask || width != gEggWidth || height != gEggHeight) {
        if (gEggTexture == 0) glGenTextures(1, &gEggTexture);
        glBindTexture(kTexture2D, gEggTexture);
        glPixelStorei(kUnpackAlignment, 1);
        glPixelStorei(kUnpackRowLength, 0);
        glTexImage2D(kTexture2D, 0, 0x8229 /* GL_R8 */, width, height, 0, 0x1903 /* GL_RED */, kUnsignedByte, mask);
        glPixelStorei(kUnpackAlignment, 4);
        glTexParameteri(kTexture2D, kTextureMinFilter, kNearest);
        glTexParameteri(kTexture2D, kTextureMagFilter, kNearest);
        glTexParameteri(kTexture2D, kTextureWrapS, kClampToEdge);
        glTexParameteri(kTexture2D, kTextureWrapT, kClampToEdge);
        gEggMask = mask;
        gEggWidth = width;
        gEggHeight = height;
    }
    gEggLeft = left;
    gEggTop = top;
    gEggShown = true;
}

void clearStaticEgg()
{
    gEggShown = false;
}

bool staticEggInfo(int* left, int* top, int* width, int* height, double* zoom)
{
    if (!gEggShown) return false;
    *left = gEggLeft;
    *top = gEggTop;
    *width = gEggWidth;
    *height = gEggHeight;
    GameView view;
    *zoom = currentGameView(&view) && view.zoom > 0.01 ? view.zoom : 1.0;
    return true;
}

} // namespace scene_renderer
} // namespace fallout
