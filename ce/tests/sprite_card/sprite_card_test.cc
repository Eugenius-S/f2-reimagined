#include "sprite_card.h"
#include "outline_mask.h"

#include <cmath>
#include <cstdio>

using namespace fallout::scene_renderer;

namespace {

// The game's own picture of a scene point (GL x, y = height, z).
void gameProject(const SpriteCardProjection& p, const SpriteCardVertex& point, double* x, double* y)
{
    const double u = point.x + 50.0;
    const double v = point.z + 50.0;
    *x = p.origin[0] + u * p.squ[0] + v * p.sqv[0];
    *y = p.origin[1] + u * p.squ[1] + v * p.sqv[1] - p.hpx * point.y;
}

} // namespace

int main()
{
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, #expr); return 1; } } while (0)
#define NEAR(a, b) (std::abs((a) - (b)) < 1e-9)
    // KLADWTWN projection (donor proj.py); tile 25075 is the hero's start,
    // whose anchor the hero preview recorded as (-12.541666667, 12.6875).
    const double hpx = std::sqrt(48.0 * 48.0 + 32.0 * 32.0 - 12.0 * 12.0 - 24.0 * 24.0);
    const SpriteCardProjection projection = { { -48, 12 }, { 32, 24 }, { 4784, -1190 }, hpx, 57.24334, 5e-4, 1e-4 };
    double hexX = 0, hexY = 0;
    spriteHexPixel(25075, &hexX, &hexY);
    CHECK(NEAR(hexX, 4992.0) && NEAR(hexY, 764.0));
    double groundX = 0, groundZ = 0;
    CHECK(spritePixelToGround(projection, hexX, hexY, &groundX, &groundZ));
    CHECK(std::abs(groundX + 12.541666667) < 1e-6 && NEAR(groundZ, 12.6875));

    // Points that share one game pixel lie along the camera direction.
    double toward[3] = {};
    CHECK(spriteTowardCamera(projection, toward));
    const SpriteCardVertex onFloor = { groundX, 0.0, groundZ, 0, 0 };
    const SpriteCardVertex alongRay = { groundX + toward[0] * 3.0, toward[1] * 3.0, groundZ + toward[2] * 3.0, 0, 0 };
    double ax, ay, bx, by;
    gameProject(projection, onFloor, &ax, &ay);
    gameProject(projection, alongRay, &bx, &by);
    CHECK(std::abs(ax - bx) < 1e-9 && std::abs(ay - by) < 1e-9 && toward[1] > 0.0);

    // A person (bottom row at the anchor), a bed (drawn far below its
    // anchor) and a cabinet (drawn wholly above it): from the game's camera
    // every card corner lands on the corner of the sprite the engine draws.
    const int yOffsets[3] = { 0, 20, -10 };
    for (int yOffset : yOffsets) {
        const SpriteCardArt art = { 25075, 3, -2, 4, yOffset, 30, 60 };
        SpriteCardVertex corners[4] = {};
        double anchorX = 0, anchorZ = 0;
        CHECK(standingSpriteCard(projection, art, corners, &anchorX, &anchorZ));
        const double left = hexX + 3 + 4 - 15;
        const double top = hexY - 2 + yOffset - 59;
        const double expected[4][2] = { { left, top }, { left, top + 60 }, { left + 30, top + 60 }, { left + 30, top } };
        for (int index = 0; index < 4; index++) {
            double x, y;
            gameProject(projection, corners[index], &x, &y);
            CHECK(std::abs(x - expected[index][0]) < 1e-6 && std::abs(y - expected[index][1]) < 1e-6);
        }
        CHECK(corners[0].u == 0.0 && corners[0].v == 0.0 && corners[2].u == 1.0 && corners[2].v == 1.0);
        if (yOffset >= 0) {
            // Standing on the floor: the bottom edge is on the ground.
            CHECK(NEAR(corners[1].y, 0.0) && NEAR(corners[2].y, 0.0) && corners[0].y > 0.0);
        } else {
            CHECK(NEAR(corners[1].y, 9.0 / hpx) && NEAR(corners[0].y, 69.0 / hpx));
        }
    }

    // The jambs stay vertical on either wall axis, even for a leaning card.
    const SpriteCardArt leaf = { 25075, 0, 0, 6, 7, 70, 109 };
    for (int axis = 0; axis < 2; axis++) {
        const float plane[3] = { -12.5f, axis ? 1.57079633f : 0.0f, 13.0f };
        SpriteCardVertex door[4];
        CHECK(standingSpriteCard(projection, leaf, door, nullptr, nullptr));
        CHECK(projectSpriteOntoWall(projection, plane, door));
        for (const auto& corner : door) {
            double x, y;
            gameProject(projection, corner, &x, &y);
            CHECK(std::abs(x - (hexX - 29 + corner.u * 70)) < 1e-5);
            CHECK(std::abs(y - (hexY - 101 + corner.v * 109)) < 1e-5);
            CHECK(std::abs(axis ? corner.x - plane[0] : corner.z - plane[2]) < 1e-6);
        }
        CHECK(NEAR(door[0].x, door[1].x) && NEAR(door[0].z, door[1].z));
        CHECK(NEAR(door[0].y - door[1].y, 109.0 / hpx));
        if (axis == 0) {
            const double lintel = door[3].y;
            CHECK(door[1].y > 0.1);
            CHECK(standingSpriteCard(projection, leaf, door, nullptr, nullptr));
            CHECK(projectSpriteOntoWall(projection, plane, door, true));
            CHECK(NEAR(door[1].y, 0.0) && NEAR(door[3].y, lintel));
        }
    }

    // A flat sprite covers the ground under the pixels the engine draws:
    // left = x - width/2, top = y - (height - 1), edges of pixels.
    SpriteCardArt art = { 25075, 0, 0, 4, 2, 31, 20 };
    SpriteCardVertex corners[4] = {};
    CHECK(flatSpriteCard(projection, art, 0.01, corners));
    const double left = hexX + 4 - 15;
    const double top = hexY + 2 - 19;
    const double expected[4][2] = { { left, top }, { left, top + 20 }, { left + 31, top + 20 }, { left + 31, top } };
    for (int index = 0; index < 4; index++) {
        double x = 0, z = 0;
        CHECK(spritePixelToGround(projection, expected[index][0], expected[index][1], &x, &z));
        CHECK(NEAR(corners[index].x, x) && NEAR(corners[index].z, z) && NEAR(corners[index].y, 0.01));
    }

    // Row planes: a hex row shares one plane, a hair nearer for the hexes the
    // game paints later (further left, larger hx) and for later sprites on a hex.
    const double even = spriteRowPlane(projection, 25074, 0);
    const double odd = spriteRowPlane(projection, 25075, 0);
    CHECK(odd > even && std::abs(odd - even - 5e-4) < 1e-9);
    CHECK(spriteRowPlane(projection, 25075, 2) > odd);
    CHECK(NEAR(spriteRowPlane(projection, 25075, 99) - odd, 4.0 * 1e-4));
    CHECK(spriteRowPlane(projection, 25075 + 200, 0) > odd); // the next row is nearer

    // The six facings lie 53 or 63 degrees apart on the ground (its hexes are
    // squashed), all turning one way.
    const double kDegree = 3.14159265358979323846 / 180.0;
    double yaws[6] = {};
    for (int rotation = 0; rotation < 6; rotation++) CHECK(spriteRotationYaw(projection, rotation, &yaws[rotation]));
    const int rotationSign = std::remainder(yaws[1] - yaws[0], 360.0 * kDegree) > 0.0 ? 1 : -1;
    for (int rotation = 0; rotation < 6; rotation++) {
        const double step = rotationSign * std::remainder(yaws[(rotation + 1) % 6] - yaws[rotation], 360.0 * kDegree);
        CHECK(step > 50.0 * kDegree && step < 70.0 * kDegree);
    }
    CHECK(!spriteRotationYaw(projection, 6, &yaws[0]));

    // A camera turned one rotation's yaw on sees the side one rotation back;
    // the side changes only past the half-way, by the hysteresis.
    const double sign = rotationSign;
    CHECK(spriteTurnSteps(0.0, rotationSign, 0) == 0);
    CHECK(spriteTurnSteps(sign * 60.0 * kDegree, rotationSign, 0) == 5);
    CHECK(spriteTurnSteps(-sign * 60.0 * kDegree, rotationSign, 0) == 1);
    CHECK(spriteTurnSteps(-sign * 45.0 * kDegree, rotationSign, 0) == 1);
    CHECK(spriteTurnSteps(-sign * 33.0 * kDegree, rotationSign, 0) == 0);
    CHECK(spriteTurnSteps(-sign * 36.0 * kDegree, rotationSign, 0) == 1);
    CHECK(spriteTurnSteps(-sign * 27.0 * kDegree, rotationSign, 1) == 1);
    CHECK(spriteTurnSteps(-sign * 24.0 * kDegree, rotationSign, 1) == 0);
    CHECK(spriteTurnSteps(-sign * 180.0 * kDegree, rotationSign, 0) == 3);
    CHECK(spriteTurnSteps(sign * 61.0 * kDegree, rotationSign, 5) == 5);
    CHECK(spriteTurnSteps(-sign * 361.0 * kDegree, rotationSign, 0) == 0);
    CHECK(spriteShownRotation(5, 1) == 0 && spriteShownRotation(0, 5) == 5 && spriteShownRotation(2, 3) == 5);

    // A face's depth points span the plane it takes its depth from: a hex
    // row's upright plane (GL z constant) for a solid, a wall's front for its
    // slab; points on one line span none.
    double normal[3];
    const double onRow[3][3] = { { 1.0, 0.2, 7.5 }, { 2.5, 1.9, 7.5 }, { 1.2, 1.4, 7.5 } };
    depthPlaneNormal(onRow, normal);
    CHECK(NEAR(normal[0], 0.0) && NEAR(normal[1], 0.0) && NEAR(std::abs(normal[2]), 1.0));
    const double onWall[3][3] = { { 0.0, 0.0, 0.0 }, { 3.0, 0.0, 4.0 }, { 0.0, 2.0, 0.0 } };
    depthPlaneNormal(onWall, normal);
    CHECK(NEAR(std::abs(normal[0]), 0.8) && NEAR(normal[1], 0.0) && NEAR(std::abs(normal[2]), 0.6));
    const double onLine[3][3] = { { 0.0, 0.0, 0.0 }, { 1.0, 1.0, 1.0 }, { 2.0, 2.0, 2.0 } };
    depthPlaneNormal(onLine, normal);
    CHECK(normal[0] == 0.0 && normal[1] == 0.0 && normal[2] == 0.0);
    const double onePoint[3][3] = { { 4.0, 1.0, 2.0 }, { 4.0, 1.0, 2.0 }, { 4.0, 1.0, 2.0 } };
    depthPlaneNormal(onePoint, normal);
    CHECK(normal[0] == 0.0 && normal[1] == 0.0 && normal[2] == 0.0);

    // Off-grid tiles and empty frames are refused.
    art = { -1, 0, 0, 0, 0, 30, 60 };
    CHECK(!standingSpriteCard(projection, art, corners, nullptr, nullptr));
    CHECK(!flatSpriteCard(projection, art, 0.0, corners));
    art = { 25075, 0, 0, 0, 0, 0, 60 };
    CHECK(!standingSpriteCard(projection, art, corners, nullptr, nullptr));
    // Three adjacent outline texels at 3x are a continuous 9 by 3 band.
    unsigned char mask[5 * 5] = {};
    mask[6] = mask[7] = mask[8] = 41;
    unsigned char screen[18 * 18] = {};
    const OutlinePoint scaled[4] = { { 2, 2 }, { 17, 2 }, { 17, 17 }, { 2, 17 } };
    CHECK(drawProjectedOutlineMask(mask, 5, 5, scaled, screen, 18, 0, 0, 17, 17));
    for (int y = 0; y < 18; ++y) {
        for (int x = 0; x < 18; ++x) {
            CHECK(screen[y * 18 + x] == (x >= 5 && x <= 13 && y >= 5 && y <= 7 ? 41 : 0));
        }
    }
    // Perspective, clipping and transparent mask cells preserve other pixels.
    std::fill_n(screen, 18 * 18, 79);
    const OutlinePoint skewed[4] = { { 3, 2 }, { 15, 3 }, { 13, 16 }, { 1, 13 } };
    CHECK(drawProjectedOutlineMask(mask, 5, 5, skewed, screen, 18, 8, 0, 17, 17));
    CHECK(screen[5 * 18 + 8] == 41);
    CHECK(screen[5 * 18 + 7] == 79 && screen[10 * 18 + 8] == 79);
    const OutlinePoint edgeOn[4] = { { 0, 4 }, { 4, 4 }, { 7, 4 }, { 2, 4 } };
    CHECK(!drawProjectedOutlineMask(mask, 5, 5, edgeOn, screen, 18, 0, 0, 17, 17));

    std::puts("sprite_card_tests: ok");
    return 0;
}
