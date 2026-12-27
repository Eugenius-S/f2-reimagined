#include "game_view.h"
#include "sprite_card.h"
#include "window_viewport.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

using namespace fallout::scene_renderer;

int main()
{
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, #expr); return 1; } } while (0)
    const auto letterbox = fitLogicalOutput(960, 540, 1600, 1200, true);
    CHECK(letterbox.x == 0 && letterbox.y == 150 && letterbox.width == 1600 && letterbox.height == 900);
    WindowInputMapping mouse { 960, 540, 1600, 1200, 1600, 1200, letterbox };
    int mx = 100, my = 300;
    CHECK(mouse.toLogical(mx, my) && mx == 60 && my == 90);
    int wx = -1, wy = -1;
    mouse.toWindow(mx, my, wx, wy);
    CHECK(wx == 100 && wy == 300);
    mx = 100; my = 140;
    CHECK(!mouse.toLogical(mx, my) && my == 0);
    mx = 100; my = 1050;
    CHECK(!mouse.toLogical(mx, my) && my == 539);
    WindowInputMapping highDpi { 960, 540, 800, 600, 1600, 1200, letterbox };
    mx = 50; my = 150;
    CHECK(highDpi.toLogical(mx, my) && mx == 60 && my == 90);
    highDpi.toWindow(mx, my, wx, wy);
    CHECK(wx == 50 && wy == 150);
    const auto nearFit = fitLogicalOutput(960, 540, 1920, 1085, true);
    CHECK(nearFit.y == 0 && nearFit.height == 1085);
    CHECK(fitLogicalOutput(960, 540, 1920, 1085, false).height == 1080);

    const double hpx = std::sqrt(48.0 * 48.0 + 32.0 * 32.0 - 12.0 * 12.0 - 24.0 * 24.0);
    GameView view = { { -48, 12 }, { 32, 24 }, { 4784, -1190 }, hpx, { 0, 0 }, 1710, 665, 100.0 };
    gameViewTilePixel(25075, view.centerPixel);
    auto gamePixel = [&](double x, double y, double z, double* px, double* py) {
        const double u = x + 50.0, v = z + 50.0;
        *px = view.origin[0] + u * view.squ[0] + v * view.sqv[0];
        *py = view.origin[1] + u * view.squ[1] + v * view.sqv[1] - view.hpx * y;
    };

    // The center hex is shown where the engine shows it.
    double centerX = 0, centerZ = 0, lx = 0, ly = 0;
    CHECK(gameViewCenter(view, &centerX, &centerZ));
    CHECK(std::abs(centerX + 12.541666667) < 1e-6 && std::abs(centerZ - 12.6875) < 1e-9);
    CHECK(gameViewProject(view, centerX, 0.0, centerZ, &lx, &ly));
    CHECK(std::abs(lx - 855.0) < 1e-6 && std::abs(ly - 332.0) < 1e-6);

    // The screen row through the center keeps the 2D game's pixels exactly.
    const SpriteCardProjection cards = { { -48, 12 }, { 32, 24 }, { 4784, -1190 }, hpx, 57.24334, 0, 0 };
    double toward[3];
    CHECK(spriteTowardCamera(cards, toward));
    double centerPixelX, centerPixelY;
    gamePixel(centerX, 0.0, centerZ, &centerPixelX, &centerPixelY);
    const double rowOffsets[3] = { -700.0, 37.5, 640.0 };
    for (double offset : rowOffsets) {
        double x, z;
        CHECK(spritePixelToGround(cards, centerPixelX + offset, centerPixelY, &x, &z));
        CHECK(gameViewProject(view, x, 0.0, z, &lx, &ly));
        CHECK(std::abs(lx - (855.0 + offset)) < 1e-6 && std::abs(ly - 332.0) < 1e-6);
    }

    // No skew: floor points on one game screen row stay on one screen row, at
    // any height of the screen, and are spread evenly about the center.
    const double rows[2] = { -250.0, 280.0 };
    for (double row : rows) {
        double leftX, leftZ, rightX, rightZ, lx2, ly2;
        CHECK(spritePixelToGround(cards, centerPixelX - 600.0, centerPixelY + row, &leftX, &leftZ));
        CHECK(spritePixelToGround(cards, centerPixelX + 600.0, centerPixelY + row, &rightX, &rightZ));
        CHECK(gameViewProject(view, leftX, 0.0, leftZ, &lx, &ly));
        CHECK(gameViewProject(view, rightX, 0.0, rightZ, &lx2, &ly2));
        CHECK(std::abs(ly - ly2) < 1e-6 && std::abs((855.0 - lx) - (lx2 - 855.0)) < 1e-6);
    }

    // A pinhole: everything on a line through the eye lands on one pixel.
    double eye[3];
    CHECK(gameViewEye(view, eye));
    const double target[3] = { centerX + 4.0, 0.7, centerZ - 3.0 };
    double tx, ty;
    CHECK(gameViewProject(view, target[0], target[1], target[2], &tx, &ty));
    const double scales[2] = { 0.5, 1.7 };
    for (double s : scales) {
        CHECK(gameViewProject(view, eye[0] + s * (target[0] - eye[0]), eye[1] + s * (target[1] - eye[1]),
            eye[2] + s * (target[2] - eye[2]), &lx, &ly));
        CHECK(std::abs(lx - tx) < 1e-6 && std::abs(ly - ty) < 1e-6);
    }

    // Things nearer the eye than that plane look bigger than in 2D.
    double nearX = centerX + toward[0] * 5.0 + 1.0, nearY = toward[1] * 5.0, nearZ = centerZ + toward[2] * 5.0;
    double flatX, flatY;
    gamePixel(nearX, nearY, nearZ, &flatX, &flatY);
    CHECK(gameViewProject(view, nearX, nearY, nearZ, &lx, &ly));
    CHECK(std::abs(lx - 855.0) > std::abs(flatX - centerPixelX) + 1.0);

    // Picking the floor undoes projecting it, also far from the center.
    const double ground[3][2] = { { centerX, centerZ }, { centerX - 9.0, centerZ + 6.0 }, { centerX + 7.5, centerZ - 8.0 } };
    for (const auto& point : ground) {
        CHECK(gameViewProject(view, point[0], 0.0, point[1], &lx, &ly));
        double x = 0, z = 0;
        CHECK(gameViewPickGround(view, lx, ly, &x, &z));
        CHECK(std::abs(x - point[0]) < 1e-6 && std::abs(z - point[1]) < 1e-6);
    }

    // The matrix is the same map.
    float matrix[16];
    CHECK(gameViewMatrix(view, matrix));
    const double p[3] = { centerX - 3.0, 1.2, centerZ + 2.0 };
    double c[4];
    for (int row = 0; row < 4; row++) {
        c[row] = matrix[row] * p[0] + matrix[4 + row] * p[1] + matrix[8 + row] * p[2] + matrix[12 + row];
    }
    CHECK(gameViewProject(view, p[0], p[1], p[2], &lx, &ly));
    CHECK(std::abs((c[0] / c[3] + 1.0) * 0.5 * 1710 - lx) < 1e-3 && std::abs((1.0 - c[1] / c[3]) * 0.5 * 665 - ly) < 1e-3);
    CHECK(std::abs(c[2] / c[3]) < 1.0); // inside the depth range

    // Two sprites on one hex are 1e-4 units apart in depth (donor STACK): a
    // 24-bit depth buffer must still tell them apart, or they flicker.
    auto depthBits = [&](double x, double y, double z) {
        double clipZ = 0, clipW = 0;
        for (int column = 0; column < 4; column++) {
            const double value = column == 0 ? x : column == 1 ? y : column == 2 ? z : 1.0;
            clipZ += matrix[column * 4 + 2] * value;
            clipW += matrix[column * 4 + 3] * value;
        }
        return (clipZ / clipW * 0.5 + 0.5) * 16777215.0;
    };
    const double deep = depthBits(centerX - 15.0 * toward[0], 1.0 - 15.0 * toward[1], centerZ - 15.0 * toward[2]);
    const double farNearer = depthBits(centerX - (15.0 - 1e-4) * toward[0], 1.0 - (15.0 - 1e-4) * toward[1],
        centerZ - (15.0 - 1e-4) * toward[2]);
    CHECK(deep - farNearer >= 2.0);
    // ... and a solid 2e-5 nearer than its card, at the far edge of the view.
    const double edge = depthBits(centerX - 10.0 * toward[0], 1.0 - 10.0 * toward[1], centerZ - 10.0 * toward[2]);
    const double edgeNearer = depthBits(centerX - (10.0 - 2e-5) * toward[0], 1.0 - (10.0 - 2e-5) * toward[1],
        centerZ - (10.0 - 2e-5) * toward[2]);
    CHECK(edge - edgeNearer >= 1.0);

    // A center between hexes (the camera gliding) is still shown at the
    // engine's screen center.
    GameView between = view;
    between.centerPixel[0] += 10.25;
    between.centerPixel[1] -= 3.5;
    double groundBetweenX, groundBetweenZ;
    CHECK(gameViewCenter(between, &groundBetweenX, &groundBetweenZ));
    double sx2, sy2;
    CHECK(gameViewProject(between, groundBetweenX, 0.0, groundBetweenZ, &sx2, &sy2));
    CHECK(std::abs(sx2 - 855.0) < 1e-6 && std::abs(sy2 - 332.0) < 1e-6);

    // The camera glides: halfway-ish after one time constant, never past the
    // target, the same way in one step or two; far targets are jumped to.
    double pixel[2] = { 0.0, 0.0 };
    const double glideTarget[2] = { 100.0, -50.0 };
    gameViewGlide(pixel, glideTarget, 0.0, true);
    CHECK(pixel[0] == 100.0 && pixel[1] == -50.0);
    pixel[0] = 0.0; pixel[1] = 0.0;
    gameViewGlide(pixel, glideTarget, 0.08, false);
    CHECK(std::abs(pixel[0] - 100.0 * (1.0 - std::exp(-1.0))) < 1e-9 && pixel[1] < 0.0 && pixel[1] > -50.0);
    double twoSteps[2] = { 0.0, 0.0 };
    gameViewGlide(twoSteps, glideTarget, 0.03, false);
    gameViewGlide(twoSteps, glideTarget, 0.05, false);
    CHECK(std::abs(twoSteps[0] - pixel[0]) < 1e-9 && std::abs(twoSteps[1] - pixel[1]) < 1e-9);
    const double far[2] = { 5000.0, 0.0 };
    gameViewGlide(pixel, far, 0.016, false);
    CHECK(pixel[0] == 5000.0 && pixel[1] == 0.0);

    // The screen anchor follows the camera through both edge corrections.
    GameViewAnchor anchor;
    const double anchorStart[2] = { 888.0, 310.0 };
    const double anchorEdge[2] = { 860.0, 288.0 };
    auto anchorStep = [&](const double goal[2], bool valid, int tile, int ww, int wh,
                          double dt, bool first, bool jump) {
        const double share = first || jump ? 1.0 : 1.0 - std::exp(-std::min(std::max(dt, 0.0), 0.1) / 0.08);
        gameViewAnchorStep(anchor, goal, valid, tile, 1710, 665, ww, wh, share);
    };
    anchorStep(anchorStart, true, 100, 3420, 1330, 0, true, false);
    CHECK(anchor.valid && anchor.shown[0] == 888.0 && anchor.shown[1] == 310.0);
    anchorStep(anchorStart, true, 101, 3420, 1330, 0.016, false, false);
    CHECK(anchor.shown[0] == 888.0 && anchor.shown[1] == 310.0); // in-bounds no-op
    double camera[2] = { view.centerPixel[0], view.centerPixel[1] };
    const double goal[2] = { camera[0] - 32.0, camera[1] - 24.0 };
    const double initial[2] = { camera[0], camera[1] };
    const double share = gameViewGlide(camera, goal, 0.016, false);
    gameViewAnchorStep(anchor, anchorEdge, true, 102, 1710, 665, 3420, 1330, share);
    CHECK(std::abs(share - (1.0 - std::exp(-0.016 / 0.08))) < 1e-12);
    for (int i = 0; i < 2; ++i) {
        CHECK(std::abs(anchor.shown[i] - (anchorStart[i] + (anchorEdge[i] - anchorStart[i]) * share)) < 1e-9);
        CHECK(std::abs(camera[i] - (initial[i] + (goal[i] - initial[i]) * share)) < 1e-9);
    }
    for (int i = 0; i < 2; ++i) {
        const double apparent = (camera[i] - initial[i]) * 1.024 - (anchor.shown[i] - anchorStart[i]);
        const double oldApparent = (camera[i] - initial[i]) * 1.024 - (anchorEdge[i] - anchorStart[i]);
        CHECK(apparent < 0.0 && oldApparent > 10.0); // no edge reversal
    }
    const double rounded[2] = { std::round(camera[0] * 2.0) / 2.0, std::round(camera[1] * 2.0) / 2.0 };
    double screen[2];
    gameViewAnchorScreen(anchor, camera, rounded, 1.024, 2.0, screen);
    for (int i = 0; i < 2; ++i) {
        const double ideal = camera[i] * 1.024 - anchor.shown[i];
        const double actual = rounded[i] * 1.024 - screen[i];
        CHECK(std::abs(actual - ideal) * 2.0 <= 0.500001);
    }
    // The drawn projection and the ground click use the same moving view.
    GameView moving = view;
    moving.centerPixel[0] = rounded[0]; moving.centerPixel[1] = rounded[1];
    moving.screenCenterSet = true;
    moving.screenCenter[0] = screen[0]; moving.screenCenter[1] = screen[1];
    moving.zoom = 1.024;
    CHECK(gameViewCenter(moving, &groundBetweenX, &groundBetweenZ));
    CHECK(gameViewProject(moving, groundBetweenX, 0.0, groundBetweenZ, &lx, &ly));
    CHECK(std::abs(lx - screen[0]) < 1e-6 && std::abs(ly - screen[1]) < 1e-6);
    double pickedX, pickedZ;
    CHECK(gameViewPickGround(moving, lx, ly, &pickedX, &pickedZ));
    CHECK(std::abs(pickedX - groundBetweenX) < 1e-6 && std::abs(pickedZ - groundBetweenZ) < 1e-6);
    CHECK(gameViewProject(moving, groundBetweenX + 1.25, 0.0, groundBetweenZ - 0.75, &lx, &ly));
    CHECK(gameViewPickGround(moving, lx, ly, &pickedX, &pickedZ));
    CHECK(std::abs(pickedX - groundBetweenX - 1.25) < 1e-6 && std::abs(pickedZ - groundBetweenZ + 0.75) < 1e-6);
    CHECK(gameViewProject(moving, groundBetweenX, 0.0, groundBetweenZ, &lx, &ly));
    CHECK(gameViewMatrix(moving, matrix));
    for (int row = 0; row < 4; ++row)
        c[row] = matrix[row] * groundBetweenX + matrix[8 + row] * groundBetweenZ + matrix[12 + row];
    CHECK(std::abs((c[0] / c[3] + 1.0) * 0.5 * moving.logicalWidth - lx) < 1e-3);
    CHECK(std::abs((1.0 - c[1] / c[3]) * 0.5 * moving.logicalHeight - ly) < 1e-3);
    for (int i = 0; i < 200; ++i) anchorStep(anchorEdge, true, 102, 3420, 1330, 0.016, false, false);
    CHECK(anchor.shown[0] == anchorEdge[0] && anchor.shown[1] == anchorEdge[1]);
    gameViewAnchorScreen(anchor, camera, rounded, 1.024, 2.0, screen);
    CHECK(screen[0] == anchorEdge[0] && screen[1] == anchorEdge[1]);
    // A stationary HUD/viewport change and a resize snap to their new anchor.
    anchorStep(anchorStart, true, 102, 3420, 1330, 0.016, false, false);
    CHECK(anchor.shown[0] == anchorStart[0] && anchor.shown[1] == anchorStart[1]);
    anchorStep(anchorEdge, true, 103, 3440, 1440, 0.016, false, false);
    CHECK(anchor.shown[0] == anchorEdge[0] && anchor.shown[1] == anchorEdge[1]);
    anchorStep(anchorStart, true, 104, 3440, 1440, 0.016, true, false);
    CHECK(anchor.shown[0] == anchorStart[0] && anchor.shown[1] == anchorStart[1]);
    const double farGoal[2] = { camera[0] + 500.0, camera[1] };
    const double jumpShare = gameViewGlide(camera, farGoal, 0.016, false);
    CHECK(jumpShare == 1.0);
    anchorStep(anchorEdge, true, 105, 3440, 1440, 0.016, false, jumpShare == 1.0);
    CHECK(anchor.shown[0] == anchorEdge[0] && anchor.shown[1] == anchorEdge[1]);
    anchorStep(anchorStart, false, 106, 3440, 1440, 0.016, false, false);
    CHECK(!anchor.valid);
    anchorStep(anchorStart, true, 106, 3440, 1440, 0.016, false, false);
    CHECK(anchor.valid && anchor.shown[0] == anchorStart[0] && anchor.shown[1] == anchorStart[1]);

    GameView bad = view;
    bad.centerPixel[0] = std::nan("");
    CHECK(!gameViewMatrix(bad, matrix) && !gameViewPickGround(bad, 10, 10, &lx, &ly));
    std::puts("game_view_tests: ok");
    return 0;
}
