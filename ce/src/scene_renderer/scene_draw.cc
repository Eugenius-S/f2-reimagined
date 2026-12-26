#include "scene_draw.h"

#include <algorithm>
#include <cstdio>
#include <vector>

#include <lodepng.h>

#include "context.h"
#include "build_wait.h"
#include "gl_api.h"
#include "perf.h"
#include "post.h"
#include "../scene/scene_lights.h"
#include "../devtools/devtools.h"
#include "../scene/scene_overlay.h"
#include "../scene/scene_view.h"
#include "../settings.h"
#include "text_present.h"
#include "scene_internal.h"
#include "shadow.h"
#include "static_scene.h"
#include "sky.h"

namespace fallout {
namespace scene_renderer {

using namespace internal;

namespace {

// 157: the ground light's half-resolution bake. The plane's light and sun
// shadow cost the scene's most expensive fragment work (the light loop and
// the 25-tap shadow disk); once per frame they render into this buffer at a
// quarter of the pixels and the floor tiles sample it instead.
unsigned int gGroundBakeFbo = 0;
unsigned int gGroundBakeTexture = 0;
int gGroundBakeWidth = 0;
int gGroundBakeHeight = 0;
constexpr unsigned int kDrawFramebuffer = 0x8CA9;

void destroyGroundBake()
{
    if (gContext != nullptr) {
        if (gGroundBakeFbo != 0) glDeleteFramebuffers(1, &gGroundBakeFbo);
        if (gGroundBakeTexture != 0) glDeleteTextures(1, &gGroundBakeTexture);
    }
    gGroundBakeFbo = 0;
    gGroundBakeTexture = 0;
    gGroundBakeWidth = 0;
    gGroundBakeHeight = 0;
}

bool ensureGroundBake(int width, int height)
{
    if (width <= 0 || height <= 0) return false;
    if (gGroundBakeFbo != 0 && gGroundBakeWidth == width && gGroundBakeHeight == height) return true;
    destroyGroundBake();
    while (glGetError() != 0) {
    }
    // Creation is mid-draw: keep the floor atlas on the current texture
    // unit and the caller's draw target (including the glow framebuffer).
    int previousTexture = 0;
    int previousFbo = 0;
    glGetIntegerv(0x8069 /* GL_TEXTURE_BINDING_2D */, &previousTexture);
    glGetIntegerv(0x8CA6 /* GL_DRAW_FRAMEBUFFER_BINDING */, &previousFbo);
    glGenTextures(1, &gGroundBakeTexture);
    glBindTexture(kTexture2D, gGroundBakeTexture);
    glTexImage2D(kTexture2D, 0, kRgba8, width, height, 0, kRGBA, kUnsignedByte, nullptr);
    glTexParameteri(kTexture2D, kTextureMinFilter, kLinear);
    glTexParameteri(kTexture2D, kTextureMagFilter, kLinear);
    glTexParameteri(kTexture2D, kTextureWrapS, kClampToEdge);
    glTexParameteri(kTexture2D, kTextureWrapT, kClampToEdge);
    glGenFramebuffers(1, &gGroundBakeFbo);
    glBindFramebuffer(kDrawFramebuffer, gGroundBakeFbo);
    glFramebufferTexture2D(kDrawFramebuffer, 0x8CE0 /* GL_COLOR_ATTACHMENT0 */, kTexture2D, gGroundBakeTexture, 0);
    const bool complete = glGetError() == 0
        && glCheckFramebufferStatus(kDrawFramebuffer) == 0x8CD5 /* GL_FRAMEBUFFER_COMPLETE */;
    glBindFramebuffer(kDrawFramebuffer, previousFbo);
    glBindTexture(kTexture2D, previousTexture);
    if (!complete) {
        destroyGroundBake();
        return false;
    }
    gGroundBakeWidth = width;
    gGroundBakeHeight = height;
    return true;
}

void drawStaticPreview(bool withWalls, bool withHero)
{
    if (!gInitialized) return;
    if (waitPlaneActive()) {
        drawWaitPlane();
        return;
    }
    if (!gFloorLoaded) return;
    if (withWalls && !gWallsLoaded) return;
    SDL_GL_GetDrawableSize(gWindow, &gWindowWidth, &gWindowHeight);
    glViewport(0, 0, gWindowWidth, gWindowHeight);
    // The engine shows black where there is no floor and beyond the map.
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(kColorBufferBit | kDepthBufferBit);
    int x, y, width, height;
    if (!fitRect(gLogicalWidth, gLogicalHeight, gWindowWidth, gWindowHeight, &x, &y, &width, &height)) return;
    glViewport(x, y, width, height);

    float mvp[16];
    const StaticPreviewCamera camera = staticPreviewCamera(withWalls);
    GameView view;
    const bool flying = withWalls && flyCameraMvp(static_cast<float>(width) / height, mvp);
    if (!flying && (!withWalls || !currentGameView(&view) || !gameViewMatrix(view, mvp))) {
        makeFloorMvp(static_cast<float>(width) / height, camera, mvp);
    }
    glEnable(kDepthTest);
    glDepthFunc(kLess);
    glDepthMask(1);
    glDisable(kCullFace);
    if (withWalls) drawSceneSky(static_cast<float>(width) / height, width, height, flying);
    if (withWalls) {
        glDisable(kBlend);
    } else {
        glEnable(kBlend);
        glBlendFunc(kSrcAlpha, kOneMinusSrcAlpha);
    }
    glUseProgram(gSceneProgram);
    glUniform1i(gSceneCloseupFilterLocation, flying ? 1 : 0);
    bindStaticMapClipUniforms();
    glUniformMatrix4fv(gSceneMvpLocation, 1, 0, mvp);
    glUniform1i(gSceneDepthAtLocation, 0);
    // The fragment shader finds a solid's line of sight by its pixel.
    glUniform4f(gSceneViewportLocation, static_cast<float>(x), static_cast<float>(y), static_cast<float>(width),
        static_cast<float>(height));
    glUniform1i(gSceneTranslucentLocation, 0);
    glUniform1i(gScenePickLocation, 0);
    glUniform1i(gSceneSeeThroughLocation, 0);
    glUniform1i(gSceneEggPassLocation, 0);
    glUniform2f(gSceneRoofClipLocation, 0.0f, 0.0f);
    // The roof cut (114) rides with the roofs: where they draw, a card's part
    // above their plane hides as the game's roof picture hides it.
    const bool roofsDrawn = withHero && staticSoloKeeps(-1);
    auto roofClip = [&]() { glUniform2f(gSceneRoofClipLocation, roofClipHeight(), roofsDrawn ? 1.0f : 0.0f); };
    auto drawObjectCard = [&](const ObjectDraw& draw) {
        // The exterior canopies of Desperado and Shark Club cross their
        // own roof grids. Keep the normal depth test and the roof mesh;
        // skip only the clip mask for these two fascia cards.
        constexpr int kDesperadoMarquee = 0x020005D4; // CASENT06.FRM
        constexpr int kSharkClubMarquee = 0x020005DC; // CASENT26.FRM
        const bool fascia = roofsDrawn && !draw.flat
            && (draw.artFile == kDesperadoMarquee || draw.artFile == kSharkClubMarquee);
        if (fascia) glUniform2f(gSceneRoofClipLocation, 0.0f, 0.0f);
        glDrawArrays(kTriangles, draw.firstVertex, 6);
        if (fascia) roofClip();
    };
    // The game shows the hero through the walls and scenery he stands behind,
    // inside its egg: they are drawn without the egg's part first, and that
    // part blended over the hero and what lies behind at the end.
    const bool egg = withHero && bindEgg(x, y, width, height);
    const bool wallEgg = egg && withWalls && gWallSeeThroughAny && gWallSeeThroughTexture != 0;
    // The game's light as point lights: the floor and walls at each fragment,
    // sprites at their own hex, roofs by the ambient level.
    const bool lit = withHero && bindLight();
    // The sun's shadow map renders before the scene; the floor and the walls
    // sample it (uShadowOn). It restores the framebuffer and the viewport.
    perfMark("sky_light");
    const bool shadowed = withWalls && bindStaticShadows(mvp);
    perfMark("shadow");
    // 172: the load chain's split of the first scene draw.
    perfLoadMark("ff_shadow_done");
    if (!withWalls) glUniform1i(gSceneCloudOnLocation, 0);
    glUniform1i(gSceneShadowOnLocation, shadowed ? 1 : 0);
    // Nobody's own texels count as empty, until a draw says otherwise (the
    // wall pieces take the number from their vertices, 082 round 6).
    glUniform1i(gSceneShadowSelfFromVertexLocation, 0);
    glUniform1f(gSceneShadowSelfIdLocation, 0.0f);
    glUniform1i(gSceneLightModeLocation, 0);
    auto lightSprite = [&](int tile) {
        // tile -1: painted at full light (OBJECT_TRANS_WALL), or not known.
        glUniform1i(gSceneLightModeLocation, lit && tile >= 0 ? 3 : 0);
        if (lit && tile >= 0) setLightAnchor(tile);
    };
    auto shadowAtFeet = [&](float x, float z, bool ground = false, float groundY = 0.0f, float wallX = 0.0f,
                            float wallZ = 0.0f, bool feet = false, int group = -1) {
        glUniform1i(gSceneShadowGroupLocation, group);
        glUniform2f(gSceneShadowAnchorLocation, x, z);
        glUniform4f(gSceneShadowGroundLocation, ground ? 1.0f : 0.0f, groundY, wallX, wallZ);
        glUniform1f(gSceneShadowFeetLocation, feet ? 1.0f : 0.0f);
    };
    if (withWalls && gWallSeeThroughTexture != 0 && (wallEgg || lit)) {
        flushWallObjectTable();
        glActiveTexture(kTexture0 + 2);
        glBindTexture(kTexture2D, gWallSeeThroughTexture);
        glUniform1i(gSceneSeeThroughObjectsLocation, 2);
    }
    // 241: no card is in a group until its draw says so.
    glUniform1i(gSceneShadowGroupLocation, -1);
    bindShadowGroups(lit && shadowed, x, y, width, height);
    glActiveTexture(kTexture0);
    glUniform1i(gSceneTextureLocation, 0);
    glBindVertexArray(gFloorVao);
    glBindTexture(kTexture2D, gFloorTexture);
    const unsigned int contactTexture = flying && lit ? gFloorContactTexture : 0;
    if (contactTexture != 0) {
        constexpr int kFloorContactUnit = 12; // Unit 11 holds composite shadow verdicts through the object pass.
        glActiveTexture(kTexture0 + kFloorContactUnit);
        glBindTexture(kTexture2D, contactTexture);
        glUniform1i(gSceneFloorContactMaskLocation, kFloorContactUnit);
        glUniform4f(gSceneFloorContactRectLocation, gFloorContactRect[0], gFloorContactRect[1],
            gFloorContactRect[2], gFloorContactRect[3]);
        glActiveTexture(kTexture0);
    }

    // 157: the ground's light and sun shadow bake at a quarter of the pixel
    // work; the tiles below sample it (uGroundBakeMode 2) instead of running
    // the light loop and the 25-tap shadow disk per pixel. Keep the same
    // normalized space, but use the offscreen target's own zero-based origin.
    const bool bakeGround = lit && shadowed && gGroundBakeWidth >= 0
        && SDL_getenv("F2CE_NO_BAKE") == nullptr
        && ensureGroundBake(width / 2, height / 2);
    int unit7Texture = 0;
    if (bakeGround) {
        // 328: the bake's picture only changes when the camera, the sun, the
        // shadow map, the light or the shadow knobs (the cloud mode, the
        // density and the pixel size) did. Between those frames the tiles
        // sample the last bake bit for bit and the quarter-of-the-pixels pass
        // (most of the floor's cost at a standstill) is skipped.
        struct GroundBakeKey {
            float mvp[16];
            int width, height;
            int floorTexture;
            unsigned int contactTexture;
            int receiverGroup;
            bool cloudShadows;
            float shadowDensity;
            float shadowPixelSize;
            float sunDirection[3];
            float sunStrength;
            bool clipEnabled;
            float clipPlanes[12];
        };
        static GroundBakeKey bakedKey = {};
        static bool bakedValid = false;
        GroundBakeKey key = {};
        for (int i = 0; i < 16; i++) key.mvp[i] = mvp[i];
        key.width = gGroundBakeWidth;
        key.height = gGroundBakeHeight;
        key.floorTexture = static_cast<int>(gFloorTexture);
        key.contactTexture = contactTexture;
        // The bake renders before the floor draw binds the receiver, so it
        // reads the group the previous frame set (the same one at a standstill).
        key.receiverGroup = boundFloorReceiverGroup();
        key.cloudShadows = settings.scene3d.cloud_shadows;
        key.shadowDensity = static_cast<float>(settings.scene3d.shadow_density);
        key.shadowPixelSize = static_cast<float>(settings.scene3d.shadow_pixel_size);
        const scene::Sun& sun = scene::currentSun();
        key.sunDirection[0] = sun.direction[0];
        key.sunDirection[1] = sun.direction[1];
        key.sunDirection[2] = sun.direction[2];
        key.sunStrength = sun.strength;
        const MapClip clip = staticMapClip();
        key.clipEnabled = clip.enabled;
        if (clip.enabled) {
            for (int i = 0; i < 4; i++) {
                key.clipPlanes[i * 3] = clip.planes[i].x;
                key.clipPlanes[i * 3 + 1] = clip.planes[i].z;
                key.clipPlanes[i * 3 + 2] = clip.planes[i].offset;
            }
        }
        // The shadow-map redraw and the light change are pulses, not identity:
        // a pulse forces this frame's bake even when the last one also forced
        // one (two changes on consecutive frames would compare true to true
        // inside the key and skip the second). Cloud shadows move every frame,
        // so cloud frames keep the old every-frame bake, and the cloud flag in
        // the key re-renders once when the mode goes off.
        const bool shadowRedrawn = shadowMapRendered();
        const bool lightChanged = bakeLightInputsChanged();
        const bool reuse = bakedValid && !shadowRedrawn && !lightChanged
            && !key.cloudShadows
            && std::equal(key.mvp, key.mvp + 16, bakedKey.mvp)
            && key.width == bakedKey.width && key.height == bakedKey.height
            && key.floorTexture == bakedKey.floorTexture && key.receiverGroup == bakedKey.receiverGroup
            && key.contactTexture == bakedKey.contactTexture
            && key.cloudShadows == bakedKey.cloudShadows && key.shadowDensity == bakedKey.shadowDensity
            && key.shadowPixelSize == bakedKey.shadowPixelSize
            && std::equal(key.sunDirection, key.sunDirection + 3, bakedKey.sunDirection)
            && key.sunStrength == bakedKey.sunStrength && key.clipEnabled == bakedKey.clipEnabled
            && std::equal(key.clipPlanes, key.clipPlanes + 12, bakedKey.clipPlanes);
        if (!reuse) {
            int previousFbo = 0;
            glGetIntegerv(0x8CA6 /* GL_DRAW_FRAMEBUFFER_BINDING */, &previousFbo);
            glBindFramebuffer(kDrawFramebuffer, gGroundBakeFbo);
            glViewport(0, 0, width / 2, height / 2);
            glUniform4f(gSceneViewportLocation, 0.0f, 0.0f,
                static_cast<float>(width / 2), static_cast<float>(height / 2));
            glClearColor(1.0f, 1.0f, 1.0f, 1.0f);
            glClear(kColorBufferBit);
            glDepthMask(0);
            glUniform1i(gSceneGroundBakeModeLocation, 1);
            // Use the same floor lighting as the direct draw: mode 0 bakes
            // full white and never queries the ambient light or local lights.
            glUniform1i(gSceneLightModeLocation, 1);
            glUniform1f(gSceneCutoffLocation, -1.0f);
            glUniform1i(gSceneTexturedLocation, 1);
            glDrawArrays(kTriangles, 6,
                (gFloorExtensionFirst > 0 ? gFloorExtensionFirst : gFloorVertexCount) - 6);
            glBindFramebuffer(kDrawFramebuffer, previousFbo);
            glViewport(x, y, width, height);
            glUniform4f(gSceneViewportLocation, static_cast<float>(x), static_cast<float>(y),
                static_cast<float>(width), static_cast<float>(height));
            glDepthMask(1);
            glUniform1f(gSceneCutoffLocation, 0.01f);
            bakedKey = key;
            bakedValid = true;
        }
        // The bake map rides unit 7 for this frame's floor draw; the binding
        // restores right after the tiles (the roof grid owns the unit later in
        // the frame, and the next frame's shadow pass must not see the bake).
        glActiveTexture(kTexture0 + 7);
        glGetIntegerv(0x8069 /* GL_TEXTURE_BINDING_2D */, &unit7Texture);
        glBindTexture(kTexture2D, gGroundBakeTexture);
        glUniform1i(gSceneGroundBakeMapLocation, 7);
        glActiveTexture(kTexture0);
    }
    // 172: the load chain's split of the first scene draw.
    perfLoadMark("ff_bake_done");

    // Nothing lies below the floor, so it is painted first and hides nothing
    // (the donor's game view): cards and solids take the depth of their hex
    // row's plane, which can lie under the floor along the view ray. A fly
    // camera takes each vertex's own depth, so there the floor hides what
    // hangs below the ground: a wall picture's foot reaches under it (071).
    glDepthMask(0);
    glUniform1i(gSceneTexturedLocation, 0);
    glUniform1f(gSceneCutoffLocation, 0.01f);
    glUniform4f(gSceneColorLocation, 0.0f, 0.0f, 0.0f, 1.0f);
    // The map's empty floor fill belongs to the game camera. In flight, it
    // would paint a black sheet over the sky where the map ends.
    if (!flying) glDrawArrays(kTriangles, 0, 6);
    glDepthMask(flying ? 1 : 0);
    glUniform1i(gSceneTexturedLocation, 1);
    glUniform1f(gSceneCutoffLocation, 0.01f);
    glUniform1i(gSceneLightModeLocation, lit ? 1 : 0);
    if (bakeGround) glUniform1i(gSceneGroundBakeModeLocation, 2);
    bindFloorReceiver(lit && shadowed);
    // The sea extensions sit past the tiles in the buffer; an older sidecar
    // without them ends the buffer at the tiles (the count falls back so a
    // version 6 floor.bin keeps its whole draw).
    static const bool noFastFloor = SDL_getenv("F2CE_NO_FAST_FLOOR") != nullptr;
    const bool fastFloor = !noFastFloor && bakeGround && !flying && boundFloorReceiverGroup() < 0
        && devtools::shadowDebugRequested() == 0
        && bindFastFloorShader(mvp, x, y, width, height);
    glDrawArrays(kTriangles, 6,
        (gFloorExtensionFirst > 0 ? gFloorExtensionFirst : gFloorVertexCount) - 6);
    if (fastFloor) glUseProgram(gSceneProgram);
    bindFloorReceiver(false);
    if (contactTexture != 0) glUniform4f(gSceneFloorContactRectLocation, 0, 0, 0, 0);
    if (bakeGround) {
        glUniform1i(gSceneGroundBakeModeLocation, 0);
        glActiveTexture(kTexture0 + 7);
        glBindTexture(kTexture2D, unit7Texture);
        glActiveTexture(kTexture0);
    }
    // The sea past the map's water edges (168): flight and turned views only
    // (the game's own view stays pixel for pixel), and never cut by the clean
    // map edges, whose whole point is where the map ends - the sea goes on.
    // Flat colour: the water squares' own art is the sea's near-black, and a
    // tile stretched over miles would read as grids.
    if (gFloorExtensionCount > 0 && (flying || scene::cameraTurned())) {
        glUniform1i(gSceneClipEnabledLocation, 0);
        glUniform1i(gSceneTexturedLocation, 0);
        glUniform4f(gSceneColorLocation, gFloorSeaColor[0], gFloorSeaColor[1], gFloorSeaColor[2], 1.0f);
        glDrawArrays(kTriangles, gFloorExtensionFirst, gFloorExtensionCount);
        glUniform1i(gSceneTexturedLocation, 1);
        bindStaticMapClipUniforms();
    }
    glDepthMask(1);
    perfMark("floor");

    const bool withObjects = withHero && !gObjectDraws.empty() && gObjectVao != 0;
    if (withObjects) cullStaticObjectDraws(mvp);
    if (withObjects) {
        // Flat objects lie on the floor in the engine's draw order: later ones
        // paint over earlier ones, and they hide nothing drawn after them.
        glDepthMask(0);
        glUniform1f(gSceneCutoffLocation, 0.5f);
        roofClip();
        if (roofsDrawn) bindRoofGrid(7);
        glBindVertexArray(gObjectVao);
        for (const ObjectDraw& draw : gObjectDraws) {
            if (draw.pickOnly || draw.offView || !draw.flat || draw.tint[0] >= 0.0f) continue;
            lightSprite(draw.tile);
            shadowAtFeet(draw.anchorX, draw.anchorZ, draw.groundShadow, draw.groundY, draw.wallNormalX, draw.wallNormalZ, draw.feetShadow, draw.shadowGroup);
            glBindTexture(kTexture2D, draw.texture);
            glDrawArrays(kTriangles, draw.firstVertex, 6);
        }
        glDepthMask(1);
    }

    perfMark("flat_objects");
    // Depth anchors are made for the game camera: a fly camera looks from
    // anywhere and takes each vertex's own depth.
    glUniform1i(gSceneDepthAtLocation, flying ? 0 : 1);
    glUniform2f(gSceneRoofClipLocation, 0.0f, 0.0f);
    if (withWalls) {
        // Wall faces are seen from outside only, as in the donor's game view.
        glEnable(kCullFace);
        glUniform1f(gSceneCutoffLocation, 0.5f);
        glUniform1i(gSceneSeeThroughLocation, wallEgg ? 1 : 0);
        glUniform1i(gSceneEggPassLocation, wallEgg ? 1 : 0);
        glUniform1i(gSceneLightModeLocation, lit ? 2 : 0);
        // The walls' own texels count as empty at the compare: their object
        // row rides in the vertices (082 round 6, mechanism 2).
        glUniform1i(gSceneShadowSelfFromVertexLocation, 1);
        for (const WallBatch& batch : gWallBatches) {
            if (batch.flyOnly ? !flying : batch.gameOnly && flying) continue;
            glBindVertexArray(batch.vao);
            glBindTexture(kTexture2D, batch.texture);
            glDrawArrays(kTriangles, 0, static_cast<int>(batch.triangleCount * 3));
        }
        glUniform1i(gSceneShadowSelfFromVertexLocation, 0);
        glDisable(kCullFace);
    }
    perfMark("walls");
    if (withObjects) {
        glUniform1f(gSceneCutoffLocation, 0.5f);
        glUniform1i(gSceneEggPassLocation, egg ? 1 : 0);
        roofClip();
        if (roofsDrawn) bindRoofGrid(7);
        glBindVertexArray(gObjectVao);
        for (const ObjectDraw& draw : gObjectDraws) {
            if (draw.pickOnly || draw.offView || draw.flat || draw.tint[0] >= 0.0f) continue;
            glUniform1i(gSceneSeeThroughLocation, egg && draw.seeThrough ? 2 : 0);
            lightSprite(draw.tile);
            shadowAtFeet(draw.anchorX, draw.anchorZ, draw.groundShadow, draw.groundY, draw.wallNormalX, draw.wallNormalZ, draw.feetShadow, draw.shadowGroup);
            glBindTexture(kTexture2D, draw.texture);
            drawObjectCard(draw);
        }
    }
    perfMark("objects");
    glUniform1i(gSceneSeeThroughLocation, 0);
    glUniform1i(gSceneEggPassLocation, 0);
    glUniform2f(gSceneRoofClipLocation, 0.0f, 0.0f);
    if (withHero && gHeroLoaded) {
        StaticHeroInfo hero;
        lightSprite(staticHeroInfo(&hero) ? hero.tile : -1);
        double hx = 0.0, hz = 0.0;
        // The hero is a critter: the feet verdict keeps the walker's crisp
        // one-pixel darkening at a shadow edge (109).
        if (lightAnchorGround(hero.tile, &hx, &hz)) {
            shadowAtFeet(static_cast<float>(hx), static_cast<float>(hz), false, 0.0f, 0.0f, 0.0f, true);
        }
        glUniform1f(gSceneCutoffLocation, 0.5f);
        glBindVertexArray(gHeroVao);
        glBindTexture(kTexture2D, gHeroTexture);
        glDrawArrays(kTriangles, 0, 6);
    }
    if (egg) {
        glEnable(kBlend);
        glBlendFunc(kSrcAlpha, kOneMinusSrcAlpha);
        glDepthMask(0);
        glUniform1i(gSceneEggPassLocation, 2);
        glUniform1f(gSceneCutoffLocation, 0.5f);
        glUniform2f(gSceneRoofClipLocation, 0.0f, 0.0f);
        scissorToEgg();
        if (wallEgg) {
            glEnable(kCullFace);
            glUniform1i(gSceneSeeThroughLocation, 1);
            glUniform1i(gSceneLightModeLocation, lit ? 2 : 0);
            for (const WallBatch& batch : gWallBatches) {
                if (batch.flyOnly ? !flying : batch.gameOnly && flying) continue;
                glBindVertexArray(batch.vao);
                glBindTexture(kTexture2D, batch.texture);
                glDrawArrays(kTriangles, 0, static_cast<int>(batch.triangleCount * 3));
            }
            glDisable(kCullFace);
        }
        if (withObjects) {
            glUniform1i(gSceneSeeThroughLocation, 2);
            roofClip();
            if (roofsDrawn) bindRoofGrid(7);
            glBindVertexArray(gObjectVao);
            for (const ObjectDraw& draw : gObjectDraws) {
                if (draw.pickOnly || draw.offView || draw.flat || draw.tint[0] >= 0.0f || !draw.seeThrough) continue;
                lightSprite(draw.tile);
                shadowAtFeet(draw.anchorX, draw.anchorZ, draw.groundShadow, draw.groundY, draw.wallNormalX,
                    draw.wallNormalZ, draw.feetShadow, draw.shadowGroup);
                glBindTexture(kTexture2D, draw.texture);
                drawObjectCard(draw);
            }
        }
        glDisable(kScissorTest);
        glUniform1i(gSceneSeeThroughLocation, 0);
        glUniform1i(gSceneEggPassLocation, 0);
        glDepthMask(1);
        glDisable(kBlend);
    }
    if (withObjects) {
        glEnable(kBlend);
        // The shader gives the blend with its light applied (premultiplied).
        glBlendFunc(kOne, kOneMinusSrcAlpha);
        glDepthMask(0);
        glUniform1i(gSceneTranslucentLocation, 1);
        glUniform1f(gSceneCutoffLocation, 0.5f);
        roofClip();
        if (roofsDrawn) bindRoofGrid(7);
        glBindVertexArray(gObjectVao);
        for (const ObjectDraw& draw : gObjectDraws) {
            if (draw.pickOnly || draw.offView || draw.tint[0] < 0.0f) continue;
            lightSprite(draw.tile);
            shadowAtFeet(draw.anchorX, draw.anchorZ, draw.groundShadow, draw.groundY, draw.wallNormalX, draw.wallNormalZ, draw.feetShadow, draw.shadowGroup);
            glUniform3f(gSceneTintLocation, draw.tint[0], draw.tint[1], draw.tint[2]);
            glUniform1i(gSceneGlassGrayLocation, draw.glassGray ? 1 : 0);
            glBindTexture(kTexture2D, draw.texture);
            drawObjectCard(draw);
        }
        glUniform1i(gSceneTranslucentLocation, 0);
        glDepthMask(1);
        glDisable(kBlend);
    }
    perfMark("hero_egg_glass");
    glUniform2f(gSceneRoofClipLocation, 0.0f, 0.0f);
    glUniform1i(gSceneLightModeLocation, 4); // roof material, also when lights are disabled
    glUniform1f(gSceneLightValueLocation, lightAmbient());
    if (withHero && staticSoloKeeps(-1)) drawRoofs(x, y, width, height); // solo: no roofs
    glUniform1i(gSceneLightModeLocation, 0);
    glUniform1i(gSceneDepthAtLocation, 0);
    perfMark("roofs");

    glDisable(kBlend);
    glDisable(kDepthTest);
    glDepthMask(1);
    glBindVertexArray(0);
    glUseProgram(0);
}

} // namespace

void drawStaticFloor()
{
    drawStaticPreview(false, false);
}

void drawStaticWallPreview()
{
    drawStaticPreview(true, false);
}

void drawStaticHeroPreview()
{
    drawStaticPreview(true, true);
}

namespace {

// The back buffer as drawn so far, into top-down RGBA rows: the GL readback
// the file variants encode (183), and the buffer form the save preview reads
// (134).
bool readBackBuffer(std::vector<unsigned char>& topDown, int drawableWidth, int drawableHeight, std::string* error)
{
    if (drawableWidth <= 0 || drawableHeight <= 0) {
        if (error != nullptr) *error = "invalid OpenGL backbuffer dimensions";
        return false;
    }
    const size_t rowBytes = static_cast<size_t>(drawableWidth) * 4;
    std::vector<unsigned char> bottomUp(rowBytes * static_cast<size_t>(drawableHeight));
    topDown.resize(bottomUp.size());
    glPixelStorei(kPackAlignment, 1);
    glReadPixels(0, 0, drawableWidth, drawableHeight, kRGBA, kUnsignedByte, bottomUp.data());
    glPixelStorei(kPackAlignment, kDefaultPackAlignment);
    if (glGetError() != 0) {
        if (error != nullptr) *error = "OpenGL backbuffer read failed";
        return false;
    }
    for (int row = 0; row < drawableHeight; row++) {
        const unsigned char* source = bottomUp.data() + rowBytes * static_cast<size_t>(drawableHeight - 1 - row);
        unsigned char* destination = topDown.data() + rowBytes * static_cast<size_t>(row);
        std::copy(source, source + rowBytes, destination);
    }
    return true;
}

bool writeBackBufferPng(const std::filesystem::path& path, int drawableWidth, int drawableHeight, std::string* error)
{
    std::vector<unsigned char> topDown;
    if (!readBackBuffer(topDown, drawableWidth, drawableHeight, error)) return false;
    const unsigned encodeError = lodepng::encode(path.string(), topDown,
        static_cast<unsigned>(drawableWidth), static_cast<unsigned>(drawableHeight), LCT_RGBA, 8);
    if (encodeError != 0) {
        std::error_code ec;
        std::filesystem::remove(path, ec); // Remove only output this call may have partially written.
        if (error != nullptr) *error = std::string("PNG encode failed: ") + lodepng_error_text(encodeError);
        return false;
    }
    return true;
}

// The redraw behind every frame capture: the frame shown in the window,
// presented again so the readback below sees it whole.
bool presentFrameForCapture(const unsigned char* rgba, int frameWidth, int frameHeight, int pitch, std::string* error)
{
    // Reuse the prepared sharp pass from the same frame shown live.
    const PreparedSharpTextFrame& text = preparedSharpTextFrame();
    const bool sharpReady = text.active && text.width == frameWidth && text.height == frameHeight
        && uploadSharpTextOverlay(text.overlay);
    if (text.active && !sharpReady) disableSharpText("OpenGL upload failed during frame capture");
    // The next present clears and redraws the back buffer; nothing is swapped.
    presentFrame(sharpReady ? text.restoredRgba.data() : rgba,
        frameWidth, frameHeight, sharpReady ? text.rgbaPitch : pitch);
    if (sharpReady && !drawPreparedSharpTextOverlay()) {
        disableSharpText("OpenGL draw failed during frame capture");
        presentFrame(rgba, frameWidth, frameHeight, pitch);
    }
    return true;
}

} // namespace

bool captureFramePng(const std::filesystem::path& path, const unsigned char* rgba, int frameWidth, int frameHeight,
    int pitch, int* width, int* height, std::string* error)
{
    auto fail = [&](const std::string& message) {
        if (error != nullptr) *error = message;
        return false;
    };
    if (!gInitialized || rgba == nullptr) return fail("OpenGL renderer is unavailable");
    std::error_code existsError;
    if (std::filesystem::exists(path, existsError)) return fail("snapshot path already exists");
    int drawableWidth = 0;
    int drawableHeight = 0;
    SDL_GL_GetDrawableSize(gWindow, &drawableWidth, &drawableHeight);
    if (drawableWidth <= 0 || drawableHeight <= 0) return fail("OpenGL drawable has no pixels");
    while (glGetError() != 0) {
    }
    presentFrameForCapture(rgba, frameWidth, frameHeight, pitch, error);
    std::string message;
    if (!writeBackBufferPng(path, drawableWidth, drawableHeight, &message)) return fail(message);
    if (width != nullptr) *width = drawableWidth;
    if (height != nullptr) *height = drawableHeight;
    if (error != nullptr) error->clear();
    return true;
}

bool capturePresentedFramePng(const std::filesystem::path& path, int* width, int* height, std::string* error)
{
    auto fail = [&](const std::string& message) {
        if (error != nullptr) *error = message;
        return false;
    };
    if (!gInitialized) return fail("OpenGL renderer is unavailable");
    std::error_code existsError;
    if (std::filesystem::exists(path, existsError)) return fail("snapshot path already exists");
    int drawableWidth = 0;
    int drawableHeight = 0;
    SDL_GL_GetDrawableSize(gWindow, &drawableWidth, &drawableHeight);
    if (drawableWidth <= 0 || drawableHeight <= 0) return fail("OpenGL drawable has no pixels");
    std::string message;
    if (!writeBackBufferPng(path, drawableWidth, drawableHeight, &message)) return fail(message);
    if (width != nullptr) *width = drawableWidth;
    if (height != nullptr) *height = drawableHeight;
    if (error != nullptr) error->clear();
    return true;
}

bool capturePresentedFrameBuffer(std::vector<unsigned char>& rgba, int* width, int* height, std::string* error)
{
    if (!gInitialized) return false;
    int drawableWidth = 0;
    int drawableHeight = 0;
    SDL_GL_GetDrawableSize(gWindow, &drawableWidth, &drawableHeight);
    if (drawableWidth <= 0 || drawableHeight <= 0) return false;
    if (!readBackBuffer(rgba, drawableWidth, drawableHeight, error)) return false;
    if (width != nullptr) *width = drawableWidth;
    if (height != nullptr) *height = drawableHeight;
    return true;
}

bool captureFrameBuffer(const unsigned char* rgba, int frameWidth, int frameHeight, int pitch,
    std::vector<unsigned char>& out, int* width, int* height, std::string* error)
{
    auto fail = [&](const std::string& message) {
        if (error != nullptr) *error = message;
        return false;
    };
    if (!gInitialized || rgba == nullptr) return fail("OpenGL renderer is unavailable");
    int drawableWidth = 0;
    int drawableHeight = 0;
    SDL_GL_GetDrawableSize(gWindow, &drawableWidth, &drawableHeight);
    if (drawableWidth <= 0 || drawableHeight <= 0) return fail("OpenGL drawable has no pixels");
    while (glGetError() != 0) {
    }
    presentFrameForCapture(rgba, frameWidth, frameHeight, pitch, error);
    if (!readBackBuffer(out, drawableWidth, drawableHeight, error)) return false;
    if (width != nullptr) *width = drawableWidth;
    if (height != nullptr) *height = drawableHeight;
    if (error != nullptr) error->clear();
    return true;
}

bool captureStaticFloorPng(const std::filesystem::path& path, int* width, int* height, std::string* error)
{
    return captureStaticPreviewPng(path, false, false, width, height, error);
}

namespace {

// The redraw behind both preview captures: the preview render into the back
// buffer, no swap, no file write (183). Callers read the back buffer after it.
bool presentStaticPreview(bool withWalls, bool withHero, bool includeOverlay,
    int drawableWidth, int drawableHeight, std::string* error)
{
    auto fail = [&](const std::string& message) {
        if (error != nullptr) *error = message;
        return false;
    };
    // Read only our preview render. Do not swap or touch game/map state.
    while (glGetError() != 0) {
    }
    const bool glow = beginSceneCapture();
    drawStaticPreview(withWalls, withHero);
    if (glow) compositeGlow();
    // 157 diagnostics: F2CE_CAPTURE_NO_OVERLAY strips the game overlay quad,
    // so a capture shows the scene render alone.
    const bool captureOverlay = includeOverlay && SDL_getenv("F2CE_CAPTURE_NO_OVERLAY") == nullptr;
    if (captureOverlay && withHero && gSceneOverlayReady && !staticFlyCameraActive()) {
        // With what the game draws over it, as presented.
        glViewport(0, 0, drawableWidth, drawableHeight);
        glEnable(kBlend);
        glBlendFunc(1 /* GL_ONE */, kOneMinusSrcAlpha);
        drawQuad(gTextureWidth, gTextureHeight, gTextureWidth * 4, nullptr, 0, 0, gLogicalWidth, gLogicalHeight);
        glDisable(kBlend);
        const PreparedSharpTextFrame& text = preparedSharpTextFrame();
        if (text.active) {
            const bool uploaded = uploadSharpTextOverlay(text.overlay);
            if (!uploaded) disableSharpText("OpenGL upload failed during static preview capture");
            if (uploaded && drawPreparedSharpTextOverlay()) {
                // The sharp pass completed over the cached game overlay.
            } else {
                if (uploaded) disableSharpText("OpenGL draw failed during static preview capture");
                const bool fallbackGlow = beginSceneCapture();
                drawStaticPreview(withWalls, withHero);
                if (fallbackGlow) compositeGlow();
                if (withHero && gSceneOverlayReady) {
                    std::vector<unsigned char> fallback = text.originalRgba;
                    scene::maskOverlay(text.originalIndices.data(), text.indexPitch,
                        fallback.data(), text.rgbaPitch, text.width, text.height);
                    drawSceneOverlay(fallback.data(), text.width, text.height, text.rgbaPitch);
                }
            }
        }
    }
    if (glGetError() != 0) return fail(withWalls
        ? "static wall draw failed before snapshot" : "static floor draw failed before snapshot");
    if (error != nullptr) error->clear();
    return true;
}

} // namespace

bool captureStaticPreviewPng(const std::filesystem::path& path, bool withWalls, bool withHero,
    int* width, int* height, std::string* error, bool includeOverlay)
{
    auto fail = [&](const std::string& message) {
        if (error != nullptr) *error = message;
        return false;
    };
    if (!gInitialized || !gFloorLoaded) return fail("static floor preview is not loaded");
    if (withWalls && !gWallsLoaded) return fail("static wall preview is not loaded");
    if (withHero && !gHeroLoaded) return fail("current hero frame is unavailable");
    std::error_code existsError;
    if (std::filesystem::exists(path, existsError)) return fail("snapshot path already exists");
    if (existsError) return fail("cannot inspect snapshot path");

    int drawableWidth = 0;
    int drawableHeight = 0;
    SDL_GL_GetDrawableSize(gWindow, &drawableWidth, &drawableHeight);
    if (drawableWidth <= 0 || drawableHeight <= 0) return fail("OpenGL drawable has no pixels");

    std::string message;
    if (!presentStaticPreview(withWalls, withHero, includeOverlay, drawableWidth, drawableHeight, &message)) {
        return fail(message);
    }
    if (!writeBackBufferPng(path, drawableWidth, drawableHeight, &message)) return fail(message);
    if (width != nullptr) *width = drawableWidth;
    if (height != nullptr) *height = drawableHeight;
    if (error != nullptr) error->clear();
    return true;
}

bool captureStaticPreviewBuffer(bool withWalls, bool withHero, bool includeOverlay,
    std::vector<unsigned char>& rgba, int* width, int* height, std::string* error)
{
    auto fail = [&](const std::string& message) {
        if (error != nullptr) *error = message;
        return false;
    };
    if (!gInitialized || !gFloorLoaded) return fail("static floor preview is not loaded");
    if (withWalls && !gWallsLoaded) return fail("static wall preview is not loaded");
    if (withHero && !gHeroLoaded) return fail("current hero frame is unavailable");

    int drawableWidth = 0;
    int drawableHeight = 0;
    SDL_GL_GetDrawableSize(gWindow, &drawableWidth, &drawableHeight);
    if (drawableWidth <= 0 || drawableHeight <= 0) return fail("OpenGL drawable has no pixels");

    std::string message;
    if (!presentStaticPreview(withWalls, withHero, includeOverlay, drawableWidth, drawableHeight, &message)) {
        return fail(message);
    }
    if (!readBackBuffer(rgba, drawableWidth, drawableHeight, &message)) return fail(message);
    if (width != nullptr) *width = drawableWidth;
    if (height != nullptr) *height = drawableHeight;
    if (error != nullptr) error->clear();
    return true;
}

// 134: the pointer form the save preview reads; the same static scene render
// into a caller's buffer, without touching a file.
bool captureStaticPreviewRgba(bool withWalls, bool withHero, std::vector<unsigned char>* rgba,
    int* width, int* height, std::string* error, bool includeOverlay)
{
    if (rgba == nullptr) {
        if (error != nullptr) *error = "RGBA destination is null";
        return false;
    }
    return captureStaticPreviewBuffer(withWalls, withHero, includeOverlay, *rgba, width, height, error);
}

} // namespace scene_renderer
} // namespace fallout
