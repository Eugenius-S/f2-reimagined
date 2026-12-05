#include "scene_overlay.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "scene_view.h"
#include "../color.h"
#include "../game_mouse.h"
#include "../map.h"
#include "../map_edge.h"
#include "../object.h"
#include "../scene_renderer/context.h"
#include "../scene_renderer/camera.h"
#include "../scene_renderer/game_view.h"
#include "../scene_renderer/picking.h"
#include "../scene_renderer/sprite_card.h"
#include "scene_objects.h"
#include "text_capture.h"
#include "../settings.h"
#include "../tile.h"
#include "../window_manager.h"

namespace fallout {
namespace scene {

namespace {

int localBackdropPanelIndex()
{
    int count = 0;
    windowGetDrawOrderWindow(0, &count);
    for (int index = count - 1; index >= 0; --index) {
        const Window* window = windowGetDrawOrderWindow(index, nullptr);
        if ((window->flags & (WINDOW_HIDDEN | WINDOW_LOCAL_SCENE_BACKDROP)) == WINDOW_LOCAL_SCENE_BACKDROP) {
            return index;
        }
    }
    return -1;
}

bool cornerIsCovered(int panelIndex, int x, int y, const TextCursorSnapshot& cursor)
{
    const int cursorX = x - cursor.x;
    const int cursorY = y - cursor.y;
    if (cursor.visible && cursorX >= 0 && cursorX < cursor.width && cursorY >= 0 && cursorY < cursor.height
        && cursor.pixels[static_cast<std::size_t>(cursorY) * cursor.pitch + cursorX] != cursor.transparentIndex) {
        return true;
    }
    for (int index = panelIndex + 1; const Window* window = windowGetDrawOrderWindow(index, nullptr); ++index) {
        const Rect& rect = window->rect;
        if ((window->flags & WINDOW_HIDDEN) == 0 && x >= rect.left && x <= rect.right && y >= rect.top && y <= rect.bottom) {
            return true;
        }
    }
    return false;
}

// Where the scene shows a hex, relative to where the tile window would draw it.
bool sceneTileShift(int tile, int* dx, int* dy)
{
    double pixel[2];
    double sceneX, sceneY;
    scene_renderer::gameViewTilePixel(tile, pixel);
    if (!scene_renderer::staticScreenFromGamePixel(pixel[0], pixel[1], &sceneX, &sceneY)) return false;
    int screenX, screenY;
    if (tileToScreenXY(tile, &screenX, &screenY) != 0) return false;
    *dx = static_cast<int>(std::lround(sceneX - (screenX + 16)));
    *dy = static_cast<int>(std::lround(sceneY - (screenY + 8)));
    return true;
}

// The hex the scene shows at a screen point.
int sceneTileAt(int x, int y)
{
    scene_renderer::GroundPickResult picked = {};
    return scene_renderer::pickStaticGroundTile(x, y, &picked) && hexGridTileIsValid(picked.tile) ? picked.tile : -1;
}

// Combat outlines (friend, foe, line of fire) round each critter, at the hex
// the scene shows it on, as the 2D picture draws them after the roofs.
struct OutlineProjection {
    scene_renderer::SpriteCardVertex corners[4];
};

bool projectOutlinePixel(double u, double v, double* x, double* y, void* context)
{
    const auto* projection = static_cast<const OutlineProjection*>(context);
    const auto& tl = projection->corners[0];
    const auto& bl = projection->corners[1];
    const auto& br = projection->corners[2];
    const auto& tr = projection->corners[3];
    const double weights[4] = { (1.0 - u) * (1.0 - v), (1.0 - u) * v, u * v, u * (1.0 - v) };
    const scene_renderer::SpriteCardVertex* corners[4] = { &tl, &bl, &br, &tr };
    double worldX = 0.0;
    double worldY = 0.0;
    double worldZ = 0.0;
    for (int index = 0; index < 4; index++) {
        worldX += weights[index] * corners[index]->x;
        worldY += weights[index] * corners[index]->y;
        worldZ += weights[index] * corners[index]->z;
    }
    return scene_renderer::staticScreenFromWorld(worldX, worldY, worldZ, x, y);
}

bool shownOutlineProjection(Object* object, OutlineProjection* context, int* fid, int* rotation)
{
    if (object == nullptr || context == nullptr || fid == nullptr || rotation == nullptr) return false;
    const SceneObjectArt shown = shownObjectArt(object);
    CacheEntry* handle = nullptr;
    Art* art = artLock(FrmId(shown.fid), &handle);
    if (art == nullptr) return false;
    int width = 0;
    int height = 0;
    artGetSize(art, object->frame, static_cast<Rotation>(shown.rotation), &width, &height);
    const int artX = art->xOffsets[shown.rotation];
    const int artY = art->yOffsets[shown.rotation];
    artUnlock(handle);
    scene_renderer::SpriteCardProjection projection;
    if (width <= 0 || height <= 0 || !scene_renderer::currentGameProjection(&projection)) return false;
    const scene_renderer::SpriteCardArt card = {
        object->tile, object->x, object->y, artX, artY, width, height,
    };
    if (!scene_renderer::standingSpriteCard(projection, card, context->corners, nullptr, nullptr)) return false;
    scene_renderer::staticFaceSpriteCardToCamera(context->corners);
    *fid = shown.fid;
    *rotation = shown.rotation;
    return true;
}

void drawOutline(Object* object, void* context)
{
    // The mouse's cursor objects draw with their outline in the cursor pass
    // (_obj_render_scene_overlay). A second outline here projects the flat
    // hexagon through the 3D camera and paints scaled ghost rings around the
    // cursor once the view turns or zooms.
    if (object == gGameMouseHexCursor || object == gGameMouseBouncingCursor) return;
    // A zoomed or turned view outlines through the shown card's projection
    // (149): the legacy path outlines the unturned sprite and misses the
    // critter on the screen.
    if (scene_renderer::sceneCameraTransformed() || cameraTurned()) {
        OutlineProjection projection = {};
        int fid = object->fid;
        int rotation = object->rotation;
        if (shownOutlineProjection(object, &projection, &fid, &rotation)) {
            objectDrawSceneOutline(object, fid, rotation, projectOutlinePixel, &projection);
            return;
        }
    }
    int dx = 0;
    int dy = 0;
    if (!sceneTileShift(object->tile, &dx, &dy)) return;
    object->x += dx;
    object->y += dy;
    objectDrawOutline(object, static_cast<Rect*>(context));
    object->x -= dx;
    object->y -= dy;
}

void drawOutlines(Rect* rect)
{
    objectVisitOutlined(gElevation, drawOutline, rect);
}

} // namespace

bool floatingTextScreenPosition(int tile, int offsetX, int offsetY, int* screenX, int* screenY)
{
    if ((!scene_renderer::sceneCameraTransformed() && !cameraTurned()) || screenX == nullptr
        || screenY == nullptr) return false;
    scene_renderer::SpriteCardProjection projection;
    if (!scene_renderer::currentGameProjection(&projection)) return false;
    double pixel[2];
    scene_renderer::gameViewTilePixel(tile, pixel);
    double worldX = 0.0;
    double worldZ = 0.0;
    if (!scene_renderer::spritePixelToGround(projection, pixel[0] + offsetX - 16, pixel[1], &worldX, &worldZ)) return false;
    const double worldY = (8.0 - offsetY) / projection.hpx;
    double x = 0.0;
    double y = 0.0;
    if (!scene_renderer::staticScreenFromWorld(worldX, worldY, worldZ, &x, &y)) return false;
    *screenX = static_cast<int>(std::lround(x));
    *screenY = static_cast<int>(std::lround(y));
    return true;
}

bool syncOverlay()
{
    const bool on = scene_renderer::isActive() && activeView() == View::Full && shouldPresent();
    const bool was = tileSceneOverlayActive();
    if (on != was) {
        tileSetSceneOverlay(on ? sceneTileShift : nullptr, sceneTileAt);
        objectSetSceneOutlines(on ? drawOutlines : nullptr);
    }
    // While on, every frame: floating text and the hex cursor follow the
    // scene's camera as it glides.
    if (on || was) tileWindowRefresh();
    return on;
}

bool refreshOverlayAfterScroll()
{
    if (!tileSceneOverlayActive() || mapEdgeIsMapperMode()) return false;
    // The 3D view owns the terrain. Refresh the cursor and text at the new center.
    tileWindowRefresh();
    return true;
}

void maskOverlay(const unsigned char* indices, int indexPitch, unsigned char* rgba, int rgbaPitch,
    int width, int height)
{
    static std::vector<unsigned char> shown;
    shown.resize(static_cast<size_t>(width) * height);
    if (!buildOverlayMask(shown.data(), width, height)) return;
    for (int y = 0; y < height; y++) {
        const unsigned char* index = indices + static_cast<size_t>(y) * indexPitch;
        const unsigned char* world = shown.data() + static_cast<size_t>(y) * width;
        unsigned char* pixel = rgba + static_cast<size_t>(y) * rgbaPitch;
        for (int x = 0; x < width; x++, pixel += 4) {
            if (overlayPixelIsTransparent(world[x], index[x])) {
                pixel[0] = pixel[1] = pixel[2] = pixel[3] = 0;
            } else {
                pixel[3] = 255;
            }
        }
    }
}

bool localBackdropPanelVisible()
{
    return localBackdropPanelIndex() >= 0;
}

bool buildOverlayMask(unsigned char* mask, int width, int height)
{
    if (!windowShownMask(gIsoWindow, mask, width, height)) return false;
    if (activeView() != View::Full || !shouldPresent()) return true;
    const int panelIndex = localBackdropPanelIndex();
    const Window* panel = windowGetDrawOrderWindow(panelIndex, nullptr);
    if (panel == nullptr) return true;

    // The corner radius is in window pixels. The indexed panel scales with the UI.
    const int radius = std::min({ static_cast<int>(std::lround(5.0 / settings.screen.scale_factor)),
        panel->width / 2, panel->height / 2 });
    TextCursorSnapshot cursor = {};
    textCaptureGetCursorSnapshot(&cursor);
    const Rect& rect = panel->rect;
    for (int dy = 0; dy < radius; ++dy) {
        for (int dx = 0; dx < radius; ++dx) {
            const double fromCenterX = radius - dx - 0.5;
            const double fromCenterY = radius - dy - 0.5;
            if (fromCenterX * fromCenterX + fromCenterY * fromCenterY <= radius * radius) continue;
            for (int y : { rect.top + dy, rect.bottom - dy }) {
                for (int x : { rect.left + dx, rect.right - dx }) {
                    if (x >= 0 && x < width && y >= 0 && y < height && !cornerIsCovered(panelIndex, x, y, cursor)) {
                        mask[static_cast<std::size_t>(y) * width + x] = kRoundedCorner;
                    }
                }
            }
        }
    }
    return true;
}

} // namespace scene
} // namespace fallout
