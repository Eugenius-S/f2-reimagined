#include "devtools.h"
#include "owner_shot.h"
#include "snapshot_json.h"
#include "snapshot_rows.h"
#include "snapshot_palette.h"
#include "preferences_probe.h"
#include "ui_fixture.h"
#include "weapon_effect_fixture.h"
#include "muzzle_fixture.h"
#include "../scene/effect_emission.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <cctype>
#include <cmath>
#include <string>

#include <algorithm>
#include <bitset>
#include <exception>
#include <filesystem>
#include <string>
#include <vector>

#include "../art.h"
#include "../actions.h"
#include "../animation.h"
#include "../color.h"
#include "../combat.h"
#include "../combat_ai.h"
#include "../critter.h"
#include "../cycle.h"
#include "../db.h"
#include "../debug.h"
#include "../dev_output.h"
#include "../dialog.h"
#include "../draw.h"
#include "../input.h"
#include "../light.h"
#include "../kb.h"
#include "../dinput.h"
#include "../map.h"
#include "../map_edge.h"
#include "../map_defs.h"
#include "../game.h"
#include "../game_dialog.h"
#include "../game_mouse.h"
#include "../input.h"
#include "../interface.h"
#include "../loadsave.h"
#include "../object.h"
#include "../preferences.h"
#include "../mouse.h"
#include "../movie.h"
#include "../platform/git_version.h"
#include "../proto.h"
#include "../platform_compat.h"
#include "../random.h"
#include "../scene/scene_lights.h"
#include "../scene/text_capture.h"
#include "../scripts.h"
#include "../scene/scene_objects.h"
#include "../scene/scene_settings.h"
#include "../scene/scene_view.h"
#include "../scene_renderer/build_wait.h"
#include "../scene_renderer/perf.h"
#include "../scene_renderer/game_view.h"
#include "../scene_renderer/camera.h"
#include "../scene_renderer/map_clip.h"
#include "../scene_renderer/sprite_card.h"
#include "../scene_renderer/context.h"
#include "../scene_renderer/live_objects.h"
#include "../scene_renderer/picking.h"
#include "../scene_renderer/scene_draw.h"
#include "../scene_renderer/shadow.h"
#include "../scene_renderer/post.h"
#include "../scene_renderer/gl_api.h"
#include "../scene_renderer/scene_internal.h"
#include "../scene_renderer/static_scene.h"
#include "../scene_renderer/text_present.h"
#include "../settings.h"
#include "../scene/menu_text.h"
#include "../svga.h"
#include "../text_font.h"
#include "../tile.h"
#include "../window_manager.h"
#include "../worldmap.h"

#include <SDL.h>
#include <SDL_opengl.h>

#if defined(_WIN32)
#include <windows.h>
#endif

namespace fallout {
namespace devtools {

namespace {

// Our log files live in logs/, not next to the exe.
std::string devLogPath(const char* name)
{
    return (dev_output::outputDirectory("logs") / name).string();
}

// --- state -----------------------------------------------------------------

bool gEnabled = false;
bool gTransitionMonitor = false;
bool gTransitionMonitorInitialized = false;
bool gTransitionArrivalCapturePending = false;
bool gTransitionFirst2dCaptureDone = false;
bool gTransitionFirst2dCapturePassed = false;
char gTransitionFirst2dCaptureStatus[128] = {};
bool gTransitionLiveCapturePending = false;
int gTransitionMonitorSerial = 0;
int gTransitionMonitorFrames = 0;
int gTransitionMonitorPresentId = 0;
int gTransitionArrivalFrameCount = 0;
char gTransitionMonitorKey[96] = {};
char gTransitionMonitorPreviousKey[96] = {};
char gTransitionMonitorHistory[16][224] = {};
char gTransitionArrivalFrames[200][224] = {};
int gTransitionMonitorHistoryCount = 0;
int gTransitionMonitorHistoryNext = 0;
bool gListMaps = false;
FixedScreenOptions gFixedScreenOptions;
char gStartupMap[16] = {};
int gStartupElevation = 0;
bool gStartupApplied = false;
bool gStartupTargetSettled = true;
bool gStartupTargetAwaitingFinal = false;
bool gStartupFloorPreviewRequested = false;
bool gStartupWallPreviewRequested = false;
bool gStartupHeroPreviewRequested = false;
bool gStartupWalkPreviewRequested = false;
bool gStartupFloorPreviewAttempted = false;
int gStartupFloorPreviewReturnAfter = 0;
int gStartupFloorPreviewFramesRemaining = 0;
bool gSnapshotOncePending = false;
// 186: the main menu captured and the game closed; "plain" leaves the wide
// picture out, as in an install that lost it.
bool gMenuSnapshot = false;
bool gMenuWithoutWideArt = false;
bool gLiveSnapshotOncePending = false;
bool gForceLiveSnapshot = false;
bool gScriptedModalSnapshotPending = false;
Uint32 gLiveSnapshotNotBefore = 0;
bool gSavePreviewFixtureRequested = false;
bool gSavePreviewFixtureActive = false;
bool gSavePreviewFixtureCaptured = false;
bool gSavePreviewFixtureLoadActive = false;
bool gSavePreviewFixtureLoadCaptured = false;
bool gExistingSavePreviewFixtureRequested = false;
int gScrollProbeKey = -1;
int gScrollProbeStage = 0;
int gScrollProbeStartTile = -1;
int gScrollProbeFrames = 0;
int gScrollEdgeDirection = -1;
int gScrollEdgeStage = 0;
int gScrollEdgeStartTile = -1;
int gScrollEdgeStableFrames = 0;
int gScrollEdgeTotalFrames = 0;
bool gFollowHeroProbe = false;
int gFollowHeroStage = 0;
int gFollowHeroStartTile = -1;
int gFollowHeroLastCenter = -1;
int gFollowHeroStableFrames = 0;
bool gWalkProbe = false;
int gWalkProbeStage = 0;
int gWalkProbeStartTile = -1;
int gWalkProbeTargetTile = -1;
int gWalkProbeStartCenter = -1;
int gWalkProbeFrames = 0;
bool gWalkProbeCenterChanged = false;
bool gSkipScriptBlocking = false;
bool gDialogSkipReported = false;
bool gMovieSkipReported = false;
bool gWatchdogEnabled = false;
bool gClockLadder = false;
int gClockLadderStage = -1;
bool gClassicClockLadderCapturePending = false;
bool gPreferencesSnapshotPending = false;
bool gPreferencesSnapshotActive = false;
bool gPreferencesSnapshotBottom = false;
// The 3D toggle probe's post-panel hold (211): frames left before the
// evidence snapshot and the exit.
int gPreferencesPostFrameHold = 0;
std::string gPreferencesSnapshotDropdown;
// --dev-map-tour: the map elevations to visit after the startup one; the
// step counts snapshots taken (-1: no tour).
struct TourStop {
    std::string map;
    int elevation;
    int viewTile; // -1: where the game puts the view
    // Batch views of one thing (the shapes eval): only what stands within
    // `solo` hexes of the view tile, from the fly camera `turn` degrees round
    // and `distance` units away. solo -1: everything; turn NaN: no flight.
    int solo = -1;
    double turn = std::nan("");
    double distance = -1.0;
};
// --dev-classic: the same startup and snapshots without the 3D scene.
bool gClassic = false;
std::vector<TourStop> gTour;
int gTourStep = -1;
int gTourFrames = 0;
bool gStillSnapshot = false;
bool gBackgroundGlow = false;
double gDevGlowStrength = -1.0;
bool gDevCyclePalette = false;
bool gDevCycleZero = false;
int gGlowLadderStep = -1;
std::vector<double> gGlowLevels = { 0.5, 1.0, 2.0, 4.0, 8.0 };
bool gBackgroundShadows = false; // --dev-shadows: sun and cloud shadows stay on in a background run
bool gBackgroundSunShadows = false; // --dev-sun-shadows: sun shadows only, for A/B captures
bool gBackgroundCloudShadows = false; // --dev-cloud-shadows: clouds only, for A/B captures
double gDevCloudPhase = -1.0; // --dev-cloud-phase: cloud-only time, in game minutes
int gShadowDebug = 0; // --dev-shadow-debug=N: 1 factor, 2 fade, 3 coverage
bool gDevNoSpriteSides = false; // --dev-no-sprite-sides: sprites keep their own side (087's "before")
bool gDevOpenDoors = false; // --dev-open-doors: every door of the map stands open, once
bool gDevOpenDoorsDone = false;
bool gCombatFixtureRequested = false;
bool gCombatFixtureWaitLogged = false;
int gCombatFixtureTargetTile = -1;
int gCombatFixturePhase = 0; // 1 aim, 2 attack, 3 enemy turn, 4 ended
// Frames the fixture's own combat start may take: the A-key attack lands in
// scriptsHandleRequests like any script-started fight, and only this window
// lets one through (the map's own entry-script fights stay skipped).
int gCombatFixtureAttackWindow = 0;
Object* gCombatFixtureTarget = nullptr;
int gCombatFixtureTargetX = -1;
int gCombatFixtureTargetY = -1;
int gCombatFixtureStartingHp = -1;
int gCombatFixtureFrames = 0;
int gCombatFixtureEnemyTile = -1;
int gCombatFixtureEnemyPhaseFrames = 0;
bool gCombatFixtureEndTurnQueued = false;
bool gCombatFixtureEnemyActed = false;
bool gCombatFixtureIsClassic = false;
double gDevZoom = -1.0; // --dev-zoom=D: the background run's 3D zoom (default 1)
int gDevAmbient = -1; // --dev-ambient: the map's ambient light held there (night views)
double gDevHour = -1.0; // --dev-hour: the game hour set on the map, once
bool gDevHourSet = true;
bool gDevFly = false; // --dev-fly: the fly camera takes off at the first 3D frame (snapshots)
// --dev-fly-turn=D, --dev-fly-pitch=D, --dev-fly-distance=U: then it circles
// the point it looks at, D degrees round, D degrees above the floor, U units
// from it (a side view of a thing).
double gDevFlyTurn = 0.0;
double gDevCameraTurn = 0; // degrees; legacy --dev-camera-turn=N still means quarter turns
bool gDevCameraTurnKeys = false; // --dev-camera-turn-keys: this background run wants [ and ] to work
double gDevFlyPitch = -1.0;
double gDevFlyDistance = -1.0;
double gDevFlyLift = 0.0; // move the inspection camera vertically after aiming
unsigned int gDevFlyCircleFrames = 0; // frames spent waiting for the fly axes to settle
int gViewTile = -1;
bool gViewTileApplied = false;
int gHeroTile = -1; // --dev-hero-tile: the hero is put there before the scene starts
char gSnapshotRun[33] = {};
bool gDialogFixtureRequested = false;
bool gDialogFixtureSynthetic = false;
bool gDialogFixtureStarted = false;
bool gDialogFixtureFinished = false;
bool gDialogFixtureBaselineCaptured = false;
bool gDialogPageInspectRequested = false;
int gDialogPageInspectStage = 0;
std::vector<std::string> gDialogPageInspectInitialText;
bool gDialogCursorCheckRequested = false;
int gDialogCursorCheckStage = 0;
bool gDialogLayoutCheckRequested = false;
bool gDialogCursorCheckCursorMoveInProgress = false;
scene::TextRecord gDialogCursorCheckRecord;
std::vector<unsigned char> gDialogCursorCheckOverlayBefore;
int gDialogCursorCheckTargetLogicalX = -1;
int gDialogCursorCheckTargetLogicalY = -1;
int gDialogCursorCheckTargetPhysicalX = -1;
int gDialogCursorCheckTargetPhysicalY = -1;
int gDialogCursorCheckTransparentLogicalX = -1;
int gDialogCursorCheckTransparentLogicalY = -1;
int gDialogCursorCheckTransparentPhysicalX = -1;
int gDialogCursorCheckTransparentPhysicalY = -1;
unsigned char gDialogCursorCheckCursorIndex = 0;
unsigned char gDialogCursorCheckCursorRed = 0;
unsigned char gDialogCursorCheckCursorGreen = 0;
unsigned char gDialogCursorCheckCursorBlue = 0;
char gDialogFixtureScript[32] = {};
int gDialogFixtureSpeakerId = -1;
int gDialogFixtureSpeakerTile = -1;
int gDialogFixtureSpeakerElevation = -1;
// --dev-pick-probe: the mouse is put on the scene's critters one by one and
// what the game finds there is logged (devprobe.log); snapshots show the hex
// cursor, then the hover icon over a critter. 0: off, then frames counted.
int gPickProbeStage = 0;
int gPickProbeClick[2] = { -1, -1 }; // a left click the game loop is to take
int gPickProbeStartTile = -1;
int gPickProbeEdgeTarget = -1;
int gPickProbeOutsideX = -1;
int gPickProbeOutsideY = -1;
int gPickProbeOutsideHeroTile = -1;
bool gPickProbeOutsideClick = false;
bool gPickProbeExitPending = false;
int gPickProbeExitWaitFrames = 0;
// --dev-stairs-probe: the nearest stairs to another elevation of this map,
// clicked through the normal use path.
bool gStairsProbe = false;
// Requested destination map for --dev-stairs-probe=<name>; empty for the
// bare flag (same-map elevation change only).
char gStairsProbeDestination[16] = {};
int gStairsProbeRequestedTile = -1;
// A map load can free the selected object before the next 3D frame.
int gStairsProbeObjectId = -1;
int gStairsProbeObjectPid = 0;
MapElevation gStairsProbeSourceElevation = ELEVATION_FIRST;
char gExitProbeDestination[16] = {};
char gExitExpectedMap[16] = {};
int gExitExpectedElevation = -1;
int gExitExpectedTile = -1;
int gExitProbeLoadSerial = -1;
char gExitProbeSource[16] = {};
int gExitProbeSourceTile = -1;
int gExitProbeSourceMap = -1;
int gExitProbeMap = -1;
int gExitProbeTile = -1;
int gExitProbeElevation = -1;
char gToolsCommit[32] = "-";

bool gPanelOpen = false;
bool gPanelSnapshotPending = false;
std::vector<std::string> gMaps; // file names, e.g. "kladwtwn.map"
std::vector<int> gFiltered;     // indices into gMaps
char gFilter[17] = {};
int gSelected = 0;          // index into gFiltered
int gSelectedElevation = 0; // panel choice (the engine's gElevation is the truth)
char gStatus[128] = "dev tools ready";

// Pending elevation correction: after a cross-map transition the engine
// places the dude on the map's entrance elevation; if the requested
// elevation differs (and exists on that map), a follow-up same-map
// transition is issued once the load has settled.
bool gPendingElevation = false;
int gPendingMapId = -1;
int gPendingElevationValue = 0;

// Panel layout (logical framebuffer coordinates).
constexpr int kPanelX = 396;
constexpr int kPanelY = 46;
constexpr int kPanelW = 240;
constexpr int kPanelH = 214;
constexpr int kListRows = 7;

// Panel-relative click zones (computed by draw, reused by handleClick).
struct Rect2 {
    int x, y, w, h;
};
Rect2 gListRect;
Rect2 gElevRect;
Rect2 gPrevRect;
Rect2 gNextRect;
Rect2 gGoRect;
Rect2 gTeleportRect;
Rect2 gSnapRect;
int gListRowHeight = 0; // drawn row height (font 101), reused by clicks
bool gZonesValid = false;

#define DT_TEXT_COLOR COLOR_LIGHT_GREY
#define DT_HIGHLIGHT_COLOR COLOR_WHITE
#define DT_TITLE_COLOR COLOR_YELLOW_2
#define DT_ACTIVE_COLOR COLOR_GREEN
#define DT_ERROR_COLOR COLOR_RED

// --- sha256 (public-domain style compact implementation) --------------------

struct Sha256 {
    unsigned int state[8];
    unsigned char data[64];
    unsigned int datalen;
    unsigned long long totalBits;

    static unsigned int rotr(unsigned int x, int n)
    {
        return (x >> n) | (x << (32 - n));
    }

    void transform(const unsigned char* chunk)
    {
        static const unsigned int k[64] = {
            0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
            0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
            0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
            0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
            0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
            0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
            0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
            0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
        };
        unsigned int m[64];
        for (int i = 0, j = 0; i < 16; i++, j += 4) {
            m[i] = (chunk[j] << 24) | (chunk[j + 1] << 16) | (chunk[j + 2] << 8) | chunk[j + 3];
        }
        for (int i = 16; i < 64; i++) {
            unsigned int s0 = rotr(m[i - 15], 7) ^ rotr(m[i - 15], 18) ^ (m[i - 15] >> 3);
            unsigned int s1 = rotr(m[i - 2], 17) ^ rotr(m[i - 2], 19) ^ (m[i - 2] >> 10);
            m[i] = m[i - 16] + s0 + m[i - 7] + s1;
        }
        unsigned int a = state[0], b = state[1], c = state[2], d = state[3];
        unsigned int e = state[4], f = state[5], g = state[6], h = state[7];
        for (int i = 0; i < 64; i++) {
            unsigned int s1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            unsigned int ch = (e & f) ^ (~e & g);
            unsigned int t1 = h + s1 + ch + k[i] + m[i];
            unsigned int s0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            unsigned int maj = (a & b) ^ (a & c) ^ (b & c);
            unsigned int t2 = s0 + maj;
            h = g;
            g = f;
            f = e;
            e = d + t1;
            d = c;
            c = b;
            b = a;
            a = t1 + t2;
        }
        state[0] += a;
        state[1] += b;
        state[2] += c;
        state[3] += d;
        state[4] += e;
        state[5] += f;
        state[6] += g;
        state[7] += h;
    }

    void init()
    {
        state[0] = 0x6a09e667;
        state[1] = 0xbb67ae85;
        state[2] = 0x3c6ef372;
        state[3] = 0xa54ff53a;
        state[4] = 0x510e527f;
        state[5] = 0x9b05688c;
        state[6] = 0x1f83d9ab;
        state[7] = 0x5be0cd19;
        datalen = 0;
        totalBits = 0;
    }

    void update(const unsigned char* p, size_t n)
    {
        totalBits += static_cast<unsigned long long>(n) * 8;
        for (size_t i = 0; i < n; i++) {
            data[datalen++] = p[i];
            if (datalen == 64) {
                transform(data);
                datalen = 0;
            }
        }
    }

    void final(unsigned char* hash)
    {
        unsigned long long bits = totalBits;
        bool shortPad = datalen < 56;
        data[datalen++] = 0x80;
        while (datalen < (shortPad ? 56 : 64)) {
            data[datalen++] = 0x00;
        }
        if (!shortPad) {
            transform(data);
            memset(data, 0, 56);
        }
        for (int i = 7; i >= 0; i--) {
            data[56 + (7 - i)] = static_cast<unsigned char>((bits >> (i * 8)) & 0xFF);
        }
        transform(data);
        for (int i = 0; i < 4; i++) {
            hash[i] = (state[0] >> (24 - i * 8)) & 0xFF;
            hash[i + 4] = (state[1] >> (24 - i * 8)) & 0xFF;
            hash[i + 8] = (state[2] >> (24 - i * 8)) & 0xFF;
            hash[i + 12] = (state[3] >> (24 - i * 8)) & 0xFF;
            hash[i + 16] = (state[4] >> (24 - i * 8)) & 0xFF;
            hash[i + 20] = (state[5] >> (24 - i * 8)) & 0xFF;
            hash[i + 24] = (state[6] >> (24 - i * 8)) & 0xFF;
            hash[i + 28] = (state[7] >> (24 - i * 8)) & 0xFF;
        }
    }
};

void sha256File(const char* path, char* outHex, size_t outSize)
{
    Sha256 sha;
    sha.init();
    FILE* f = fopen(path, "rb");
    if (f == nullptr) {
        snprintf(outHex, outSize, "<unavailable>");
        return;
    }
    unsigned char buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) {
        sha.update(buf, n);
    }
    fclose(f);
    unsigned char hash[32];
    sha.final(hash);
    for (int i = 0; i < 32; i++) {
        snprintf(outHex + i * 2, outSize - i * 2, "%02x", hash[i]);
    }
}

// --- helpers ----------------------------------------------------------------

const char* stristr(const char* haystack, const char* needle)
{
    size_t needleLen = strlen(needle);
    if (needleLen == 0) {
        return haystack;
    }
    for (const char* p = haystack; *p != '\0'; p++) {
        size_t i = 0;
        while (i < needleLen
            && tolower(static_cast<unsigned char>(p[i])) == tolower(static_cast<unsigned char>(needle[i]))) {
            i++;
        }
        if (i == needleLen) {
            return p;
        }
    }
    return nullptr;
}

void stripMapExtension(const char* name, char* out, size_t size)
{
    size_t len = strlen(name);
    if (len > 4
        && (compat_stricmp(name + len - 4, ".map") == 0
            || compat_stricmp(name + len - 4, ".sav") == 0)) {
        len -= 4;
    }
    if (len >= size) {
        len = size - 1;
    }
    memcpy(out, name, len);
    out[len] = '\0';
}

// `first3dLine` is the capture of the first 3D Full frame. A transition a map
// load cuts short (the world map never shows one) passes nullptr: no frame
// lists, since they would repeat the next transition's.
static void writeTransitionBlock(const char* first3dLine)
{
    if (FILE* log = fopen(devLogPath("devtransitions.log").c_str(), "a")) {
        fprintf(log, "change %s -> %s frames=%d\n", gTransitionMonitorPreviousKey,
            gTransitionMonitorKey, gTransitionArrivalFrameCount);
        if (first3dLine != nullptr) {
            const int first = (gTransitionMonitorHistoryNext - gTransitionMonitorHistoryCount + 16) % 16;
            for (int i = 0; i < gTransitionMonitorHistoryCount; ++i) {
                fprintf(log, "before %s\n", gTransitionMonitorHistory[(first + i) % 16]);
            }
            for (int i = 0; i < gTransitionArrivalFrameCount; ++i) {
                fprintf(log, "%s\n", gTransitionArrivalFrames[i]);
            }
        }
        if (gTransitionFirst2dCaptureDone) {
            fprintf(log, "first-2d-capture result=%s status=%s\n",
                gTransitionFirst2dCapturePassed ? "pass" : "fail", gTransitionFirst2dCaptureStatus);
        }
        fprintf(log, "%s\n", first3dLine != nullptr ? first3dLine : "first-3d-capture result=none superseded=1");
        fclose(log);
    }
}

void observeTransitionFrame(const char* mode)
{
    if (!gTransitionMonitor) return;

    char map[64];
    stripMapExtension(gMapHeader.name, map, sizeof(map));
    std::transform(map, map + strlen(map), map,
        [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    const int serial = mapGetLoadSerial();
    char key[96];
    snprintf(key, sizeof(key), "%s/e%d/gm%u#%d", map, static_cast<int>(gElevation),
        static_cast<unsigned int>(GameMode::getCurrentGameMode()), serial);
    char line[224];
    snprintf(line, sizeof(line), "frame=%d ms=%u mode=%s key=%s state=%d iso=%d view=%s available=%s hero=%d",
        gTransitionMonitorPresentId++, SDL_GetTicks(), mode, key, static_cast<int>(gameGetState()), isoIsDisabled() ? 1 : 0,
        scene::activeView() == scene::View::Full ? "full"
            : scene::activeView() == scene::View::Walls ? "walls"
            : scene::activeView() == scene::View::Floor ? "floor" : "off",
        scene::availability(), gDude != nullptr ? gDude->tile : -1);

    if (!gTransitionMonitorInitialized) {
        gTransitionMonitorInitialized = true;
        snprintf(gTransitionMonitorKey, sizeof(gTransitionMonitorKey), "%s", key);
        gTransitionMonitorSerial = serial;
        if (FILE* log = fopen(devLogPath("devtransitions.log").c_str(), "a")) {
            fprintf(log, "baseline %s\n", line);
            fclose(log);
        }
    } else if (strcmp(gTransitionMonitorKey, key) != 0) {
        // A map load opens a transition once the view and the hero are in
        // place. Any other key change joins the open one: the world map's
        // mode flag outlives the load it starts, and the loaded map's first
        // frame is the one to keep.
        const bool loaded = serial != gTransitionMonitorSerial;
        if (loaded || !gTransitionArrivalCapturePending) {
            if (loaded && gTransitionArrivalCapturePending) writeTransitionBlock(nullptr);
            snprintf(gTransitionMonitorPreviousKey, sizeof(gTransitionMonitorPreviousKey), "%s", gTransitionMonitorKey);
            gTransitionMonitorFrames = 0;
            gTransitionArrivalFrameCount = 0;
            gTransitionFirst2dCaptureDone = false;
            gTransitionFirst2dCapturePassed = false;
            gTransitionArrivalCapturePending = true;
        }
        gTransitionMonitorSerial = serial;
        snprintf(gTransitionMonitorKey, sizeof(gTransitionMonitorKey), "%s", key);
    }

    if (gTransitionMonitorFrames < 120) gTransitionMonitorFrames++;
    if (gTransitionArrivalCapturePending && gTransitionArrivalFrameCount < 200) {
        snprintf(gTransitionArrivalFrames[gTransitionArrivalFrameCount],
            sizeof(gTransitionArrivalFrames[gTransitionArrivalFrameCount]), "%s", line);
        gTransitionArrivalFrameCount++;
    }
    snprintf(gTransitionMonitorHistory[gTransitionMonitorHistoryNext],
        sizeof(gTransitionMonitorHistory[gTransitionMonitorHistoryNext]), "%s", line);
    gTransitionMonitorHistoryNext = (gTransitionMonitorHistoryNext + 1) % 16;
    if (gTransitionMonitorHistoryCount < 16) gTransitionMonitorHistoryCount++;

    if (gTransitionArrivalCapturePending && !gTransitionFirst2dCaptureDone
        && strcmp(mode, "2d") == 0) {
        gTransitionFirst2dCapturePassed = takeSnapshot();
        gTransitionFirst2dCaptureDone = true;
        snprintf(gTransitionFirst2dCaptureStatus, sizeof(gTransitionFirst2dCaptureStatus), "%s", gStatus);
    }

    if (gTransitionArrivalCapturePending && strcmp(mode, "3d") == 0
        && sceneStartupReady() && scene::activeView() == scene::View::Full) {
        const bool captured = takeSnapshot();
        char first3dLine[224];
        snprintf(first3dLine, sizeof(first3dLine), "first-3d-capture result=%s map=%s elevation=%d hero=%d status=%s",
            captured ? "pass" : "fail", map, static_cast<int>(gElevation),
            gDude != nullptr ? gDude->tile : -1, gStatus);
        writeTransitionBlock(first3dLine);
        // Read the frame this present is about to show (sceneLiveFrameReady).
        gTransitionLiveCapturePending = true;
        gTransitionArrivalCapturePending = false;
    }
}

// The map header bit means this elevation has no square data. _square_reset
// fills omitted elevations with Grid fids, so inspecting the tile array alone
// cannot establish whether the elevation exists.
bool elevationPresent(int elevation)
{
    if (elevation < 0 || elevation >= ELEVATION_COUNT) {
        return false;
    }
    static constexpr int kElevationFlags[ELEVATION_COUNT] = {
        MAP_HEADER_ELEVATION_0,
        MAP_HEADER_ELEVATION_1,
        MAP_HEADER_ELEVATION_2,
    };
    return (static_cast<int>(gMapHeader.flags) & kElevationFlags[elevation]) == 0;
}

// Reads only the authoritative map-header flags from an unloaded map. Square
// blocks follow global/local variables and are serialized only for elevations
// whose absence bit is clear; probing them here would need to reproduce the
// full map loader's variable and conditional-block handling.
int probeTargetElevation(const char* base, int elevation)
{
    if (elevation < 0 || elevation >= ELEVATION_COUNT) {
        return -1;
    }

    static constexpr int kElevationFlags[ELEVATION_COUNT] = {
        MAP_HEADER_ELEVATION_0,
        MAP_HEADER_ELEVATION_1,
        MAP_HEADER_ELEVATION_2,
    };

    for (int attempt = 0; attempt < 2; attempt++) {
        char fileName[16];
        snprintf(fileName, sizeof(fileName), "%s.%s", base, attempt == 0 ? "SAV" : "MAP");
        File* stream = fileOpen(mapBuildPath(fileName), "rb");
        if (stream == nullptr) {
            continue;
        }

        int version = 0;
        int dummy = 0;
        int flags = 0;
        bool ok = fileReadInt32(stream, &version) == 0;
        char mapName[17] = {};
        ok = ok && fileReadFixedLengthString(stream, mapName, sizeof(mapName) - 1) == 0;
        for (int i = 0; i < 5 && ok; i++) {
            ok = fileReadInt32(stream, &dummy) == 0; // enteringTile/elevation/rotation, localVariablesCount, scriptIndex
        }
        ok = ok && fileReadInt32(stream, &flags) == 0;

        fileClose(stream);
        if (!ok || (version != 19 && version != 20)) {
            return -1;
        }

        char headerBase[17];
        char expectedBase[17];
        stripMapExtension(mapName, headerBase, sizeof(headerBase));
        stripMapExtension(base, expectedBase, sizeof(expectedBase));
        if (compat_stricmp(headerBase, expectedBase) != 0) {
            return -1;
        }

        return (flags & kElevationFlags[elevation]) == 0 ? 0 : 1;
    }
    return -1;
}

void refreshFiltered()
{
    gFiltered.clear();
    for (size_t i = 0; i < gMaps.size(); i++) {
        if (gFilter[0] != '\0') {
            if (stristr(gMaps[i].c_str(), gFilter) == nullptr) {
                continue;
            }
        }
        gFiltered.push_back(static_cast<int>(i));
    }
    if (gSelected >= static_cast<int>(gFiltered.size())) {
        gSelected = static_cast<int>(gFiltered.size()) - 1;
    }
    if (gSelected < 0) {
        gSelected = 0;
    }
}

void rebuildMapList()
{
    gMaps.clear();
    char** fileList = nullptr;
    int count = fileNameListInit("maps\\*.map", &fileList);
    if (count > 0 && fileList != nullptr) {
        for (int i = 0; i < count; i++) {
            gMaps.push_back(fileList[i]);
        }
    }
    if (count > 0) {
        fileNameListFree(&fileList, count);
    }
    std::sort(gMaps.begin(), gMaps.end());
    refreshFiltered();
}

bool inBlockingGameState()
{
    if (isInCombat()) {
        return true;
    }
    if (_inDialog != 0) {
        return true;
    }
    if (_moviePlaying() != 0) {
        return true;
    }
    return false;
}

Rect2 textButton(int x, int y, int w, int h)
{
    Rect2 r;
    r.x = x;
    r.y = y;
    r.w = w;
    r.h = h;
    return r;
}

bool hitTest(const Rect2& r, int x, int y)
{
    return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
}

const char* uiText(const char* text)
{
    return scene::menuText(text, settings.system.language);
}

void setStatus(const char* text)
{
    snprintf(gStatus, sizeof(gStatus), uiText("%s"), text);
}

bool disableStaticFloorPreview(const char* status)
{
    if (!scene::disable()) return false;
    gStartupFloorPreviewFramesRemaining = 0;
    setStatus(status);
    return true;
}

bool enableStaticPreview(bool withWalls, bool withHero = false)
{
    const scene::View view = withHero ? scene::View::Full : withWalls ? scene::View::Walls : scene::View::Floor;
    std::string message;
    if (!scene::enable(view, &message)) {
        setStatus(message.c_str());
        printf("devtools: static preview failed: %s\n", message.c_str());
        fflush(stdout);
        return false;
    }
    if (withHero) {
        setStatus("wall and hero preview on (Ctrl+F10 to return)");
        printf("devtools: static wall+hero preview started for %s elevation %d\n", gMapHeader.name,
            static_cast<int>(gElevation));
    } else if (withWalls) {
        unsigned int triangles = 0;
        unsigned int pages = 0;
        scene_renderer::staticWallStats(&triangles, &pages);
        setStatus("static wall preview on (Ctrl+F10 to return)");
        printf("devtools: static wall preview started for %s elevation %d (%u triangles, %u pages)\n",
            gMapHeader.name, static_cast<int>(gElevation), triangles, pages);
    } else {
        setStatus("static floor preview on (Ctrl+F10 to return)");
        printf("devtools: static floor preview started for %s elevation %d\n", gMapHeader.name,
            static_cast<int>(gElevation));
    }
    fflush(stdout);
    if (gSnapshotOncePending && !withHero) {
        gSnapshotOncePending = false;
        const bool captured = takeSnapshot();
        printf("devtools: one-shot preview snapshot %s: %s\n",
            captured ? "saved" : "failed", gStatus);
        fflush(stdout);
    }
    return true;
}

bool setSceneSettingEnabled(bool enabled)
{
    for (const SettingDescriptor& descriptor : settingsGetDescriptors()) {
        if (descriptor.section == "3d" && descriptor.key == "enabled") {
            std::string error;
            if (!settingsSetValue(descriptor, SettingValue(enabled), &error)) {
                setStatus(error.c_str());
                return false;
            }
            return true;
        }
    }
    setStatus("3D setting is unavailable");
    return false;
}


// Applies a same-map elevation change: the engine skips dude placement when
// the transition tile is -1, so the map's entering tile is passed explicitly.
static bool applyElevationChange(int elevation)
{
    if (elevation < 0 || elevation >= ELEVATION_COUNT) {
        snprintf(gStatus, sizeof(gStatus), uiText("no such elevation: %d"), elevation);
        return false;
    }
    if (!elevationPresent(elevation)) {
        snprintf(gStatus, sizeof(gStatus), uiText("elevation %d absent on this map"), elevation);
        return false;
    }

    // The walk check (183 step 4): the hero must be able to walk from the
    // landing - a path to the map's entrance, or to a few hexes around it
    // when the entrance itself stands blocked. The check reads the very
    // elevation the candidate stands on, so a candidate is tried by standing
    // the hero there; a candidate that fails is just stepped over.
    const int entrance = gMapHeader.enteringTile;
    const bool entranceHere = entrance > 0
        && gMapHeader.enteringElevation == static_cast<MapElevation>(elevation);
    auto walksFrom = [entranceHere, entrance, elevation](int tile) {
        if (entranceHere) {
            if (_make_path(gDude, tile, entrance, nullptr, 0) > 0) return true;
            for (int rotation = 0; rotation < 6; rotation++) {
                const int neighbor = tileGetTileInDirection(entrance, static_cast<Rotation>(rotation), 1);
                if (neighbor > 0 && _make_path(gDude, tile, neighbor, nullptr, 0) > 0) return true;
            }
            return false;
        }
        // No entrance on this floor: the hero must still be able to step out
        // - a path to a free neighbor says the hex is not a rock pocket.
        for (int rotation = 0; rotation < 6; rotation++) {
            const int neighbor = tileGetTileInDirection(tile, static_cast<Rotation>(rotation), 1);
            if (neighbor > 0 && elevationTileFree(neighbor, elevation)
                && _make_path(gDude, tile, neighbor, nullptr, 0) > 0) {
                return true;
            }
        }
        return false;
    };

    // Direct placement, not the engine's map transition: mapHandleTransition
    // refuses tile-based placement on a vanilla blacklist of maps (the Modoc
    // bed and breakfast, the Squat A), which is exactly where the small
    // floors live, so a same-map transition would never move the dude there.
    auto standOn = [elevation](int tile) {
        objectSetLocation(gDude, tile, static_cast<MapElevation>(elevation), nullptr);
        mapSetElevation(static_cast<MapElevation>(elevation));
    };

    // Bounded: one search pass over rings up to distance 4, every candidate
    // standing for its own walk check. A map entrance is a fallback when it
    // passes the same candidate checks.
    int walked = -1;
    int tried = 0;
    const int centerCol = gDude->tile % HEX_GRID_WIDTH;
    const int centerRow = gDude->tile / HEX_GRID_WIDTH;
    for (int distance = 0; distance <= 4 && walked == -1; distance++) {
        for (int rowOffset = -distance; rowOffset <= distance && walked == -1; rowOffset++) {
            const int row = centerRow + rowOffset;
            if (row < 0 || row >= HEX_GRID_HEIGHT) {
                continue;
            }
            for (int colOffset = -distance; colOffset <= distance; colOffset++) {
                const int col = centerCol + colOffset;
                if (col < 0 || col >= HEX_GRID_WIDTH) {
                    continue;
                }
                const int candidate = row * HEX_GRID_WIDTH + col;
                if (tileDistanceBetween(gDude->tile, candidate) != distance
                    || !elevationTileFree(candidate, elevation)) {
                    continue;
                }
                standOn(candidate);
                tried++;
                if (walksFrom(candidate)) {
                    walked = candidate;
                    break;
                }
            }
        }
    }
    if (walked == -1 && entranceHere && elevationTileFree(entrance, elevation)) {
        standOn(entrance);
        tried++;
        if (walksFrom(entrance)) walked = entrance;
    }
    if (walked == -1) {
        // Small upstairs floors (denbus2's second storey) stand nowhere near
        // the dude or the entrance: take the nearest free tile of the whole
        // elevation, deterministic first-found minimum, still under the walk
        // check.
        int bestDistance = -1;
        int bestTile = -1;
        for (int tile = 0; tile < HEX_GRID_WIDTH * HEX_GRID_HEIGHT; tile++) {
            if (!elevationTileFree(tile, elevation)) {
                continue;
            }
            const int distance = tileDistanceBetween(gDude->tile, tile);
            if (bestDistance == -1 || distance < bestDistance) {
                bestDistance = distance;
                bestTile = tile;
            }
        }
        if (bestTile != -1) {
            standOn(bestTile);
            tried++;
            if (walksFrom(bestTile)) walked = bestTile;
            else if (!entranceHere) walked = bestTile; // no entrance to walk to: the free check is the whole contract
        }
    }
    if (walked == -1) {
        // The hero stands where the last candidate left them: snap back to a
        // standable tile so the old contract (a free tile) still holds, then
        // refuse.
        int fallback = findFreeTileOnElevation(gDude->tile, elevation, 4);
        if (fallback == -1) fallback = findFreeTileOnElevation(gMapHeader.enteringTile, elevation, 4);
        if (fallback != -1) standOn(fallback);
        snprintf(gStatus, sizeof(gStatus), uiText("no walkable tile on elevation %d (%d tried)"), elevation, tried);
        return false;
    }

    tileSetCenter(gDude->tile, TILE_SET_CENTER_REFRESH_WINDOW);
    {
        const int path = entranceHere ? _make_path(gDude, walked, entrance, nullptr, 0) : 0;
        printf("devtools: elevation %d lands on %d, %d candidates tried, path to entrance %s\n",
            elevation, walked, tried, entranceHere && path > 0 ? "yes" : entranceHere ? "around" : "no entrance");
        fflush(stdout);
    }
    return true;
}

} // namespace

// One candidate check shared by the search and fallback. A Grid floor is the
// engine's blank floor frame; this only rejects blank cells and known blockers,
// and does not claim to prove path connectivity from the current tile.
static bool elevationTileFree(int tile, int elevation, Object* climber)
{
    if (tile <= 0 || !hexGridTileIsValid(tile) || !elevationIsValid(elevation)) {
        return false;
    }

    const int squareIndex = squareTileFromTile(tile);
    if (!squareGridTileIsValid(squareIndex)) {
        return false;
    }
    const FloorTileFrmId floorTileFrmId(_square[elevation]->tileFid[squareIndex]);
    if (floorTileFrmId.frameId<TileFrameId>() == TileFrameId::Grid) {
        return false;
    }
    if (_obj_blocking_at(climber, tile, static_cast<MapElevation>(elevation)) != nullptr) {
        return false;
    }
    if (climber == nullptr && _obj_scroll_blocking_at(tile, static_cast<MapElevation>(elevation)) == 0) {
        return false;
    }
    return true;
}

bool elevationTileFree(int tile, int elevation)
{
    return elevationTileFree(tile, elevation, nullptr);
}

// The free pick with the walk-out check: every candidate must be able to
// step to a free, path-reachable neighbor, so a rock pocket never wins.
int findWalkableTileOnElevation(int center, int elevation, int maxDistance)
{
    if (!hexGridTileIsValid(center) || !elevationIsValid(elevation) || maxDistance < 0) {
        return -1;
    }
    const int centerCol = center % HEX_GRID_WIDTH;
    const int centerRow = center / HEX_GRID_WIDTH;
    for (int distance = 0; distance <= maxDistance; distance++) {
        for (int rowOffset = -distance; rowOffset <= distance; rowOffset++) {
            const int row = centerRow + rowOffset;
            if (row < 0 || row >= HEX_GRID_HEIGHT) {
                continue;
            }
            for (int colOffset = -distance; colOffset <= distance; colOffset++) {
                const int col = centerCol + colOffset;
                if (col < 0 || col >= HEX_GRID_WIDTH) {
                    continue;
                }
                const int candidate = row * HEX_GRID_WIDTH + col;
                if (tileDistanceBetween(center, candidate) != distance
                    || !elevationTileFree(candidate, elevation)) {
                    continue;
                }
                for (int rotation = 0; rotation < 6; rotation++) {
                    const int neighbor = tileGetTileInDirection(candidate, static_cast<Rotation>(rotation), 1);
                    if (neighbor > 0 && elevationTileFree(neighbor, elevation)
                        && _make_path(gDude, candidate, neighbor, nullptr, 0) > 0) {
                        return candidate;
                    }
                }
            }
        }
    }
    return -1;
}

// Checks complete hex-distance rings, bounded to a small square around center.
// Filtering with the engine distance helper gives each interior ring 6*d
// unique cells; at map edges, invalid coordinates are clipped.
int findFreeTileOnElevation(int center, int elevation, int maxDistance)
{
    if (!hexGridTileIsValid(center) || !elevationIsValid(elevation) || maxDistance < 0) {
        return -1;
    }

    const int centerCol = center % HEX_GRID_WIDTH;
    const int centerRow = center / HEX_GRID_WIDTH;
    for (int distance = 0; distance <= maxDistance; distance++) {
        for (int rowOffset = -distance; rowOffset <= distance; rowOffset++) {
            const int row = centerRow + rowOffset;
            if (row < 0 || row >= HEX_GRID_HEIGHT) {
                continue;
            }
            for (int colOffset = -distance; colOffset <= distance; colOffset++) {
                const int col = centerCol + colOffset;
                if (col < 0 || col >= HEX_GRID_WIDTH) {
                    continue;
                }
                const int candidate = row * HEX_GRID_WIDTH + col;
                if (tileDistanceBetween(center, candidate) == distance
                    && elevationTileFree(candidate, elevation)) {
                    return candidate;
                }
            }
        }
    }
    return -1;
}

// --- public API -------------------------------------------------------------

bool parseOption(const char* arg)
{
    if (strcmp(arg, "--dev-tools") == 0) {
        gEnabled = true;
        return true;
    }
    if (strcmp(arg, "--dev-frame-log") == 0) {
        // 127: the automated frame-time baselines turn the log on from the
        // command line, no config edit needed.
        settings.scene3d.frame_log = true;
        return true;
    }
    if (gEnabled && parseScriptedInputOption(arg)) {
        // A scene script is pumped from the main loop itself; only the
        // options-panel script opens the options screen.
        if (!scriptedInputSceneMode()) gPreferencesSnapshotPending = true;
        return true;
    }
    if (strcmp(arg, "--dev-panel-snapshot") == 0) {
        gPanelSnapshotPending = gEnabled;
        return true;
    }
    if (parsePreferencesProbeOption(arg)) {
        if (!gEnabled) {
            printf("PREFERENCES_PROBE FAIL: --dev-tools must precede the probe option\n");
            fflush(stdout);
            return true;
        }
        gPreferencesSnapshotPending = true;
        return true;
    }
    if (strcmp(arg, "--dev-floor-preview") == 0) {
        gStartupFloorPreviewRequested = true;
        return true;
    }
    if (strcmp(arg, "--dev-wall-preview") == 0) {
        gStartupWallPreviewRequested = true;
        return true;
    }
    if (strcmp(arg, "--dev-hero-preview") == 0) {
        gStartupHeroPreviewRequested = true;
        return true;
    }
    if (strcmp(arg, "--dev-walk-preview") == 0) {
        gStartupWalkPreviewRequested = true;
        gStartupHeroPreviewRequested = true;
        return true;
    }
    const char* returnAfterPrefix = "--dev-floor-preview-return-after=";
    if (strncmp(arg, returnAfterPrefix, strlen(returnAfterPrefix)) == 0) {
        char* end = nullptr;
        const long frames = strtol(arg + strlen(returnAfterPrefix), &end, 10);
        if (end != arg + strlen(returnAfterPrefix) && *end == '\0' && frames >= 1 && frames <= 10000) {
            gStartupFloorPreviewReturnAfter = static_cast<int>(frames);
        } else {
            gStartupFloorPreviewReturnAfter = 0;
            fprintf(stderr, "devtools: invalid --dev-floor-preview-return-after value (expected 1..10000)\n");
            fflush(stderr);
        }
        return true;
    }
    if (strncmp(arg, "--dev-menu-snapshot", 19) == 0) {
        gMenuSnapshot = true;
        gMenuWithoutWideArt = strcmp(arg + 19, "=plain") == 0;
        return true;
    }
    if (strcmp(arg, "--dev-snapshot-once") == 0
        || strcmp(arg, "--dev-live-snapshot-once") == 0) {
        gSnapshotOncePending = true;
        return true;
    }
    if (strcmp(arg, "--dev-combat") == 0) {
        gCombatFixtureRequested = true;
        printf("COMBAT_FIXTURE OPTION enabled=1\n");
        fflush(stdout);
        return true;
    }
    const char* combatTargetPrefix = "--dev-combat-target=";
    if (strncmp(arg, combatTargetPrefix, strlen(combatTargetPrefix)) == 0) {
        char* end = nullptr;
        const long tile = strtol(arg + strlen(combatTargetPrefix), &end, 10);
        if (end != arg + strlen(combatTargetPrefix) && *end == '\0' && tile >= 0 && tile < 40000) {
            gCombatFixtureTargetTile = static_cast<int>(tile);
        } else {
            fprintf(stderr, "devtools: invalid --dev-combat-target value (expected 0..39999)\n");
            fflush(stderr);
        }
        return true;
    }
    if (strcmp(arg, "--dev-live-snapshot-once") == 0) {
        gLiveSnapshotOncePending = true;
        gLiveSnapshotNotBefore = SDL_GetTicks() + 750;
        return true;
    }
    if (strcmp(arg, "--dev-save-preview-fixture") == 0) {
        gSavePreviewFixtureRequested = true;
        return true;
    }
    if (strcmp(arg, "--dev-existing-save-preview-fixture") == 0) {
        gExistingSavePreviewFixtureRequested = true;
        return true;
    }
    const char* scrollStepPrefix = "--dev-scroll-step=";
    if (strncmp(arg, scrollStepPrefix, strlen(scrollStepPrefix)) == 0) {
        const char* step = arg + strlen(scrollStepPrefix);
        if (strcmp(step, "left") == 0) gScrollProbeKey = KEY_ARROW_LEFT;
        else if (strcmp(step, "right") == 0) gScrollProbeKey = KEY_ARROW_RIGHT;
        else if (strcmp(step, "up") == 0) gScrollProbeKey = KEY_ARROW_UP;
        else if (strcmp(step, "down") == 0) gScrollProbeKey = KEY_ARROW_DOWN;
        else {
            fprintf(stderr, "devtools: invalid --dev-scroll-step (expected left, right, up, or down)\n");
            fflush(stderr);
            return true;
        }
        return true;
    }
    const char* scrollEdgePrefix = "--dev-scroll-edge=";
    if (strncmp(arg, scrollEdgePrefix, strlen(scrollEdgePrefix)) == 0) {
        const char* edge = arg + strlen(scrollEdgePrefix);
        if (strcmp(edge, "left") == 0) gScrollEdgeDirection = 0;
        else if (strcmp(edge, "right") == 0) gScrollEdgeDirection = 1;
        else if (strcmp(edge, "up") == 0) gScrollEdgeDirection = 2;
        else if (strcmp(edge, "down") == 0) gScrollEdgeDirection = 3;
        else {
            fprintf(stderr, "devtools: invalid --dev-scroll-edge (expected left, right, up, or down)\n");
            fflush(stderr);
            return true;
        }
        return true;
    }
    if (strcmp(arg, "--dev-follow-hero") == 0) {
        gFollowHeroProbe = true;
        return true;
    }
    if (strcmp(arg, "--dev-walk-probe") == 0) {
        gWalkProbe = true;
        return true;
    }
    if (strcmp(arg, "--dev-skip-script-blocking") == 0) {
        gSkipScriptBlocking = true;
        return true;
    }
    if (strcmp(arg, "--dev-watchdog") == 0) {
        gWatchdogEnabled = true;
        return true;
    }
    if (strcmp(arg, "--dev-clock-ladder") == 0) {
        gClockLadder = true;
        return true;
    }
    if (strcmp(arg, "--dev-dialog-fixture") == 0) {
        gDialogFixtureRequested = true;
        return true;
    }
    if (strcmp(arg, "--dev-dialog-synthetic") == 0) {
        gDialogFixtureSynthetic = true;
        return true;
    }
    if (strcmp(arg, "--dev-dialog-page-inspect") == 0) {
        gDialogPageInspectRequested = true;
        return true;
    }
    if (strcmp(arg, "--dev-dialog-cursor-check") == 0) {
        gDialogCursorCheckRequested = true;
        return true;
    }
    if (strcmp(arg, "--dev-dialog-layout-check") == 0) {
        gDialogLayoutCheckRequested = true;
        return true;
    }
    if (parseUiFixtureOption(arg)) return true;
    if (parseUiFixtureFont101PreviewOption(arg)) return true;
    if (parseUiFixtureFont101WeightOption(arg)) return true;
    if (strcmp(arg, "--dev-preferences-snapshot") == 0) {
        gPreferencesSnapshotPending = true;
        return true;
    }
    constexpr char preferencesDropdownPrefix[] = "--dev-preferences-dropdown=";
    if (strncmp(arg, preferencesDropdownPrefix, sizeof(preferencesDropdownPrefix) - 1) == 0) {
        const char* value = arg + sizeof(preferencesDropdownPrefix) - 1;
        if (strcmp(value, "resolution") == 0 || strcmp(value, "mode") == 0) {
            gPreferencesSnapshotDropdown = value;
        } else {
            fprintf(stderr, "devtools: invalid preferences dropdown (expected resolution or mode)\n");
        }
        return true;
    }
    const char* sharpTextPrefix = "--dev-sharp-text=";
    if (strncmp(arg, sharpTextPrefix, strlen(sharpTextPrefix)) == 0) {
        const char* value = arg + strlen(sharpTextPrefix);
        if (strcmp(value, "0") == 0 || strcmp(value, "1") == 0) {
            settings.scene3d.sharp_text = value[0] == '1';
        } else {
            fprintf(stderr, "devtools: invalid --dev-sharp-text value (expected 0 or 1)\n");
            fflush(stderr);
        }
        return true;
    }
    if (strcmp(arg, "--dev-preferences-bottom") == 0) {
        gPreferencesSnapshotBottom = true;
        return true;
    }
    if (strcmp(arg, "--dev-still-snapshot") == 0) {
        gStillSnapshot = true;
        return true;
    }
    // --dev-glow: keep the glow on in a background run (a snapshot of the
    // glowing view); off is the default there, so captures stay byte-stable.
    if (strcmp(arg, "--dev-glow") == 0) {
        gBackgroundGlow = true;
        debugPrint("DEVTOOLS: the glow stays on in this background run\n");
        return true;
    }
    const char* glowStrengthPrefix = "--dev-glow-strength=";
    if (strncmp(arg, glowStrengthPrefix, strlen(glowStrengthPrefix)) == 0) {
        const double strength = strtod(arg + strlen(glowStrengthPrefix), nullptr);
        if (std::isfinite(strength)) {
            gDevGlowStrength = std::clamp(strength, 0.0, 8.0);
            gBackgroundGlow = true;
        }
        return true;
    }
    if (strcmp(arg, "--dev-cycle-palette") == 0) {
        gDevCyclePalette = true;
        return true;
    }
    if (strcmp(arg, "--dev-cycle-zero") == 0) {
        gDevCycleZero = true;
        return true;
    }
    if (strcmp(arg, "--dev-glow-ladder") == 0) {
        gGlowLadderStep = 0;
        gBackgroundGlow = false;
        return true;
    }
    if (strcmp(arg, "--dev-glow-pair") == 0) {
        gGlowLevels = { Scene3dSettings {}.glow_strength };
        gGlowLadderStep = 0;
        gBackgroundGlow = false;
        return true;
    }
    const char* glowLevelsPrefix = "--dev-glow-levels=";
    if (strncmp(arg, glowLevelsPrefix, strlen(glowLevelsPrefix)) == 0) {
        std::vector<double> levels;
        const char* cursor = arg + strlen(glowLevelsPrefix);
        bool valid = *cursor != '\0';
        while (valid && *cursor != '\0') {
            char* end = nullptr;
            const double level = strtod(cursor, &end);
            if (end == cursor || !std::isfinite(level) || level < 0.0 || level > 8.0
                || (*end != '\0' && *end != ',') || levels.size() >= 8) { valid = false; break; }
            levels.push_back(level);
            if (*end == ',') { cursor = end + 1; if (*cursor == '\0') valid = false; }
            else cursor = end;
        }
        if (valid && !levels.empty()) {
            gGlowLevels = std::move(levels);
            gGlowLadderStep = 0;
            gBackgroundGlow = false;
        } else fprintf(stderr, "devtools: invalid glow levels (expected 1..8 numbers in 0..8)\n");
        return true;
    }
    if (strcmp(arg, "--dev-no-effect-emission") == 0) {
        scene::gEffectEmissionEnabled = false;
        return true;
    }
    const char* muzzlePrefix = "--dev-muzzle=";
    if (strncmp(arg,muzzlePrefix,strlen(muzzlePrefix))==0) { configureMuzzleFixture(static_cast<int>(strtol(arg+strlen(muzzlePrefix),nullptr,10)),-1,-1); return true; }
    const char* muzzleAnimPrefix = "--dev-muzzle-animation=";
    if (strncmp(arg,muzzleAnimPrefix,strlen(muzzleAnimPrefix))==0) { configureMuzzleFixture(-1,static_cast<int>(strtol(arg+strlen(muzzleAnimPrefix),nullptr,10)),-1); return true; }
    const char* muzzleRotPrefix = "--dev-muzzle-rotation=";
    if (strncmp(arg,muzzleRotPrefix,strlen(muzzleRotPrefix))==0) { configureMuzzleFixture(-1,-1,static_cast<int>(strtol(arg+strlen(muzzleRotPrefix),nullptr,10))); return true; }
    const char* effectPrefix = "--dev-effect=";
    if (strcmp(arg, "--dev-effect-light-check") == 0) {
        requestWeaponEffectLightCheck();
        return true;
    }
    if (strncmp(arg, effectPrefix, strlen(effectPrefix)) == 0) {
        return configureWeaponEffectFixture(arg + strlen(effectPrefix));
    }
    const char* effectFramePrefix = "--dev-effect-frame=";
    if (strncmp(arg, effectFramePrefix, strlen(effectFramePrefix)) == 0) {
        setWeaponEffectFrame(static_cast<int>(strtol(arg + strlen(effectFramePrefix), nullptr, 10)));
        return true;
    }
    // --dev-shadows: keep the sun shadows on in a background run (a snapshot
    // of the shadowed view); off is the default there, so captures stay
    // byte-stable.
    // --dev-open-doors: every door on the map is shown at its last frame, so a
    // snapshot sees open doors (072).
    if (strcmp(arg, "--dev-open-doors") == 0) {
        gDevOpenDoors = true;
        return true;
    }
    // --dev-no-sprite-sides: a turned camera sees the game's side of every
    // sprite, as before 087.
    if (strcmp(arg, "--dev-no-sprite-sides") == 0) {
        gDevNoSpriteSides = true;
        return true;
    }
    if (strcmp(arg, "--dev-shadows") == 0) {
        gBackgroundShadows = true;
        debugPrint("DEVTOOLS: sun and cloud shadows stay on in this background run\n");
        return true;
    }
    if (strcmp(arg, "--dev-sun-shadows") == 0) {
        gBackgroundSunShadows = true;
        debugPrint("DEVTOOLS: sun shadows stay on without cloud shadows in this background run\n");
        return true;
    }
    if (strcmp(arg, "--dev-cloud-shadows") == 0) {
        gBackgroundCloudShadows = true;
        debugPrint("DEVTOOLS: cloud shadows stay on in this background run\n");
        return true;
    }
    const char* cloudPhasePrefix = "--dev-cloud-phase=";
    if (strncmp(arg, cloudPhasePrefix, strlen(cloudPhasePrefix)) == 0) {
        gBackgroundCloudShadows = true;
        gDevCloudPhase = strtod(arg + strlen(cloudPhasePrefix), nullptr);
        debugPrint("DEVTOOLS: cloud phase is fixed independently of game time\n");
        return true;
    }
    if (strcmp(arg, "--dev-shadow-debug") == 0) {
        gShadowDebug = 1;
        gBackgroundShadows = true;
        debugPrint("DEVTOOLS: the raw shadow factor renders in this run");
        return true;
    }
    const char* shadowDebugPrefix = "--dev-shadow-debug=";
    if (strncmp(arg, shadowDebugPrefix, strlen(shadowDebugPrefix)) == 0) {
        gShadowDebug = atoi(arg + strlen(shadowDebugPrefix));
        gBackgroundShadows = true;
        debugPrint("DEVTOOLS: shadow debug view renders in this run");
        return true;
    }
    if (strcmp(arg, "--dev-fly") == 0) {
        gDevFly = true;
        return true;
    }
    const char* flyTurnPrefix = "--dev-fly-turn=";
    if (strncmp(arg, flyTurnPrefix, strlen(flyTurnPrefix)) == 0) {
        gDevFly = true;
        gDevFlyTurn = strtod(arg + strlen(flyTurnPrefix), nullptr);
        return true;
    }
    const char* flyLiftPrefix = "--dev-fly-lift=";
    if (strncmp(arg, flyLiftPrefix, strlen(flyLiftPrefix)) == 0) {
        gDevFly = true;
        const double lift = strtod(arg + strlen(flyLiftPrefix), nullptr);
        gDevFlyLift = std::isfinite(lift) ? std::clamp(lift, -20.0, 20.0) : 0.0;
        return true;
    }
    const char* cameraTurnPrefix = "--dev-camera-turn=";
    if (strncmp(arg, cameraTurnPrefix, strlen(cameraTurnPrefix)) == 0) {
        gDevCameraTurn = (static_cast<int>(strtol(arg + strlen(cameraTurnPrefix), nullptr, 10)) % 4) * 90.0;
        return true;
    }
    const char* cameraDegreesPrefix = "--dev-camera-degrees=";
    if (strncmp(arg, cameraDegreesPrefix, strlen(cameraDegreesPrefix)) == 0) {
        const double degrees = strtod(arg + strlen(cameraDegreesPrefix), nullptr);
        gDevCameraTurn = std::isfinite(degrees) ? std::remainder(degrees, 360.0) : 0.0;
        return true;
    }
    const char* flyDistancePrefix = "--dev-fly-distance=";
    if (strncmp(arg, flyDistancePrefix, strlen(flyDistancePrefix)) == 0) {
        gDevFly = true;
        gDevFlyDistance = std::clamp(strtod(arg + strlen(flyDistancePrefix), nullptr), 1.0, 200.0);
        return true;
    }
    const char* flyPitchPrefix = "--dev-fly-pitch=";
    if (strncmp(arg, flyPitchPrefix, strlen(flyPitchPrefix)) == 0) {
        gDevFly = true;
        gDevFlyPitch = std::clamp(strtod(arg + strlen(flyPitchPrefix), nullptr), 1.0, 85.0);
        return true;
    }
    const char* ambientPrefix = "--dev-ambient=";
    if (strncmp(arg, ambientPrefix, strlen(ambientPrefix)) == 0) {
        gDevAmbient = static_cast<int>(std::clamp(strtol(arg + strlen(ambientPrefix), nullptr, 10), 0L, 65536L));
        return true;
    }
    const char* hourPrefix = "--dev-hour=";
    if (strncmp(arg, hourPrefix, strlen(hourPrefix)) == 0) {
        // Game hours; a fraction is allowed. Set on the map, once.
        gDevHour = std::clamp(strtod(arg + strlen(hourPrefix), nullptr), 0.0, 24.0);
        gDevHourSet = false;
        return true;
    }
    const char* zoomPrefix = "--dev-zoom=";
    if (strncmp(arg, zoomPrefix, strlen(zoomPrefix)) == 0) {
        gDevZoom = std::clamp(strtod(arg + strlen(zoomPrefix), nullptr), 0.25, 4.0);
        return true;
    }
    if (strcmp(arg, "--dev-camera-turn-keys") == 0) {
        gDevCameraTurnKeys = true;
        return true;
    }
    const char* heroPrefix = "--dev-hero-tile=";
    if (strncmp(arg, heroPrefix, strlen(heroPrefix)) == 0) {
        const long tile = strtol(arg + strlen(heroPrefix), nullptr, 10);
        if (tile >= 0 && tile < HEX_GRID_SIZE) gHeroTile = static_cast<int>(tile);
        return true;
    }
    const char* viewPrefix = "--dev-view-tile=";
    if (strncmp(arg, viewPrefix, strlen(viewPrefix)) == 0) {
        const char* value = arg + strlen(viewPrefix);
        char* end = nullptr;
        const long tile = strtol(value, &end, 10);
        if (end != value && *end == '\0' && tile >= 0 && tile < HEX_GRID_SIZE) {
            gViewTile = static_cast<int>(tile);
        } else {
            fprintf(stderr, "devtools: invalid --dev-view-tile (expected 0..39999)\n");
        }
        return true;
    }
    const char* runPrefix = "--dev-snapshot-run=";
    if (strncmp(arg, runPrefix, strlen(runPrefix)) == 0) {
        const char* value = arg + strlen(runPrefix);
        if (strlen(value) == 32 && std::all_of(value, value + 32,
                [](unsigned char ch) { return std::isxdigit(ch) != 0; })) {
            snprintf(gSnapshotRun, sizeof(gSnapshotRun), "%s", value);
        }
        return true;
    }
    // --dev-solo=TILE,R: only the things within R hexes of TILE are drawn (no
    // walls, no roofs), to look at one thing from every side.
    const char* soloPrefix = "--dev-solo=";
    if (strncmp(arg, soloPrefix, strlen(soloPrefix)) == 0) {
        int tile = -1;
        int radius = -1;
        if (sscanf(arg + strlen(soloPrefix), "%d,%d", &tile, &radius) == 2 && tile >= 0 && tile < HEX_GRID_SIZE
            && radius >= 0) {
            scene_renderer::setStaticSolo(tile, radius);
        } else {
            fprintf(stderr, "devtools: invalid --dev-solo (expected TILE,R)\n");
        }
        return true;
    }
    if (strcmp(arg, "--dev-parallel") == 0) {
        scene_renderer::setStaticViewDistance(9000.0);
        return true;
    }
    if (strcmp(arg, "--dev-classic") == 0) {
        gClassic = true;
        return true;
    }
    if (strcmp(arg, "--dev-pick-probe") == 0) {
        gPickProbeStage = 1;
        return true;
    }
    if (strcmp(arg, "--dev-stairs-probe") == 0) {
        gStairsProbe = true;
        gPickProbeStage = 500;
        return true;
    }
    if (strncmp(arg, "--dev-stairs-probe=", 19) == 0) {
        // With a destination map name the probe also takes cross-map stairs
        // and ladders that land on that map (e.g. the KLAMALL -> KLARATCV
        // ladders); the bare flag keeps the same-map elevation change only.
        gStairsProbe = true;
        strncpy(gStairsProbeDestination, arg + 19, sizeof(gStairsProbeDestination) - 1);
        gStairsProbeDestination[sizeof(gStairsProbeDestination) - 1] = '\0';
        gPickProbeStage = 500;
        return true;
    }
    if (strncmp(arg, "--dev-stairs-tile=", 18) == 0) {
        int tile;
        char trailing;
        if (sscanf(arg + 18, "%d%c", &tile, &trailing) == 1 && tile >= 0 && tile < HEX_GRID_SIZE) {
            gStairsProbeRequestedTile = tile;
        } else {
            gStairsProbeRequestedTile = HEX_GRID_SIZE;
            fprintf(stderr, "devtools: invalid stairs source tile '%s'\n", arg + 18);
        }
        return true;
    }
    const char* exitExpectedPrefix = "--dev-exit-expected=";
    if (strncmp(arg, exitExpectedPrefix, strlen(exitExpectedPrefix)) == 0) {
        char map[16], trailing;
        int elevation, tile;
        if (sscanf(arg + strlen(exitExpectedPrefix), "%15[A-Za-z0-9_]:%1d:%5d%c",
                map, &elevation, &tile, &trailing) == 3
            && elevation >= 0 && elevation < ELEVATION_COUNT && hexGridTileIsValid(tile)) {
            snprintf(gExitExpectedMap, sizeof(gExitExpectedMap), "%s", map);
            gExitExpectedElevation = elevation;
            gExitExpectedTile = tile;
        } else {
            fprintf(stderr, "devtools: invalid --dev-exit-expected (use map:elevation:tile)\n");
        }
        return true;
    }
    const char* exitProbePrefix = "--dev-exit-probe=";
    if (strncmp(arg, exitProbePrefix, strlen(exitProbePrefix)) == 0) {
        const char* value = arg + strlen(exitProbePrefix);
        if (value[0] != '\0' && strlen(value) < sizeof(gExitProbeDestination)) {
            snprintf(gExitProbeDestination, sizeof(gExitProbeDestination), "%s", value);
            gPickProbeStage = 500;
        } else {
            fprintf(stderr, "devtools: invalid --dev-exit-probe destination\n");
        }
        return true;
    }
    if (strcmp(arg, "--dev-transition-watch") == 0) {
        gTransitionMonitor = true;
        return true;
    }
    const char* tourPrefix = "--dev-map-tour=";
    if (strncmp(arg, tourPrefix, strlen(tourPrefix)) == 0) {
        // map:elevation[:view hex[:solo hexes:turn degrees:distance]],...
        std::string list = arg + strlen(tourPrefix);
        size_t start = 0;
        while (start <= list.size()) {
            const size_t comma = std::min(list.find(',', start), list.size());
            const std::string entry = list.substr(start, comma - start);
            const size_t colon = entry.find(':');
            const int elevation = colon == std::string::npos ? 0 : atoi(entry.c_str() + colon + 1);
            const size_t second = colon == std::string::npos ? std::string::npos : entry.find(':', colon + 1);
            const int viewTile = second == std::string::npos ? -1 : atoi(entry.c_str() + second + 1);
            if (!entry.empty()) {
                TourStop stop = { entry.substr(0, colon), std::clamp(elevation, 0, static_cast<int>(ELEVATION_COUNT) - 1),
                    viewTile >= 0 && viewTile < HEX_GRID_SIZE ? viewTile : -1 };
                const size_t third = second == std::string::npos ? std::string::npos : entry.find(':', second + 1);
                if (third != std::string::npos) {
                    int solo = -1;
                    double turn = 0.0;
                    double distance = -1.0;
                    if (sscanf(entry.c_str() + third + 1, "%d:%lf:%lf", &solo, &turn, &distance) == 3) {
                        stop.solo = solo;
                        stop.turn = turn;
                        stop.distance = distance;
                    }
                }
                gTour.push_back(stop);
            }
            start = comma + 1;
        }
        gTourStep = 0;
        return true;
    }
    if (strncmp(arg, "--dev-map=", 10) == 0) {
        stripMapExtension(arg + 10, gStartupMap, sizeof(gStartupMap));
        return true;
    }
    if (strncmp(arg, "--dev-elevation=", 16) == 0) {
        gStartupElevation = atoi(arg + 16);
        if (gStartupElevation < 0) {
            gStartupElevation = 0;
        }
        if (gStartupElevation > ELEVATION_COUNT - 1) {
            gStartupElevation = ELEVATION_COUNT - 1;
        }
        return true;
    }
    if (strncmp(arg, "--dev-tools-commit=", 19) == 0) {
        snprintf(gToolsCommit, sizeof(gToolsCommit), "%s", arg + 19);
        return true;
    }
    if (strcmp(arg, "--dev-list-maps") == 0) {
        gListMaps = true;
        return true;
    }
    return false;
}

bool initializeFixedScreenOptions(int argc, char** argv)
{
    const char* error = nullptr;
    if (!parseFixedScreenOptions(argc, argv, &gFixedScreenOptions, &error)) {
        fprintf(stderr, "devtools: %s\n", error != nullptr ? error : "invalid fixed screen options");
        fflush(stderr);
        return false;
    }
    return true;
}

bool fixedScreenOptionsEnabled()
{
    return gFixedScreenOptions.enabled;
}

bool backgroundCaptureActive()
{
    return fixedScreenOptionsEnabled() && SDL_getenv("F2CE_DEV_BACKGROUND") != nullptr;
}

void applyFixedScreenOptions()
{
    if (!gFixedScreenOptions.enabled) return;
    settings.screen.resolution_x = gFixedScreenOptions.width;
    settings.screen.resolution_y = gFixedScreenOptions.height;
    settings.screen.scale = gFixedScreenOptions.scale;
    settings.screen.scale_factor = gFixedScreenOptions.scaleFactor;
    settings.screen.resolution_mode = 0;
    settings.screen.windowed = WindowMode::Windowed;
    // A background test run shares game/fallout2.cfg with the owner's game:
    // the owner's zoom and camera rotation must not move its views.
    if (backgroundCaptureActive()) {
        settings.scene3d.zoom = 1.0;
        settings.scene3d.camera_rotation = false;
        settings.scene3d.glow = gBackgroundGlow;
        if (gDevGlowStrength >= 0.0) settings.scene3d.glow_strength = gDevGlowStrength;
        settings.scene3d.shadows = gBackgroundShadows || gBackgroundSunShadows;
        settings.scene3d.cloud_shadows = gBackgroundShadows || gBackgroundCloudShadows;
        if (gDevNoSpriteSides) settings.scene3d.sprite_sides = false;
    }
    debugPrint("DEVTOOLS: fixed screen %dx%d scale %.1fx, windowed, glow %d%s\n",
        gFixedScreenOptions.width, gFixedScreenOptions.height, gFixedScreenOptions.scaleFactor,
        settings.scene3d.glow ? 1 : 0, gBackgroundGlow ? " (kept on)" : "");
}

void applyBackgroundGlow()
{
    if (backgroundCaptureActive()) {
        settings.scene3d.glow = gBackgroundGlow;
        if (gDevGlowStrength >= 0.0) settings.scene3d.glow_strength = gDevGlowStrength;
    }
}

void applyBackgroundShadows()
{
    if (backgroundCaptureActive()) {
        settings.scene3d.shadows = gBackgroundShadows || gBackgroundSunShadows;
        settings.scene3d.cloud_shadows = gBackgroundShadows || gBackgroundCloudShadows;
    }
    if (gDevNoSpriteSides) settings.scene3d.sprite_sides = false;
}

// Runs after the command line is parsed (applyFixedScreenOptions is earlier),
// so --dev-zoom reaches the scene: a background run is pinned to zoom 1
// unless the dev argument names another one. --dev-camera-turn-keys restores
// the turn its isolated config asked for.
void applyBackgroundZoom()
{
    if (backgroundCaptureActive() && gDevZoom > 0.0) settings.scene3d.zoom = gDevZoom;
    if (backgroundCaptureActive() && gDevCameraTurnKeys) settings.scene3d.camera_rotation = true;
}

bool isEnabled()
{
    return gEnabled;
}

bool wantsListMaps()
{
    return gListMaps;
}

bool stillSnapshotRequested()
{
    return gEnabled && gStillSnapshot;
}

bool gameMoviesSuppressed()
{
    return stillSnapshotRequested() || (gEnabled && gSkipScriptBlocking);
}

bool skipScriptDialogRequest()
{
    if (!gEnabled || !gSkipScriptBlocking) return false;
    printf("DEV_WATCHDOG skipped script dialog request map=%s elevation=%d tile=%d\n",
        gMapHeader.name, static_cast<int>(gElevation), gDude != nullptr ? gDude->tile : -1);
    fflush(stdout);
    return true;
}

bool skipScriptCombatRequest()
{
    // The combat fixture starts its own fight through the engine's attack
    // key, which lands in the same request: a request is let through only
    // inside the fixture's own attack window, so a map's entry-script fight
    // (klatoxcv, 246) never hijacks the fixture's phases.
    if (gCombatFixtureAttackWindow > 0) return false;
    if (!backgroundCaptureActive()) return false;
    printf("devtools: skipped script combat request map=%s elevation=%d tile=%d\n",
        gMapHeader.name, static_cast<int>(gElevation), gDude != nullptr ? gDude->tile : -1);
    fflush(stdout);
    return true;
}

void prepareStillSnapshot()
{
    if (!stillSnapshotRequested()) return;
    // Keep map-enter scripts synchronous, but stop their background timers,
    // critter AI, fidgets and animation tickers before any map is loaded.
    randomSeedPrerandom(1);
    colorCycleDisable();
    tickersDisable();
    scene::setCameraGlide(false);
}

namespace {

// Ctrl+F11: a free camera flies over the 3D scene, for looking at a map up
// close and recording videos. It owns the keyboard and the mouse while it
// flies; the game keeps running.
bool gFlying = false;
scene_renderer::StaticFlyCamera gFly = {};
Uint64 gFlyLast = 0;
int gFlyCenterTile = -1; // the game's view, put back when the flight ends
char gFlyMap[16] = {}; // on this map and elevation only
int gFlyElevation = -1;
bool gFlyRestorePending = false; // landed inside a frame: the view goes back at the next update

constexpr float kFlySpeed = 6.0f; // units a second
constexpr float kFlyTurn = 0.0025f; // radians a mouse count
constexpr float kFlyPitchLimit = 1.5f;

// The game's view goes back where it was before the flight, on the same map.
void restoreFlightView()
{
    gFlyRestorePending = false;
    const bool sameMap = gFlyElevation == gElevation && strncmp(gFlyMap, gMapHeader.name, sizeof(gFlyMap)) == 0;
    if (sameMap && gFlyCenterTile >= 0 && gCenterTile != gFlyCenterTile) {
        tileSetCenter(gFlyCenterTile, TILE_SET_CENTER_REFRESH_WINDOW);
    }
}

// `restoreView`: the view goes back now; otherwise (a frame is being
// presented, and redrawing the map inside it is not safe) at the next update.
void stopFlying(const char* status, bool restoreView)
{
    if (!gFlying) return;
    gFlying = false;
    scene_renderer::setStaticFlyCamera(nullptr);
    mouseDeviceSetCaptured(false);
    if (restoreView) restoreFlightView();
    else gFlyRestorePending = true;
    setStatus(status);
}

// `capture`: the camera owns the mouse (a background test run leaves it alone).
void startFlying(bool capture)
{
    if (scene::activeView() != scene::View::Full || !scene::shouldPresent()
        || !scene_renderer::staticGameViewPose(&gFly)) {
        setStatus("the fly camera needs the 3D scene");
        return;
    }
    gFlying = true;
    gFlyRestorePending = false;
    gFlyLast = SDL_GetPerformanceCounter();
    gFlyCenterTile = gCenterTile;
    strncpy(gFlyMap, gMapHeader.name, sizeof(gFlyMap));
    gFlyElevation = gElevation;
    mouseDeviceSetCaptured(capture);
    scene_renderer::setStaticFlyCamera(&gFly);
    setStatus("fly camera: WASD, mouse, Q/E down/up, Shift fast, Ctrl slow; Ctrl+F11 or Esc to land");
}

// The fly camera circles the floor point it looks at: `turn` degrees round,
// `pitch` degrees above the floor and `distance` units from it, each when
// above 0.
void circleFlight(double turn, double pitch, double distance)
{
    float forward[3], right[3];
    scene_renderer::staticFlyCameraAxes(gFly, forward, right);
    if (!(forward[1] < -0.01f)) return;
    const float reach = -gFly.eye[1] / forward[1];
    const float target[3] = { gFly.eye[0] + forward[0] * reach, 0.0f, gFly.eye[2] + forward[2] * reach };
    constexpr double kRadians = 3.14159265358979323846 / 180.0;
    gFly.yaw += static_cast<float>(turn * kRadians);
    if (pitch > 0.0) gFly.pitch = static_cast<float>(-pitch * kRadians);
    scene_renderer::staticFlyCameraAxes(gFly, forward, right);
    const float away = distance > 0.0 ? static_cast<float>(distance) : reach;
    for (int i = 0; i < 3; i++) gFly.eye[i] = target[i] - forward[i] * away;
    scene_renderer::setStaticFlyCamera(&gFly);
}

// One step of the flight: the mouse turns, the keys move, by the time since
// the last step.
void fly()
{
    if (gFlyRestorePending) restoreFlightView();
    if (!gFlying) return;
    if (scene::activeView() != scene::View::Full || !scene::shouldPresent()) {
        stopFlying("fly camera landed: the 3D scene is not shown", true);
        return;
    }
    const Uint64 now = SDL_GetPerformanceCounter();
    const float seconds = std::min(static_cast<float>(now - gFlyLast) / SDL_GetPerformanceFrequency(), 0.1f);
    gFlyLast = now;

    int dx = 0, dy = 0;
    SDL_GetRelativeMouseState(&dx, &dy);
    gFly.yaw -= dx * kFlyTurn;
    gFly.pitch = std::clamp(gFly.pitch - dy * kFlyTurn, -kFlyPitchLimit, kFlyPitchLimit);

    const Uint8* keys = SDL_GetKeyboardState(nullptr);
    float forward[3], right[3];
    scene_renderer::staticFlyCameraAxes(gFly, forward, right);
    float move[3] = { 0.0f, 0.0f, 0.0f };
    const float ahead = (keys[SDL_SCANCODE_W] ? 1.0f : 0.0f) - (keys[SDL_SCANCODE_S] ? 1.0f : 0.0f);
    const float aside = (keys[SDL_SCANCODE_D] ? 1.0f : 0.0f) - (keys[SDL_SCANCODE_A] ? 1.0f : 0.0f);
    const float rise = (keys[SDL_SCANCODE_E] ? 1.0f : 0.0f) - (keys[SDL_SCANCODE_Q] ? 1.0f : 0.0f);
    for (int i = 0; i < 3; i++) move[i] = forward[i] * ahead + right[i] * aside;
    move[1] += rise;
    float speed = kFlySpeed;
    if (keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_RSHIFT]) speed *= 4.0f;
    if (keys[SDL_SCANCODE_LCTRL] || keys[SDL_SCANCODE_RCTRL]) speed *= 0.25f;
    for (int i = 0; i < 3; i++) gFly.eye[i] += move[i] * speed * seconds;
    scene_renderer::setStaticFlyCamera(&gFly);
}

} // namespace

void finishPickProbe();

static Object* selectedStairsObject()
{
    if (gStairsProbeObjectId < 0 || gMapHeader.index != gExitProbeSourceMap
        || gElevation != gStairsProbeSourceElevation || mapGetLoadSerial() != gExitProbeLoadSerial) return nullptr;

    for (Object* object = objectFindFirstAtLocation(gElevation, gExitProbeSourceTile);
         object != nullptr; object = objectFindNextAtLocation()) {
        if (object->id == gStairsProbeObjectId && object->pid == gStairsProbeObjectPid) return object;
    }
    return nullptr;
}

void listMaps()
{
    rebuildMapList();
    printf("Available maps (%d):\n", static_cast<int>(gMaps.size()));
    for (const std::string& map : gMaps) {
        char base[64];
        stripMapExtension(map.c_str(), base, sizeof(base));
        printf("  %s\n", base);
    }
    printf("Use --dev-map=<name> --dev-elevation=<0..2> to travel.\n");
    fflush(stdout);
}

static bool combatFixtureAlive(Object* critter)
{
    return critter != nullptr && critter != gDude
        && FrmId(critter).objectType() == OBJ_TYPE_CRITTER
        && (critter->data.critter.combat.results & DAM_DEAD) == DAM_NONE;
}

// True when the hex sits where the fight can happen: inside the scene's
// clean-edges clip in 3D (the devtools elevation landing can stand the hero
// past it, klatoxcv e2 lands in the rock void, 146, and the 3D view clips
// every object card away there), inside the map's scroll bounds in classic
// (a click past them is dropped, so the attack never lands).
static bool combatFixtureTileInsideScene(int tile)
{
    if (gClassic) return !mapEdgeIsEnabled() || mapEdgeTileInBounds(tile);
    scene_renderer::SpriteCardProjection projection;
    double pixel[2];
    double worldX = 0.0;
    double worldZ = 0.0;
    if (!scene_renderer::currentGameProjection(&projection)) return false;
    scene_renderer::gameViewTilePixel(tile, pixel);
    if (!scene_renderer::spritePixelToGround(projection, pixel[0], pixel[1], &worldX, &worldZ)) return false;
    return scene_renderer::mapClipContains(scene_renderer::staticMapClip(), worldX, worldZ)
        && (!mapEdgeIsEnabled() || mapEdgeTileInBounds(tile));
}

static int combatFixtureDefaultTargetTile()
{
    // Distance 1 first: the dev hero's bare hands reach one hex, and the
    // aim gate needs a shot the engine rates possible.
    for (int distance = 1; distance <= 6; ++distance) {
        for (int tile = 0; tile < 40000; ++tile) {
            if (tileDistanceBetween(gDude->tile, tile) == distance
                && combatFixtureTileInsideScene(tile)
                && elevationTileFree(tile, gElevation)
                && objectFindFirstAtLocation(gElevation, tile) == nullptr) {
                return tile;
            }
        }
    }
    return -1;
}

static bool prepareCombatFixture()
{
    if (!gCombatFixtureRequested || gCombatFixturePhase != 0) return false;
    if (gDude == nullptr || !gStartupFloorPreviewAttempted || gPendingElevation || inBlockingGameState()) {
        if (!gCombatFixtureWaitLogged && gMapHeader.name[0] != '\0') {
            printf("COMBAT_FIXTURE WAIT map=%s hero=%d ready=%d blocking=%d combat=%d\n",
                gMapHeader.name, gDude != nullptr ? gDude->tile : -1, sceneStartupReady() ? 1 : 0,
                inBlockingGameState() ? 1 : 0, isInCombat() ? 1 : 0);
            fflush(stdout);
            gCombatFixtureWaitLogged = true;
        }
        return false;
    }

    // Fight inside the drawn scene: the devtools elevation landing can stand
    // the hero past the map's clean-edges clip (klatoxcv e2 lands in the
    // rock void, 146), where the 3D view clips every object card away, so
    // neither the aim pick nor a capture sees anything. Move to the nearest
    // hex the scene keeps first.
    if (!combatFixtureTileInsideScene(gDude->tile)) {
        const int from = gDude->tile;
        int ground = -1;
        for (int distance = 1; distance <= 60 && ground == -1; ++distance) {
            for (int tile = 0; tile < HEX_GRID_WIDTH * HEX_GRID_HEIGHT; ++tile) {
                if (tileDistanceBetween(gDude->tile, tile) == distance
                    && combatFixtureTileInsideScene(tile)
                    && elevationTileFree(tile, gElevation)
                    && objectFindFirstAtLocation(gElevation, tile) == nullptr) {
                    ground = tile;
                    break;
                }
            }
        }
        if (ground == -1) {
            printf("COMBAT_FIXTURE FAIL map=%s hero=%d reason=no-drawn-floor-hex\n",
                gMapHeader.name, gDude->tile);
            fflush(stdout);
            gCombatFixturePhase = -1;
            return false;
        }
        objectSetLocation(gDude, ground, gElevation, nullptr);
        // The move is instant: the egg's mask stays glued to the hero's hex.
        gEgg->x = 0;
        gEgg->y = 0;
        printf("COMBAT_FIXTURE GROUND map=%s hero=%d -> %d (drawn floor)\n",
            gMapHeader.name, from, ground);
        fflush(stdout);
    }

    Object* target = nullptr;
    Object* seed = nullptr;
    for (Object* object = objectFindFirstAtElevation(gElevation); object != nullptr;
         object = objectFindNextAtElevation()) {
        if (!combatFixtureAlive(object)) continue;
        if (seed == nullptr) seed = object;
        const Disposition disposition = aiGetDisposition(object);
        if (disposition == DISPOSITION_AGGRESSIVE || disposition == DISPOSITION_BERKSERK) {
            target = object;
            break;
        }
    }

    bool spawned = false;
    if (target == nullptr) {
        const int tile = gCombatFixtureTargetTile >= 0 ? gCombatFixtureTargetTile : combatFixtureDefaultTargetTile();
        if (seed == nullptr || tile < 0 || !elevationTileFree(tile, gElevation)
            || objectFindFirstAtLocation(gElevation, tile) != nullptr
            || tileDistanceBetween(gDude->tile, tile) < 1 || tileDistanceBetween(gDude->tile, tile) > 6) {
            printf("COMBAT_FIXTURE FAIL map=%s hero=%d target_tile=%d reason=no-free-test-target-tile\n",
                gMapHeader.name, gDude->tile, tile);
            fflush(stdout);
            gCombatFixturePhase = -1;
            return false;
        }
        if (objectCreateWithProtoId(&target, ProtoId(seed)) != 0 || target == nullptr
            || objectSetLocation(target, tile, gElevation, nullptr) != 0
            || aiSetDisposition(target, DISPOSITION_AGGRESSIVE) != 0) {
            if (target != nullptr) objectDestroy(target, nullptr);
            printf("COMBAT_FIXTURE FAIL map=%s hero=%d target_tile=%d reason=test-critter-create-failed\n",
                gMapHeader.name, gDude->tile, tile);
            fflush(stdout);
            gCombatFixturePhase = -1;
            return false;
        }
        spawned = true;
    }

    // The aiming pick needs a shot the engine rates possible: a dark map
    // (the toxic caves) reads the light at the defender and caves sit near
    // zero. The test critter carries a lantern so the to-hit survives any
    // map's darkness; a map-hostile target keeps its own light.
    if (spawned) {
        objectSetLight(target, 4, LIGHT_INTENSITY_MAX, nullptr);
    }

    gCombatFixtureTarget = target;
    gCombatFixtureTargetTile = target->tile;
    gCombatFixtureIsClassic = gClassic;
    gCombatFixtureFrames = 0;
    gCombatFixtureEndTurnQueued = false;
    gCombatFixtureEnemyTile = -1;
    gCombatFixtureEnemyPhaseFrames = 0;
    // Aim where the hero stands: a map entrance away from the map's default
    // center (klatoxcv, 146) leaves the target off screen and the crosshair
    // can never point at it. The bounds ignore the map edge clamp: the
    // fixture's view may show the zone edge, the fight stays by the hero.
    tileSetCenter(gDude->tile, TILE_SET_CENTER_FLAG_IGNORE_SCROLL_RESTRICTIONS
        | TILE_SET_CENTER_FLAG_IGNORE_BOUNDS | TILE_SET_CENTER_REFRESH_WINDOW);
    printf("COMBAT_FIXTURE START map=%s elevation=%d mode=%s hero=%d target=%d target_tile=%d source=%s\n",
        gMapHeader.name, gElevation, gClassic ? "classic" : "3d", gDude->tile,
        target->id, target->tile, spawned ? "test-critter" : "map-hostile");
    fflush(stdout);
    gCombatFixturePhase = 5; // target prepared; queue the game's A combat key.
    gCombatFixtureAttackWindow = 900;
    enqueueInputEvent(KEY_UPPERCASE_A);
    return true;
}

static bool combatFixturePointAtTarget()
{
    if (gCombatFixtureTarget == nullptr) return false;
    double x = 0.0;
    double y = 0.0;
    if (!gCombatFixtureIsClassic) {
        double pixel[2];
        scene_renderer::gameViewTilePixel(gCombatFixtureTarget->tile, pixel);
        if (!scene_renderer::staticScreenFromGamePixel(pixel[0] + gCombatFixtureTarget->x,
                pixel[1] + gCombatFixtureTarget->y - 25.0, &x, &y)) return false;
    } else {
        // The engine's own sprite rect: the hex anchor plus the art's
        // offsets, the same arithmetic _obj_intersects_with picks with.
        // The bare anchor sits on the hex edge, off the critter's pixels.
        CacheEntry* handle = nullptr;
        Art* art = artLock(FrmId(gCombatFixtureTarget), &handle);
        if (art == nullptr) return false;
        int width = 0;
        int height = 0;
        artGetSize(art, gCombatFixtureTarget->frame, gCombatFixtureTarget->rotation, &width, &height);
        const Rotation rotation = gCombatFixtureTarget->rotation;
        int sx = 0;
        int sy = 0;
        tileToScreenXY(gCombatFixtureTarget->tile, &sx, &sy);
        x = sx + 16 + art->xOffsets[rotation] + gCombatFixtureTarget->x;
        y = sy + 8 + art->yOffsets[rotation] + gCombatFixtureTarget->y - height / 2.0;
        artUnlock(handle);
    }
    // The predicted point is exact up to the view's mapping of the sprite,
    // so a small scan around it takes the nearest pixel that names the
    // target (the engine's own player moves the pointer the same way).
    static const int kScanOffsets[][2] = {
        {0, 0}, {16, 0}, {-16, 0}, {0, -8}, {16, -8}, {-16, -8},
        {0, 8}, {16, 8}, {-16, 8}, {0, -24}, {16, -24}, {-16, -24},
        {32, 0}, {-32, 0},
    };
    int accuracy = 0;
    for (const auto& offset : kScanOffsets) {
        const int px = static_cast<int>(x) + offset[0];
        const int py = static_cast<int>(y) + offset[1];
        _mouse_set_position(px, py);
        gameMouseSetMode(GAME_MOUSE_MODE_CROSSHAIR);
        gameMouseRefresh();
        Object* pointed = gameMouseGetObjectUnderCursor(OBJ_TYPE_CRITTER, false, gElevation);
        if (pointed != gCombatFixtureTarget) continue;
        if (!_combat_to_hit(pointed, &accuracy) || accuracy <= 0) {
            if (gCombatFixtureFrames % 60 == 0) {
                // Why the shot reads bad: the hit mode, the engine's own
                // bad-shot verdict, the light at the target and the range.
                HitMode hitMode = HIT_MODE_PUNCH;
                bool aiming = false;
                const bool haveMode = interfaceGetCurrentHitMode(&hitMode, &aiming) == 0;
                const CombatBadShot shot = haveMode
                    ? _combat_check_bad_shot(gDude, pointed, hitMode, aiming)
                    : COMBAT_BAD_SHOT_OK;
                printf("COMBAT_FIXTURE AIM map=%s mode=%s point=(%d,%d) pointed=yes accuracy=%d hitMode=%d aiming=%d shot=%d light=%d distance=%d\n",
                    gMapHeader.name, gCombatFixtureIsClassic ? "classic" : "3d", px, py, accuracy,
                    static_cast<int>(hitMode), aiming ? 1 : 0, static_cast<int>(shot),
                    objectGetLightIntensity(pointed),
                    objectGetDistanceBetweenTiles(gDude, gDude->tile, pointed, pointed->tile));
                fflush(stdout);
            }
            return false;
        }
        gCombatFixtureTargetX = px;
        gCombatFixtureTargetY = py;
        return true;
    }
    if (gCombatFixtureFrames % 60 == 0) {
        // One line that can answer everything: where the same math puts the
        // hero's hex, whether the scene's card list holds the target, and
        // the classic math's own anchor for the target's tile.
        int heroMappedX = -1;
        int heroMappedY = -1;
        int heroClassicX = -1;
        int heroClassicY = -1;
        int targetClassicX = -1;
        int targetClassicY = -1;
        bool targetInCards = false;
        int cardCount = 0;
        if (!gCombatFixtureIsClassic) {
            double pixel[2];
            double hx, hy;
            scene_renderer::gameViewTilePixel(gDude->tile, pixel);
            if (scene_renderer::staticScreenFromGamePixel(pixel[0] + gDude->x,
                    pixel[1] + gDude->y, &hx, &hy)) {
                heroMappedX = static_cast<int>(hx);
                heroMappedY = static_cast<int>(hy);
            }
            for (const auto& entry : scene::pickEntries()) {
                cardCount++;
                if (entry.object == gCombatFixtureTarget) targetInCards = true;
            }
        }
        tileToScreenXY(gDude->tile, &heroClassicX, &heroClassicY);
        tileToScreenXY(gCombatFixtureTarget->tile, &targetClassicX, &targetClassicY);
        Object* anything = nullptr;
        const bool pickedAnything = !gCombatFixtureIsClassic
            && scene::pickObject(static_cast<int>(x), static_cast<int>(y), OBJ_TYPE_INVALID, true, &anything);
        // The full state goes to devcombat.log (the run folder keeps it even
        // when the watchdog stops the run); stdout keeps a slow heartbeat.
        if (FILE* log = fopen(devLogPath("devcombat.log").c_str(), "a")) {
            fprintf(log, "AIM frame=%d map=%s mode=%s point=(%d,%d) heroMapped=(%d,%d) heroClassic=(%d,%d) targetClassic=(%d,%d) cards=%d targetInCards=%d center=%d overlay=%d pickAny=%d under=%d clipHero=%d clipTarget=%d\n",
                gCombatFixtureFrames, gMapHeader.name, gCombatFixtureIsClassic ? "classic" : "3d",
                static_cast<int>(x), static_cast<int>(y),
                heroMappedX, heroMappedY, heroClassicX, heroClassicY,
                targetClassicX, targetClassicY, cardCount, targetInCards ? 1 : 0, gCenterTile,
                tileSceneOverlayActive() ? 1 : 0, pickedAnything ? 1 : 0,
                anything != nullptr ? 1 : 0,
                combatFixtureTileInsideScene(gDude->tile) ? 1 : 0,
                combatFixtureTileInsideScene(gCombatFixtureTarget->tile) ? 1 : 0);
            if (gCombatFixtureFrames == 120 && !gCombatFixtureIsClassic) {
                // One grid sweep, once: where does the pick see the target,
                // if anywhere? Cheap enough once, too slow for every frame.
                int foundAt = 0;
                int anyHits = 0;
                int critterHits = 0;
                for (int gy = 100; gy < 1000; gy += 48) {
                    for (int gx = 24; gx < 1900; gx += 48) {
                        Object* hit = nullptr;
                        scene::pickObject(gx, gy, OBJ_TYPE_INVALID, true, &hit);
                        if (hit == nullptr) continue;
                        anyHits++;
                        const bool critter = FrmId(hit).objectType() == OBJ_TYPE_CRITTER;
                        if (critter) critterHits++;
                        if (hit == gCombatFixtureTarget) {
                            fprintf(log, "AIMGRID target at (%d,%d)\n", gx, gy);
                            foundAt++;
                        } else if (anyHits <= 6) {
                            fprintf(log, "AIMGRID sample (%d,%d): %s pid=%d type=%d tile=%d\n",
                                gx, gy, objectGetName(hit), static_cast<int>(hit->pid),
                                static_cast<int>(FrmId(hit).objectType()), hit->tile);
                        }
                    }
                }
                fprintf(log, "AIMGRID hits=%d any=%d critters=%d\n", foundAt, anyHits, critterHits);
            }
            fclose(log);
        }
        if (gCombatFixtureFrames % 300 == 0) {
            printf("COMBAT_FIXTURE AIM map=%s mode=%s point=(%d,%d) pointed=none cards=%d targetInCards=%d\n",
                gMapHeader.name, gCombatFixtureIsClassic ? "classic" : "3d",
                static_cast<int>(x), static_cast<int>(y), cardCount, targetInCards ? 1 : 0);
            fflush(stdout);
        }
    }
    return false;
}

static void combatFixtureCapture(const char* phase)
{
    if (!takeSnapshot()) {
        printf("COMBAT_FIXTURE FAIL map=%s phase=%s reason=snapshot-failed\n", gMapHeader.name, phase);
        gCombatFixturePhase = -1;
    } else {
        printf("COMBAT_FIXTURE CAPTURE map=%s phase=%s in_combat=%d player_turn=%d target_hp=%d target_tile=%d availability=%s\n",
            gMapHeader.name, phase, isInCombat() ? 1 : 0,
            (gCombatState & COMBAT_STATE_PLAYER_TURN) != 0 ? 1 : 0,
            gCombatFixtureTarget != nullptr ? gCombatFixtureTarget->data.critter.hp : -1,
            gCombatFixtureTarget != nullptr ? gCombatFixtureTarget->tile : -1,
            scene::availability());
    }
    fflush(stdout);
}

static void runCombatFixtureFrame()
{
    if (!gCombatFixtureRequested) return;
    if (gCombatFixturePhase == -1) {
        // A failed fight leaves the game idle mid-combat: leave cleanly like
        // the other fixtures, so the runner reads the FAIL and moves on.
        gCombatFixturePhase = -2;
        _game_user_wants_to_quit = GAME_QUIT_REQUEST_EXIT;
        return;
    }
    if (gCombatFixturePhase < 1 || gCombatFixturePhase > 5) return;
    if (++gCombatFixtureFrames > 2400) {
        printf("COMBAT_FIXTURE FAIL map=%s phase=%d reason=phase-timeout\n", gMapHeader.name, gCombatFixturePhase);
        fflush(stdout);
        gCombatFixturePhase = -1;
        return;
    }

    if (gCombatFixturePhase == 5) {
        if (isInCombat() && _combat_whose_turn() == gDude
            && (gCombatState & COMBAT_STATE_PLAYER_TURN) != 0) {
            gCombatFixtureStartingHp = gCombatFixtureTarget->data.critter.hp;
            gameMouseSetMode(GAME_MOUSE_MODE_CROSSHAIR);
            if (combatFixturePointAtTarget()) gCombatFixturePhase = 1;
        }
    } else if (gCombatFixturePhase == 1) {
        if (combatFixturePointAtTarget()) {
            combatFixtureCapture("player-targeting");
            if (gCombatFixturePhase > 0) {
                gCombatFixturePhase = 2;
                _gmouse_handle_event(gCombatFixtureTargetX, gCombatFixtureTargetY, MOUSE_EVENT_LEFT_BUTTON_UP);
            }
        }
    } else if (gCombatFixturePhase == 2) {
        Attack* attack = combat_get_data();
        if (gCombatFixtureFrames % 60 == 0) {
            FILE* log = fopen(devLogPath("devcombat.log").c_str(), "a");
            if (log != nullptr) {
                fprintf(log, "ATTACK frame=%d inCombat=%d attack=%s attacker=%s defender=%s hp=%d startHp=%d busy=%d point=(%d,%d) edgeClipped=%d isoWindow=%d mode=%d\n",
                    gCombatFixtureFrames, isInCombat() ? 1 : 0,
                    attack != nullptr ? "yes" : "no",
                    attack != nullptr && attack->attacker != nullptr ? (attack->attacker == gDude ? "hero" : "other") : "-",
                    attack != nullptr && attack->defender != nullptr
                        ? (attack->defender == gCombatFixtureTarget ? "target" : "other") : "-",
                    gCombatFixtureTarget != nullptr ? gCombatFixtureTarget->data.critter.hp : -1,
                    gCombatFixtureStartingHp, animationIsBusy(gDude),
                    gCombatFixtureTargetX, gCombatFixtureTargetY,
                    mapEdgeIsOverClippedArea(gCombatFixtureTargetX, gCombatFixtureTargetY) ? 1 : 0,
                    windowGetAtPoint(gCombatFixtureTargetX, gCombatFixtureTargetY) == gIsoWindow ? 1 : 0,
                    static_cast<int>(gameMouseGetMode()));
                fclose(log);
            }
        }
        if (isInCombat() && attack != nullptr && attack->attacker == gDude
            && attack->defender == gCombatFixtureTarget
            && (gCombatFixtureTarget->data.critter.hp < gCombatFixtureStartingHp
                || animationIsBusy(gDude) == -1)) {
            combatFixtureCapture("player-attack");
            if (gCombatFixturePhase > 0) gCombatFixturePhase = 3;
        }
    } else if (gCombatFixturePhase == 3 && isInCombat()) {
        Object* turn = _combat_whose_turn();
        if (turn == gDude && !gCombatFixtureEndTurnQueued && animationIsBusy(gDude) != -1) {
            enqueueInputEvent(KEY_SPACE);
            gCombatFixtureEndTurnQueued = true;
        } else if (turn != nullptr && turn != gDude) {
            // The turn handover reads as the enemy's before its AI starts:
            // wait until the enemy actually animated or moved, then went
            // idle again, or the turn came back to the hero.
            if (gCombatFixtureEnemyTile == -1) {
                gCombatFixtureEnemyTile = turn->tile;
                gCombatFixtureEnemyActed = false;
            }
            if (animationIsBusy(turn) != -1) gCombatFixtureEnemyActed = true;
            if (gCombatFixtureEnemyPhaseFrames % 60 == 0) {
                FILE* log = fopen(devLogPath("devcombat.log").c_str(), "a");
                if (log != nullptr) {
                    fprintf(log, "ENEMY frame=%d turn=%d hero=%d busy=%d acted=%d tile=%d firstTile=%d playerTurn=%d\n",
                        gCombatFixtureEnemyPhaseFrames, turn->id, gDude->id,
                        animationIsBusy(turn), gCombatFixtureEnemyActed ? 1 : 0,
                        turn->tile, gCombatFixtureEnemyTile,
                        (gCombatState & COMBAT_STATE_PLAYER_TURN) != 0 ? 1 : 0);
                    fclose(log);
                }
            }
            if ((gCombatFixtureEnemyActed && animationIsBusy(turn) == -1)
                || turn->tile != gCombatFixtureEnemyTile) {
                combatFixtureCapture("enemy-turn");
                if (gCombatFixturePhase > 0) {
                    gCombatFixturePhase = 4;
                    gCombatState |= COMBAT_STATE_EXIT_REQUESTED;
                }
            } else if (++gCombatFixtureEnemyPhaseFrames >= 600) {
                printf("COMBAT_FIXTURE FAIL map=%s phase=enemy-turn reason=enemy-did-not-act critter=%d tile=%d\n",
                    gMapHeader.name, turn->id, turn->tile);
                fflush(stdout);
                gCombatFixturePhase = -1;
            }
        }
    } else if (gCombatFixturePhase == 4 && !isInCombat()) {
        combatFixtureCapture("combat-ended");
        if (gCombatFixturePhase > 0) {
            gCombatFixturePhase = 6;
            printf("COMBAT_FIXTURE PASS map=%s captures=4\n", gMapHeader.name);
            fflush(stdout);
            // The run is complete: leave cleanly, like the other fixtures,
            // so the runner does not wait out its watchdog on an idle game.
            _game_user_wants_to_quit = GAME_QUIT_REQUEST_EXIT;
        }
    }
}

// Called every frame from the main loop after mapHandleTransition: applies the pending
// elevation correction once the requested map has finished loading.
void update()
{
    // 215: Ctrl+F11 flies in normal play too, so the flight ticks without the
    // dev tools (it did not: the camera froze where it took off).
    if (gCombatFixtureAttackWindow > 0) gCombatFixtureAttackWindow--;
    fly();
    if (!gEnabled) {
        return;
    }
    if (gWatchdogEnabled) {
        const std::filesystem::path requestPath = dev_output::outputFile("watchdog.request");
        std::error_code error;
        if (std::filesystem::exists(requestPath, error) && !error) {
            std::filesystem::remove(requestPath, error);
            const bool captured = takeSnapshot();
            const std::filesystem::path statePath = dev_output::outputFile("watchdog-state.txt");
            if (FILE* state = fopen(statePath.string().c_str(), "wb")) {
                fprintf(state, "captured=%d game_state=%d game_mode=0x%x map=%s elevation=%d tile=%d combat=%d dialog=%d movie=%d view=%d tour_step=%d walk_stage=%d scripted_input=%d snapshot_status=%s\n",
                    captured ? 1 : 0, static_cast<int>(gameGetState()),
                    static_cast<unsigned int>(GameMode::getCurrentGameMode()),
                    gMapHeader.name, static_cast<int>(gElevation), gDude != nullptr ? gDude->tile : -1,
                    isInCombat() ? 1 : 0, _inDialog != 0 ? 1 : 0, _moviePlaying() != 0 ? 1 : 0,
                    static_cast<int>(scene::activeView()), gTourStep, gWalkProbeStage,
                    scriptedInputActive() ? 1 : 0, gStatus);
                fclose(state);
            }
            printf("DEV_WATCHDOG capture requested captured=%d map=%s tile=%d walk_stage=%d tour_step=%d\n",
                captured ? 1 : 0, gMapHeader.name, gDude != nullptr ? gDude->tile : -1, gWalkProbeStage, gTourStep);
            fflush(stdout);
        }
    }
    if (gSkipScriptBlocking) {
        if (_inDialog != 0) {
            if (!gDialogSkipReported) {
                printf("DEV_WATCHDOG skipped script dialog map=%s elevation=%d tile=%d\n",
                    gMapHeader.name, static_cast<int>(gElevation), gDude != nullptr ? gDude->tile : -1);
                fflush(stdout);
                gDialogSkipReported = true;
            }
            _dialogQuit();
        } else {
            gDialogSkipReported = false;
        }
        if (_moviePlaying() != 0) {
            if (!gMovieSkipReported) {
                printf("DEV_WATCHDOG skipped script movie map=%s elevation=%d tile=%d\n",
                    gMapHeader.name, static_cast<int>(gElevation), gDude != nullptr ? gDude->tile : -1);
                fflush(stdout);
                gMovieSkipReported = true;
            }
            _movieStop();
        } else {
            gMovieSkipReported = false;
        }
    }
    // By the clock, not by frames: the flush costs a frame when the log's disk is
    // slow (32 ms measured), and every 60th frame of a fast run was 1% of them (157).
    static Uint32 lastStateTicks = 0;
    if (SDL_GetTicks() - lastStateTicks >= 2000) {
        lastStateTicks = SDL_GetTicks();
        printf("DEV_WATCHDOG state map=%s elevation=%d tile=%d combat=%d dialog=%d movie=%d view=%d tour_step=%d walk_stage=%d\n",
            gMapHeader.name, static_cast<int>(gElevation), gDude != nullptr ? gDude->tile : -1,
            isInCombat() ? 1 : 0, _inDialog != 0 ? 1 : 0, _moviePlaying() != 0 ? 1 : 0,
            static_cast<int>(scene::activeView()), gTourStep, gWalkProbeStage);
        fflush(stdout);
    }
    if (!gPreferencesSnapshotActive && scriptedInputActive()) {
        // A scene script (no -Preferences) starts itself once the 3D view is
        // up; the options panel's own loop begins the panel scripts.
        if (!scriptedInputStarted() && scene::activeView() == scene::View::Full && scene::shouldPresent()) {
            scriptedInputBegin();
        }
        if (scriptedInputStarted()) {
            scriptedInputPump();
            if (scriptedInputTakeSnapshotRequest()) { renderPresent(); takeSnapshot(true); }
        }
    }
    // The startup --dev-map travel retries here until the opening movie is
    // over and the transition is accepted (089).
    applyStartupTarget();
    prepareCombatFixture();
    if (gExistingSavePreviewFixtureRequested && sceneStartupReady() && gDude != nullptr
        && gMapHeader.name[0] != '\0' && !inBlockingGameState()
        && (gClassic || (scene::activeView() == scene::View::Full && scene::showsCurrentMap()))) {
        gExistingSavePreviewFixtureRequested = false;
        gSavePreviewFixtureLoadActive = true;
        gSavePreviewFixtureLoadCaptured = false;
        const int result = lsgLoadGame(LOAD_SAVE_MODE_NORMAL);
        gSavePreviewFixtureLoadActive = false;
        printf("EXISTING_SAVE_PREVIEW_FIXTURE %s map=%s load_ui=%d loaded=%d\n",
            gSavePreviewFixtureLoadCaptured && result == 1 ? "PASS" : "FAIL", gMapHeader.name,
            gSavePreviewFixtureLoadCaptured ? 1 : 0, result == 1 ? 1 : 0);
        fflush(stdout);
        _game_user_wants_to_quit = GAME_QUIT_REQUEST_EXIT;
        return;
    }
    if (gSavePreviewFixtureRequested && sceneStartupReady() && gDude != nullptr
        && gMapHeader.name[0] != '\0' && !inBlockingGameState()
        && (gClassic || (scene::activeView() == scene::View::Full && scene::showsCurrentMap()))) {
        gSavePreviewFixtureRequested = false;
        gSavePreviewFixtureActive = true;
        gSavePreviewFixtureCaptured = false;
        const int result = lsgSaveGame(LOAD_SAVE_MODE_NORMAL);
        gSavePreviewFixtureActive = false;
        int loadResult = -1;
        if (gSavePreviewFixtureCaptured && result == 1) {
            gSavePreviewFixtureLoadActive = true;
            gSavePreviewFixtureLoadCaptured = false;
            loadResult = lsgLoadGame(LOAD_SAVE_MODE_NORMAL);
            gSavePreviewFixtureLoadActive = false;
        }
        printf("SAVE_PREVIEW_FIXTURE %s map=%s mode=%s save_ui=%d load_ui=%d saved=%d loaded=%d\n",
            gSavePreviewFixtureCaptured && result == 1 && gSavePreviewFixtureLoadCaptured && loadResult == 1 ? "PASS" : "FAIL",
            gMapHeader.name, gClassic ? "classic" : "3d", gSavePreviewFixtureCaptured ? 1 : 0,
            gSavePreviewFixtureLoadCaptured ? 1 : 0, result == 1 ? 1 : 0, loadResult == 1 ? 1 : 0);
        fflush(stdout);
        _game_user_wants_to_quit = GAME_QUIT_REQUEST_EXIT;
        return;
    }
    if (gScrollEdgeDirection >= 0 && gScrollEdgeStage < 2
        && gViewTileApplied && sceneStartupReady() && !inBlockingGameState()) {
        if (gScrollEdgeStage == 0) {
            gScrollEdgeStartTile = gCenterTile;
            gScrollEdgeStage = 1;
        }
        gameMouseScrollAtEdgeForDevtools(gScrollEdgeDirection);
        gScrollEdgeTotalFrames++;
        if (gCenterTile == gScrollEdgeStartTile) gScrollEdgeStableFrames++;
        else {
            gScrollEdgeStartTile = gCenterTile;
            gScrollEdgeStableFrames = 0;
        }
        if (gScrollEdgeStableFrames >= 300) {
            const char* edge = gScrollEdgeDirection == 0 ? "left" : gScrollEdgeDirection == 1 ? "right"
                : gScrollEdgeDirection == 2 ? "up" : "down";
            int centerX = 0, centerY = 0, heroX = 0, heroY = 0;
            tileToScreenXY(gCenterTile, &centerX, &centerY);
            if (gDude != nullptr) tileToScreenXY(gDude->tile, &heroX, &heroY);
            printf("SCROLL_EDGE PASS edge=%s center=%d stable_frames=%d total_frames=%d edg_enabled=%d edg_zone=%d center_xy=%d,%d hero=%d hero_xy=%d,%d delta_xy=%d,%d\n",
                edge, gCenterTile, gScrollEdgeStableFrames, gScrollEdgeTotalFrames,
                mapEdgeIsEnabled() ? 1 : 0, mapEdgeZoneIsSelected() ? 1 : 0,
                centerX, centerY, gDude != nullptr ? gDude->tile : -1, heroX, heroY,
                centerX - heroX, centerY - heroY);
            fflush(stdout);
            gScrollEdgeStage = 2;
        } else if (gScrollEdgeTotalFrames >= 1200) {
            const char* edge = gScrollEdgeDirection == 0 ? "left" : gScrollEdgeDirection == 1 ? "right"
                : gScrollEdgeDirection == 2 ? "up" : "down";
            printf("SCROLL_EDGE FAIL edge=%s center=%d stable_frames=%d total_frames=%d reason=unstable\n",
                edge, gCenterTile, gScrollEdgeStableFrames, gScrollEdgeTotalFrames);
            fflush(stdout);
            gScrollEdgeStage = 2;
        }
    }
    if (gScrollProbeKey >= 0 && gScrollProbeStage < 2
        && gViewTileApplied && sceneStartupReady() && !inBlockingGameState()) {
        if (gScrollProbeStage == 0) {
            gScrollProbeStartTile = gCenterTile;
            objectSetLocation(gDude, gCenterTile, gElevation, nullptr);
            enqueueInputEvent(gScrollProbeKey);
            gScrollProbeStage = 1;
        } else if (gCenterTile != gScrollProbeStartTile || ++gScrollProbeFrames >= 12) {
            gScrollProbeStage = 2;
            const char* key = gScrollProbeKey == KEY_ARROW_LEFT ? "left"
                : gScrollProbeKey == KEY_ARROW_RIGHT ? "right"
                : gScrollProbeKey == KEY_ARROW_UP ? "up" : "down";
            printf("SCROLL_STEP PASS key=%s start=%d center=%d moved=%d frames=%d\n",
                key, gScrollProbeStartTile, gCenterTile,
                gCenterTile != gScrollProbeStartTile ? 1 : 0, gScrollProbeFrames);
            fflush(stdout);
        }
    }
    if (gFollowHeroProbe && gFollowHeroStage < 2
        && gViewTileApplied && sceneStartupReady() && !inBlockingGameState()) {
        if (gFollowHeroStage == 0) {
            gFollowHeroStartTile = gCenterTile;
            gFollowHeroLastCenter = gCenterTile;
            enqueueInputEvent(KEY_HOME);
            gFollowHeroStage = 1;
        } else if (gCenterTile == gFollowHeroLastCenter) {
            gFollowHeroStableFrames++;
        } else {
            gFollowHeroLastCenter = gCenterTile;
            gFollowHeroStableFrames = 0;
        }
        if (gFollowHeroStableFrames >= 12) {
            printf("FOLLOW_HERO PASS start=%d hero=%d center=%d stable_frames=%d\n",
                gFollowHeroStartTile, gDude != nullptr ? gDude->tile : -1, gCenterTile, gFollowHeroStableFrames);
            fflush(stdout);
            gFollowHeroStage = 2;
        }
    }
    if (gWalkProbe && gWalkProbeStage == 0 && gViewTileApplied
        && sceneStartupReady() && !inBlockingGameState() && gDude != nullptr
        && animationIsBusy(gDude) != -1) {
        gWalkProbeStartTile = gDude->tile;
        gWalkProbeStartCenter = gCenterTile;
        unsigned char rotations[200] = {};
        int pathLength = 0;
        // Find a walkable, connected destination far enough to test whether
        // normal hero movement makes the game camera follow along.
        for (int distance = 20; distance >= 8 && gWalkProbeTargetTile == -1; --distance) {
            for (int tile = 1; tile < 40000; ++tile) {
                if (tileDistanceBetween(gWalkProbeStartTile, tile) != distance
                    || !elevationTileFree(tile, gElevation)) {
                    continue;
                }
                const int candidatePathLength = _make_path(gDude, gWalkProbeStartTile, tile, rotations, 1);
                if (candidatePathLength > 0 && candidatePathLength <= 200) {
                    gWalkProbeTargetTile = tile;
                    pathLength = candidatePathLength;
                    break;
                }
            }
        }
        if (gWalkProbeTargetTile == -1 || reg_anim_begin(ANIMATION_REQUEST_RESERVED) != 0
            || animationRegisterMoveToTile(gDude, gWalkProbeTargetTile, gElevation, -1, 0) != 0
            || reg_anim_end() != 0) {
            printf("WALK_PROBE RESULT map=%s result=failed-to-queue start=%d center=%d target=%d\n",
                gMapHeader.name, gWalkProbeStartTile, gWalkProbeStartCenter, gWalkProbeTargetTile);
            fflush(stdout);
            gWalkProbeStage = 2;
        } else {
            printf("WALK_PROBE START map=%s elevation=%d start=%d center=%d target=%d path=%d\n",
                gMapHeader.name, gElevation, gWalkProbeStartTile, gWalkProbeStartCenter,
                gWalkProbeTargetTile, pathLength);
            fflush(stdout);
            takeSnapshot();
            gWalkProbeStage = 1;
        }
    } else if (gWalkProbe && gWalkProbeStage == 1 && gDude != nullptr) {
        ++gWalkProbeFrames;
        if (gCenterTile != gWalkProbeStartCenter) gWalkProbeCenterChanged = true;
        if (animationIsBusy(gDude) != -1) {
            printf("WALK_PROBE RESULT map=%s start=%d target=%d hero=%d center_start=%d center_end=%d center_changed=%d frames=%d\n",
                gMapHeader.name, gWalkProbeStartTile, gWalkProbeTargetTile, gDude->tile,
                gWalkProbeStartCenter, gCenterTile, gWalkProbeCenterChanged ? 1 : 0, gWalkProbeFrames);
            fflush(stdout);
            gWalkProbeStage = 2;
        } else if (gWalkProbeFrames >= 3000) {
            printf("WALK_PROBE RESULT map=%s start=%d target=%d hero=%d center_start=%d center_end=%d center_changed=%d frames=%d reason=timeout\n",
                gMapHeader.name, gWalkProbeStartTile, gWalkProbeTargetTile, gDude->tile,
                gWalkProbeStartCenter, gCenterTile, gWalkProbeCenterChanged ? 1 : 0, gWalkProbeFrames);
            fflush(stdout);
            gWalkProbeStage = 2;
        }
    }
    if (startUiFixtureWhenReady(sceneStartupReady(), inBlockingGameState())) {
        gDialogFixtureRequested = true;
    }
    if (gPanelSnapshotPending && sceneStartupReady() && !inBlockingGameState()) {
        rebuildMapList();
        gPanelOpen = true;
        gPanelSnapshotPending = false;
    }
    if (gPreferencesSnapshotPending && sceneStartupReady() && !inBlockingGameState()) {
        gPreferencesSnapshotPending = false;
        gPreferencesSnapshotActive = true;
        doPreferences(false);
        gPreferencesSnapshotActive = false;
        if (preferencesProbeFinished()) {
            if (preferencesProbeWantsPostFrame()) {
                // The 3D toggle probe (211): hold a few rendered frames so the
                // status line the toggle just posted is on screen, take the
                // evidence shot, then leave.
                gPreferencesPostFrameHold = 12;
            } else {
                printf("PREFERENCES_PROBE finished; requesting isolated helper exit\n");
                fflush(stdout);
                _game_user_wants_to_quit = GAME_QUIT_REQUEST_EXIT;
            }
        }
    }
    if (gPreferencesPostFrameHold > 0 && sceneStartupReady() && !inBlockingGameState()) {
        // The toggle acts once the game reaches its normal state again; wait
        // that out before counting the hold down (211).
        if (gameGetState() == GameState::Normal) {
            if (--gPreferencesPostFrameHold == 0) {
                renderPresent();
                const bool captured = takeSnapshot();
                printf("PREFERENCES_PROBE post-frame snapshot %s (status=%s)\n",
                    captured ? "saved" : "failed", gStatus);
                fflush(stdout);
                printf("PREFERENCES_PROBE finished; requesting isolated helper exit\n");
                fflush(stdout);
                _game_user_wants_to_quit = GAME_QUIT_REQUEST_EXIT;
            }
        }
    }
    if (gDialogFixtureRequested && !gDialogFixtureStarted && !gDialogFixtureFinished
        && sceneStartupReady() && !inBlockingGameState()) {
        if (!gDialogFixtureBaselineCaptured) {
            gDialogFixtureBaselineCaptured = true;
            if (gDialogFixtureSynthetic) {
                printf("DIALOG_FIXTURE WARMUP complete; waiting for the presented answer page\n");
            } else {
                const bool captured = takeSnapshot();
                printf("DIALOG_FIXTURE BASELINE %s: %s\n", captured ? "saved" : "failed", gStatus);
            }
            fflush(stdout);
            return;
        }
        gDialogFixtureStarted = true;
        std::string mapName(gMapHeader.name);
        std::transform(mapName.begin(), mapName.end(), mapName.begin(),
            [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
        if (mapName.size() > 4 && mapName.compare(mapName.size() - 4, 4, ".map") == 0) {
            mapName.resize(mapName.size() - 4);
        }
        if (gDude == nullptr || mapName != "kladwtwn") {
            printf("DIALOG_FIXTURE FAIL map=%s hero=%d reason=expected-KLADWTWN-and-loaded-hero\n",
                gMapHeader.name, gDude != nullptr ? gDude->tile : -1);
            fflush(stdout);
            gDialogFixtureFinished = true;
            _game_user_wants_to_quit = GAME_QUIT_REQUEST_EXIT;
            return;
        }

        Object* speaker = nullptr;
        int talkResult = -3;
        Object* candidate = objectFindFirstAtElevation(gElevation);
        while (candidate != nullptr) {
            if (candidate != gDude && candidate->sid != -1
                && FrmId(candidate).objectType() == OBJ_TYPE_CRITTER) {
                Script* script = nullptr;
                if (scriptGetScript(candidate->sid, &script) != -1 && script != nullptr) {
                    char scriptName[COMPAT_MAX_PATH] = {};
                    if (scriptsGetFileName(script->index, scriptName, sizeof(scriptName)) != -1) {
                        std::string baseName(scriptName);
                        const std::size_t slash = baseName.find_last_of("/\\");
                        if (slash != std::string::npos) baseName.erase(0, slash + 1);
                        const std::size_t extension = baseName.find_last_of('.');
                        if (extension != std::string::npos) baseName.resize(extension);
                        std::transform(baseName.begin(), baseName.end(), baseName.begin(),
                            [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
                        if (baseName == "kcsulik") {
                            const int result = _action_can_talk_to(gDude, candidate);
                            if (speaker == nullptr || result == 0) {
                                speaker = candidate;
                                talkResult = result;
                                snprintf(gDialogFixtureScript, sizeof(gDialogFixtureScript), "%s", scriptName);
                            }
                            if (result == 0) break;
                        }
                    }
                }
            }
            candidate = objectFindNextAtElevation();
        }
        if (speaker == nullptr || talkResult != 0) {
            printf("DIALOG_FIXTURE FAIL map=%s script=%s hero=%d speaker=%d speaker_tile=%d elevation=%d talk_result=%d reason=missing-or-unreachable-speaker\n",
                gMapHeader.name, gDialogFixtureScript[0] != '\0' ? gDialogFixtureScript : "Kcsulik.int",
                gDude->tile, speaker != nullptr ? speaker->id : -1, speaker != nullptr ? speaker->tile : -1,
                speaker != nullptr ? speaker->elevation : gElevation, talkResult);
            fflush(stdout);
            gDialogFixtureFinished = true;
            _game_user_wants_to_quit = GAME_QUIT_REQUEST_EXIT;
            return;
        }

        Script* speakerScript = nullptr;
        if (scriptGetScript(speaker->sid, &speakerScript) == -1 || speakerScript == nullptr
            || scriptsGetFileName(speakerScript->index, gDialogFixtureScript, sizeof(gDialogFixtureScript)) == -1) {
            printf("DIALOG_FIXTURE FAIL map=%s hero=%d speaker=%d speaker_tile=%d elevation=%d reason=script-name-unavailable\n",
                gMapHeader.name, gDude->tile, speaker->id, speaker->tile, speaker->elevation);
            fflush(stdout);
            gDialogFixtureFinished = true;
            _game_user_wants_to_quit = GAME_QUIT_REQUEST_EXIT;
            return;
        }
        gDialogFixtureSpeakerId = speaker->id;
        gDialogFixtureSpeakerTile = speaker->tile;
        gDialogFixtureSpeakerElevation = speaker->elevation;
        printf("DIALOG_FIXTURE START map=%s elevation=%d script=%s speaker=%d speaker_tile=%d hero=%d talk_result=%d\n",
            gMapHeader.name, gElevation, gDialogFixtureScript, gDialogFixtureSpeakerId,
            gDialogFixtureSpeakerTile, gDude->tile, talkResult);
        fflush(stdout);
        gameDialogEnter(speaker, 0);
        if (!gameDialogWindowActive() && !gDialogFixtureFinished) {
            printf("DIALOG_FIXTURE FAIL map=%s script=%s speaker=%d speaker_tile=%d elevation=%d hero=%d reason=dialog-window-did-not-open\n",
                gMapHeader.name, gDialogFixtureScript, gDialogFixtureSpeakerId,
                gDialogFixtureSpeakerTile, gDialogFixtureSpeakerElevation, gDude->tile);
            fflush(stdout);
            gDialogFixtureFinished = true;
            _game_user_wants_to_quit = GAME_QUIT_REQUEST_EXIT;
            return;
        }
    }
    // Map scripts set the light by the hour; a dev view holds its own.
    if (gDevAmbient >= 0 && gMapHeader.name[0] != '\0' && lightGetAmbientIntensity() != gDevAmbient) {
        lightSetAmbientIntensity(gDevAmbient, true);
    }
    // A dev view sets the hour once on the map; the sun snaps to it (021's
    // time jump), so morning, noon, sunset and night follow in a minute.
    if (gDevOpenDoors && !gDevOpenDoorsDone && gMapHeader.name[0] != '\0') {
        gDevOpenDoorsDone = true;
        for (Object* object = objectFindFirstAtElevation(gDude->elevation); object != nullptr;
             object = objectFindNextAtElevation()) {
            const ProtoId protoId = object;
            Proto* proto = nullptr;
            if (protoId.objectType() != OBJ_TYPE_SCENERY || protoGetProto(protoId, &proto) == -1
                || proto->scenery.type != SCENERY_TYPE_DOOR) {
                continue;
            }
            CacheEntry* handle = nullptr;
            Art* art = artLock(FrmId(object), &handle);
            const int frames = art != nullptr ? artGetFrameCount(art) : 0;
            if (handle != nullptr) artUnlock(handle);
            if (frames > 1) objectSetFrame(object, frames - 1, nullptr);
        }
    }
    if (gDevHour >= 0.0 && !gDevHourSet && gMapHeader.name[0] != '\0') {
        gameTimeSetTime(static_cast<unsigned int>(gDevHour * 36000.0) % 864000u);
        gDevHourSet = true;
    }
    if (gPickProbeClick[0] >= 0) {
        const bool edgeClick = gPickProbeOutsideClick;
        const int heroTileBefore = gDude->tile;
        const bool busyBefore = animationIsBusy(gDude) == -1;
        if (gPickProbeExitPending) {
            // The walk handler reads the live cursor, not just the event's
            // coordinates. Resample at dispatch after the intervening input.
            _mouse_set_position(gPickProbeClick[0], gPickProbeClick[1]);
            if (gStairsProbe) {
                const Object* pointed = gameMouseGetObjectUnderCursor(OBJ_TYPE_INVALID, true, gElevation);
                const bool matches = pointed != nullptr && pointed == selectedStairsObject();
                if (FILE* log = fopen(devLogPath("devprobe.log").c_str(), "a")) {
                    fprintf(log, "stairs use target: id=%d pid=%08x tile=%d at (%d,%d)\n",
                        pointed != nullptr ? pointed->id : -1,
                        pointed != nullptr ? static_cast<unsigned int>(pointed->pid) : 0,
                        pointed != nullptr ? pointed->tile : -1, gPickProbeClick[0], gPickProbeClick[1]);
                    if (!matches) {
                        fprintf(log, "stairs probe failed: use target changed before dispatch\n");
                    }
                    fclose(log);
                }
                if (!matches) {
                    gPickProbeClick[0] = gPickProbeClick[1] = -1;
                    finishPickProbe();
                    return;
                }
            }
        }
        _gmouse_handle_event(gPickProbeClick[0], gPickProbeClick[1], MOUSE_EVENT_LEFT_BUTTON_UP);
        if (gPickProbeExitPending) {
            if (FILE* log = fopen(devLogPath("devprobe.log").c_str(), "a")) {
                fprintf(log, "%s click dispatched: map=%s hero=%d->%d busy=%d->%d at (%d,%d)\n",
                    gStairsProbe ? "stairs" : "exit",
                    gMapHeader.name, heroTileBefore, gDude->tile, busyBefore, animationIsBusy(gDude) == -1,
                    gPickProbeClick[0], gPickProbeClick[1]);
                fclose(log);
            }
        }
        if (edgeClick) {
            if (FILE* log = fopen(devLogPath("devprobe.log").c_str(), "a")) {
                fprintf(log, "outside click: fresh=%d cursor=%d hero=%d->%d busy=%d->%d\n",
                    tileUnderMouse(gPickProbeClick[0], gPickProbeClick[1]),
                    gGameMouseHexCursor != nullptr ? gGameMouseHexCursor->tile : -1, heroTileBefore, gDude->tile,
                    busyBefore, animationIsBusy(gDude) == -1);
                fclose(log);
            }
            gPickProbeOutsideClick = false;
        }
        gPickProbeClick[0] = gPickProbeClick[1] = -1;
        if (FILE* log = fopen(devLogPath("devprobe.log").c_str(), "a")) {
            fprintf(log, "probe click: hero busy=%d tile=%d\n", animationIsBusy(gDude) == -1 ? 1 : 0, gDude->tile);
            fclose(log);
        }
    }
    if (gPickProbeExitPending) {
        gPickProbeExitWaitFrames++;
        // A world gate does not encode the local arrival. Wait until the game
        // has loaded a map before checking the independently specified target.
        const bool explicitArrival = gExitProbeDestination[0] != '\0' && gExitExpectedMap[0] != '\0';
        const bool loaded = mapGetLoadSerial() != gExitProbeLoadSerial;
        const bool tracksDestination = gExitProbeDestination[0] != '\0' || gStairsProbe;
        const char* target = explicitArrival ? gExitExpectedMap
            : gExitProbeDestination[0] != '\0' ? gExitProbeDestination
            : gStairsProbe && gStairsProbeDestination[0] != '\0' ? gStairsProbeDestination
            : gStairsProbe ? gExitProbeSource : "kladwtwn";
        const int expectedTile = explicitArrival ? gExitExpectedTile : tracksDestination ? gExitProbeTile : 25142;
        const int expectedElevation = explicitArrival ? gExitExpectedElevation
            : tracksDestination ? gExitProbeElevation : ELEVATION_FIRST;
        char actualMap[16];
        stripMapExtension(gMapHeader.name, actualMap, sizeof(actualMap));
        const bool expectedExit = explicitArrival
            ? loaded && compat_stricmp(actualMap, target) == 0
                && gDude->tile == expectedTile && gDude->elevation == expectedElevation
            : tracksDestination
                ? gMapHeader.index == gExitProbeMap && gDude->tile == expectedTile
                    && gDude->elevation == expectedElevation
                : strncmp(gMapHeader.name, "KLADWTWN.MAP", sizeof(gMapHeader.name)) == 0
                    && gMapHeader.index == 9 && gDude->tile == expectedTile && gDude->elevation == expectedElevation;
        const bool wrongExit = explicitArrival
            ? loaded && !expectedExit
            : tracksDestination
                ? gMapHeader.index != gExitProbeSourceMap && gMapHeader.index != gExitProbeMap
                : strcmp(gMapHeader.name, "KLADWTWN.MAP") == 0 && !expectedExit;
        if (expectedExit) {
            if (FILE* log = fopen(devLogPath("devprobe.log").c_str(), "a")) {
                fprintf(log, "%s transition passed: source=%s/%d exit=%d target=%s map=%s index=%d elevation=%d tile=%d after=%d frames load=%d\n",
                    gStairsProbe ? "stairs" : "exit",
                    gExitProbeDestination[0] != '\0' || gStairsProbe ? gExitProbeSource : "KLAMALL",
                    gExitProbeDestination[0] != '\0' || gStairsProbe ? gExitProbeSourceMap : 10,
                    gExitProbeDestination[0] != '\0' || gStairsProbe ? gExitProbeSourceTile : 28078,
                    target, gMapHeader.name, gMapHeader.index, gDude->elevation, gDude->tile, gPickProbeExitWaitFrames,
                    mapGetLoadSerial());
                fclose(log);
            }
            finishPickProbe();
        } else if (wrongExit) {
            if (FILE* log = fopen(devLogPath("devprobe.log").c_str(), "a")) {
                fprintf(log, "exit probe failed: wrong arrival map=%s index=%d elevation=%d tile=%d expected=%s/%d/e%d\n",
                    gMapHeader.name, gMapHeader.index, gDude->elevation, gDude->tile,
                    target, expectedTile, expectedElevation);
                fclose(log);
            }
            finishPickProbe();
        } else if (gPickProbeExitWaitFrames % 60 == 0) {
            if (FILE* log = fopen(devLogPath("devprobe.log").c_str(), "a")) {
                fprintf(log, "exit transition waiting: map=%s elevation=%d hero=%d busy=%d frames=%d\n",
                    gMapHeader.name, gDude->elevation, gDude->tile, animationIsBusy(gDude) == -1,
                    gPickProbeExitWaitFrames);
                fclose(log);
            }
        }
        if (gPickProbeExitPending && gPickProbeExitWaitFrames >= 1800) {
            if (FILE* log = fopen(devLogPath("devprobe.log").c_str(), "a")) {
                fprintf(log, "%s probe failed: exit transition timed out at map=%s elevation=%d hero=%d\n",
                    gStairsProbe ? "stairs" : "outside",
                    gMapHeader.name, gDude->elevation, gDude->tile);
                fclose(log);
            }
            finishPickProbe();
        }
    }
    if (scene::requestedView() != scene::View::Off && gStartupFloorPreviewFramesRemaining > 0) {
        gStartupFloorPreviewFramesRemaining--;
        if (gStartupFloorPreviewFramesRemaining == 0) {
            disableStaticFloorPreview("static preview returned to vanilla");
            printf("devtools: startup preview returned to vanilla after %d frames\n", gStartupFloorPreviewReturnAfter);
            const bool captured = takeSnapshot();
            printf("devtools: vanilla return snapshot %s: %s\n", captured ? "saved" : "failed", gStatus);
            fflush(stdout);
        }
    }
    if (gPendingElevation) {
        if (inBlockingGameState()) {
            static int blockedDiag = 0;
            if (blockedDiag++ % 300 == 0) {
                printf("devtools: pending map id %d blocked: combat=%d dialog=%d movie=%d map=%s elev=%d\n",
                    gPendingMapId, isInCombat() ? 1 : 0, _inDialog != 0 ? 1 : 0, _moviePlaying() != 0 ? 1 : 0,
                    gMapHeader.name, static_cast<int>(gElevation));
                fflush(stdout);
            }
            return;
        }
        if (static_cast<int>(gMapHeader.index) != gPendingMapId) {
            static int waitingDiag = 0;
            if (waitingDiag++ % 300 == 0) {
                printf("devtools: waiting for map id %d, the header has %d (%s)\n", gPendingMapId,
                    static_cast<int>(gMapHeader.index), gMapHeader.name);
                fflush(stdout);
            }
            return; // the requested map has not finished loading yet
        }

        gPendingElevation = false;
        if (gPendingElevationValue != static_cast<int>(gElevation)) {
            if (!elevationPresent(gPendingElevationValue)) {
                snprintf(gStatus, sizeof(gStatus), uiText("elevation %d absent on this map"),
                    gPendingElevationValue);
            } else if (applyElevationChange(gPendingElevationValue)) {
                gStartupTargetAwaitingFinal = true;
                snprintf(gStatus, sizeof(gStatus), uiText("moving to elevation %d"), gPendingElevationValue);
                return; // let the scheduled transition settle before preview activation
            } else {
                // Nothing standable on the target elevation: settle at what
                // loaded, the sidecar's map and elevation stay honest.
                printf("devtools: elevation %d unreachable on %s: %s\n", gPendingElevationValue, gMapHeader.name,
                    gStatus);
                fflush(stdout);
                gStartupTargetAwaitingFinal = false;
            }
        }
        if (!gStartupTargetAwaitingFinal) gStartupTargetSettled = true;
    }
    if (gStartupTargetAwaitingFinal) {
        if (static_cast<int>(gMapHeader.index) != gPendingMapId
            || static_cast<int>(gElevation) != gPendingElevationValue) {
            static int awaitDiag = 0;
            if (awaitDiag++ % 300 == 0) {
                printf("devtools: awaiting final map id %d e%d, the header has %d e%d (%s)\n", gPendingMapId,
                    gPendingElevationValue, static_cast<int>(gMapHeader.index), static_cast<int>(gElevation),
                    gMapHeader.name);
                fflush(stdout);
            }
            return;
        }
        gStartupTargetAwaitingFinal = false;
        gStartupTargetSettled = true;
    }

    if ((gStartupFloorPreviewRequested || gStartupWallPreviewRequested || gStartupHeroPreviewRequested || gStartupWalkPreviewRequested
            || gClassic || gCombatFixtureRequested || gSnapshotOncePending || gTourStep >= 0)
        && !gStartupFloorPreviewAttempted
        && !gPendingElevation && gMapHeader.name[0] != '\0' && !inBlockingGameState()) {
        if (gHeroTile >= 0) {
            // The engine's own move: roofs over the hero hide as when walking in.
            objectSetLocation(gDude, gHeroTile, gElevation, nullptr);
            // The move is instant: the egg carries no leftover scroll shift,
            // its mask stays glued to the hero's hex (as after a settled
            // scroll; the shift would displace it by the old scroll delta).
            gEgg->x = 0;
            gEgg->y = 0;
            gHeroTile = -1;
        }
        if (gViewTile >= 0 && !gViewTileApplied) {
            tileSetCenter(gViewTile, TILE_SET_CENTER_FLAG_IGNORE_SCROLL_RESTRICTIONS
                | TILE_SET_CENTER_FLAG_IGNORE_BOUNDS | TILE_SET_CENTER_REFRESH_WINDOW);
            // The renderer initializes at the new center instead of gliding
            // from an entrance or an intermediate map-load presentation.
            scene_renderer::setStaticCameraCenterTile(-1);
            gViewTileApplied = true;
        }
        if (stillSnapshotRequested()) {
            if (gDevCycleZero) {
                // 089 diagnostic: hold the range at what a color.pal restore
                // leaves behind - unmapped entries come back as zeros.
                unsigned char zeros[26 * 3] = {};
                _setSystemPaletteEntries(zeros, 229, 254);
                printf("devtools: cycling range 229-254 frozen at the palette-file zeros\n");
            } else if (gDevCyclePalette) {
                auto colors = snapshotCyclePalette();
                _setSystemPaletteEntries(colors.data(), 229, 254);
                printf("devtools: frozen cycling colors from cycle.cc rest phase\n");
            }
            colorCycleDisable();
        }
        gStartupFloorPreviewAttempted = true;
        if (!startMuzzleFixture(gViewTile >= 0 ? gViewTile : gCenterTile,static_cast<int>(gElevation))
            || !startWeaponEffectFixture(gViewTile >= 0 ? gViewTile : gCenterTile, static_cast<int>(gElevation))) {
            gSnapshotOncePending = false;
            _game_user_wants_to_quit = GAME_QUIT_REQUEST_EXIT;
            return;
        }
        const bool withWalls = gStartupWallPreviewRequested || gStartupHeroPreviewRequested || gStartupWalkPreviewRequested;
        const bool withHero = gStartupHeroPreviewRequested || gStartupWalkPreviewRequested;
        const bool explicitPreview = gStartupFloorPreviewRequested || gStartupWallPreviewRequested
            || gStartupHeroPreviewRequested || gStartupWalkPreviewRequested;
        const bool started = gClassic || !explicitPreview || enableStaticPreview(withWalls, withHero);
        if (started) {
            gStartupFloorPreviewFramesRemaining = gStartupFloorPreviewReturnAfter;
        }
        if (!started && gSnapshotOncePending && scene::enabled()) {
            gSnapshotOncePending = false;
            printf("devtools: one-shot preview snapshot skipped: preview did not start\n");
            fflush(stdout);
        }
    }

    // --dev-map-tour: a snapshot where the startup landed, then one on each
    // listed map elevation in turn, all in this process.
    if (gTourStep >= 0 && gStartupFloorPreviewAttempted && !gPendingElevation
        && !scene_renderer::waitPlaneActive()) {
        bool arrived = gTourStep == 0;
        if (!arrived) {
            char base[64];
            stripMapExtension(gMapHeader.name, base, sizeof(base));
            const TourStop& stop = gTour[gTourStep - 1];
            arrived = compat_stricmp(base, stop.map.c_str()) == 0 && static_cast<int>(gElevation) == stop.elevation;
        }
        // A stop the game cannot reach (no free hex on an unused elevation) is
        // snapshotted where the game is, and the tour goes on.
        gTourFrames++;
        if (arrived && gTourFrames == 1 && gTourStep > 0 && gTour[gTourStep - 1].viewTile >= 0) {
            const TourStop& stop = gTour[gTourStep - 1];
            if (gFlying) stopFlying("", true);
            tileSetCenter(stop.viewTile, TILE_SET_CENTER_FLAG_IGNORE_SCROLL_RESTRICTIONS
                | TILE_SET_CENTER_FLAG_IGNORE_BOUNDS | TILE_SET_CENTER_REFRESH_WINDOW);
            scene_renderer::setStaticCameraCenterTile(-1);
            if (stop.solo >= 0) scene_renderer::resoloStaticWalls(stop.viewTile, stop.solo);
        }
        // A batch view: the fly camera takes off once the view has settled.
        if (arrived && gTourFrames == 15 && gTourStep > 0 && !std::isnan(gTour[gTourStep - 1].turn)) {
            const TourStop& stop = gTour[gTourStep - 1];
            startFlying(false);
            if (gFlying) circleFlight(stop.turn == 0.0 ? 0.01 : stop.turn, -1.0, stop.distance);
        }
        const bool ready = arrived && gTourFrames >= 30 && !inBlockingGameState();
        // A map whose enter script sits in combat, a dialog or a movie would
        // hold the tour forever; snapshot where the game is and go on.
        const bool stuck = gTourFrames >= 600;
        if (ready || stuck) {
            gTourFrames = 0;
            if (stuck) {
                if (!arrived) {
                    const TourStop& stop = gTour[gTourStep - 1];
                    printf("devtools: map tour did not reach %s e%d: %s\n", stop.map.c_str(), stop.elevation, gStatus);
                } else {
                    printf("devtools: map tour blocked by the game state on %s e%d, snapshotting where the game is\n",
                        gMapHeader.name, gElevation);
                }
                fflush(stdout);
            }
            takeSnapshot();
            if (gTourStep < static_cast<int>(gTour.size())) {
                const TourStop& next = gTour[gTourStep++];
                char here[64];
                stripMapExtension(gMapHeader.name, here, sizeof(here));
                // Another view of this map elevation needs no transition.
                const bool sameMap = compat_stricmp(here, next.map.c_str()) == 0 && static_cast<int>(gElevation) == next.elevation;
                if (!sameMap && !requestMapChange(next.map.c_str(), next.elevation)) {
                    // A stop the game cannot enter (an elevation without a
                    // free entrance hex, a locked map) does not kill the tour:
                    // the next frames snapshot where the game is and go on.
                    printf("devtools: map tour skipped %s e%d: %s\n", next.map.c_str(), next.elevation, gStatus);
                    fflush(stdout);
                }
            } else {
                gTourStep = -1;
            }
        }
    }
}

bool preferencesSnapshotRequested()
{
    return gPreferencesSnapshotActive;
}

bool preferencesSnapshotAtBottom()
{
    return gPreferencesSnapshotBottom;
}

const char* preferencesSnapshotDropdown()
{
    return gPreferencesSnapshotDropdown.c_str();
}

bool suppressInitialSceneEnable()
{
    return gClassic || gStartupFloorPreviewRequested || gStartupWallPreviewRequested
        || gStartupHeroPreviewRequested || gStartupWalkPreviewRequested;
}

bool sceneStartupReady()
{
    return !gEnabled || ((gStartupMap[0] == '\0' || gStartupApplied)
        && gStartupTargetSettled && !gPendingElevation && !gStartupTargetAwaitingFinal);
}

void applyStartupTarget()
{
    if (gStartupApplied || !gEnabled) {
        return;
    }
    if (gStartupMap[0] != '\0') {
        // A new game opens on a movie (089: the --dev-map travel never fired
        // and every non-default-map startup sat in 2D). Refusals stay
        // retriable: the target applies on the first clear frame instead.
        bool accepted = requestMapChange(gStartupMap, gStartupElevation);
        printf("devtools: startup target %s e%d accepted=%d blocking=%d\n", gStartupMap, gStartupElevation,
            accepted ? 1 : 0, inBlockingGameState() ? 1 : 0);
        fflush(stdout);
        if (!accepted) {
            return;
        }
        gStartupTargetSettled = false;
        gStartupTargetAwaitingFinal = true;
    }
    gStartupApplied = true;
}

bool requestMapChange(const char* mapFileName, int elevation)
{
    if (inBlockingGameState()) {
        setStatus("refused: combat/dialog/movie");
        return false;
    }

    char base[64];
    stripMapExtension(mapFileName, base, sizeof(base));

    // Map id -> file name via the worldmap registry; ids are 1-based.
    int mapId = -1;
    for (int id = 1; id <= 999; id++) {
        char name[64];
        if (wmMapIdxToName(static_cast<Map>(id), name, sizeof(name)) == 0) {
            char stripped[64];
            stripMapExtension(name, stripped, sizeof(stripped));
            if (compat_stricmp(stripped, base) == 0) {
                mapId = id;
                break;
            }
        }
    }

    if (mapId == -1) {
        snprintf(gStatus, sizeof(gStatus), uiText("no such map: %s"), base);
        printf("devtools: requestMapChange %s: not in the worldmap registry\n", base);
        if (gClockLadder && gClassic && gStartupMap[0] != '\0'
            && compat_stricmp(base, gStartupMap) == 0) {
            printf("CLOCK_LADDER FAIL mode=classic reason=requested-map-not-in-registry map=%s elevation=%d\n",
                base, gStartupElevation);
            gClockLadder = false;
        }
        fflush(stdout);
        return false;
    }

    if (elevation < 0 || elevation >= ELEVATION_COUNT) {
        snprintf(gStatus, sizeof(gStatus), uiText("no such elevation: %d"), elevation);
        return false;
    }

    bool sameMap = static_cast<int>(gMapHeader.index) == mapId;
    gPendingElevation = false;

    if (sameMap) {
        // Elevation change within one map: presence is known from the
        // current header - refuse up front when absent.
        if (elevation != static_cast<int>(gElevation) && !elevationPresent(elevation)) {
            snprintf(gStatus, sizeof(gStatus), uiText("elevation %d absent on %s"), elevation, base);
            return false;
        }
        if (!applyElevationChange(elevation)) {
            return false;
        }
        gPendingMapId = mapId;
        gPendingElevationValue = elevation;
        if (elevation == static_cast<int>(gElevation)) {
            setStatus("already on this elevation");
        } else {
            snprintf(gStatus, sizeof(gStatus), uiText("moving to elevation %d"), elevation);
        }
        return true;
    }

    // Different map: verify the requested elevation exists on the TARGET
    // map before leaving the current one (reading the map header from the
    // game resources). The follow-up correction below stays as a backstop.
    int probe = probeTargetElevation(base, elevation);
    if (probe == 1) {
        snprintf(gStatus, sizeof(gStatus), uiText("elevation %d absent on %s"), elevation, base);
        return false;
    }
    if (probe == -1) {
        // Unknown - stay on the current map instead of guessing.
        snprintf(gStatus, sizeof(gStatus), uiText("cannot read map header: %s"), base);
        return false;
    }

    // Load through the entrance (tile = -1).
    MapTransition transition;
    transition.map = static_cast<Map>(mapId);
    transition.elevation = static_cast<MapElevation>(elevation);
    transition.tile = -1;
    transition.rotation = static_cast<Rotation>(-1);

    if (mapSetTransition(&transition) == -1) {
        setStatus("transition rejected");
        return false;
    }

    gPendingElevation = true;
    gPendingMapId = mapId;
    gPendingElevationValue = elevation;
    snprintf(gStatus, sizeof(gStatus), uiText("traveling to %s e%d"), base, elevation);
    return true;
}

bool panelOpen()
{
    return gEnabled && gPanelOpen;
}

bool staticWalkPreviewActive()
{
    return gEnabled && gStartupWalkPreviewRequested && scene::activeView() == scene::View::Full;
}

void finishPickProbe()
{
    if (FILE* log = fopen(devLogPath("devprobe.log").c_str(), "a")) {
        fprintf(log, "probe done: hero tile=%d busy=%d scene=%s\n", gDude->tile, animationIsBusy(gDude) == -1 ? 1 : 0,
            scene::availability());
        fclose(log);
    }
    gPickProbeExitPending = false;
    gPickProbeStage = 0;
    gStairsProbeObjectId = -1;
}

// The point must sit inside an object's hex on the scene's picture: the
// anchor alone round-trips to a neighbour (147, the KLAGRAZ exit), so a
// small scan takes the first offset the ground pick names the hex with.
static const int kHexScan[][2] = {
    {16, 8}, {0, 0}, {16, 0}, {16, 16}, {0, 8}, {32, 8},
    {16, -8}, {-16, 8}, {16, 24}, {24, 4}, {8, 4}, {24, 12},
};

bool findStairsUsePoint(Object* stairs, int* mouseX, int* mouseY)
{
    FrmImage art;
    if (!art.lock(FrmId(stairs), stairs->frame, stairs->rotation) || art.getData() == nullptr) return false;

    double origin[2];
    scene_renderer::gameViewTilePixel(stairs->tile, origin);
    origin[0] += stairs->x + art.getXOffset() - art.getWidth() / 2;
    origin[1] += stairs->y + art.getYOffset() - art.getHeight() + 1;
    const int width = art.getWidth();
    const int height = art.getHeight();
    const int stepX = std::max(1, width / 12);
    const int stepY = std::max(1, height / 12);
    // A ladder's ground hex can pick unrelated scenery. Sample its visible
    // art and use the same unfiltered object pick as the arrow click.
    for (int y = stepY / 2; y < height; y += stepY) {
        for (int x = stepX / 2; x < width; x += stepX) {
            if (art.getData()[y * width + x] == 0) continue;
            double screenX, screenY;
            if (!scene_renderer::staticScreenFromGamePixel(origin[0] + x, origin[1] + y, &screenX, &screenY)) continue;
            const int cx = static_cast<int>(screenX);
            const int cy = static_cast<int>(screenY);
            if (windowGetAtPoint(cx, cy) != gIsoWindow || mapEdgeIsOverClippedArea(cx, cy)) continue;
            Object* pointed = nullptr;
            if (scene::pickObject(cx, cy, OBJ_TYPE_INVALID, true, &pointed) && pointed == stairs) {
                *mouseX = cx;
                *mouseY = cy;
                return true;
            }
        }
    }
    return false;
}

// --dev-pick-probe, one step per presented frame of the scene.
void runPickProbe()
{
    static int probeX = -1;
    static int probeY = -1;
    static int probeDistance = 1 << 30;
    const int stage = gPickProbeStage++;
    FILE* log = nullptr;
    auto note = [&](const char* format, auto... values) {
        if (log == nullptr) log = fopen(devLogPath("devprobe.log").c_str(), "a");
        if (log != nullptr) fprintf(log, format, values...);
    };
    if (stage == 30) {
        gPickProbeStartTile = gDude->tile;
        // The pointer a little above each critter's hex, as the scene shows it.
        int hits = 0, hidden = 0, misses = 0;
        const std::vector<scene::PickEntry> entries = scene::pickEntries();
        for (const scene::PickEntry& entry : entries) {
            Object* object = entry.object;
            if (object == gDude || FrmId(object).objectType() != OBJ_TYPE_CRITTER) continue;
            double pixel[2], x, y;
            scene_renderer::gameViewTilePixel(entry.tile, pixel);
            if (!scene_renderer::staticScreenFromGamePixel(pixel[0] + object->x, pixel[1] + object->y - 25.0, &x, &y)) continue;
            const int mx = static_cast<int>(x), my = static_cast<int>(y);
            if (mx < 0 || my < 0 || mx >= screenGetWidth() || my >= screenGetHeight() - 99) continue;
            Object* found = nullptr;
            scene::pickObject(mx, my, OBJ_TYPE_INVALID, true, &found);
            const char* verdict = found == object ? "hit" : found != nullptr ? "hidden" : "miss";
            (found == object ? hits : found != nullptr ? hidden : misses)++;
            note("probe %s at (%d,%d) tile=%d: %s -> %s\n", objectGetName(object), mx, my, entry.tile, verdict,
                found != nullptr ? objectGetName(found) : "-");
            // The critter nearest the hero is the one clicked.
            const int distance = tileDistanceBetween(gDude->tile, entry.tile);
            if (found == object && distance < probeDistance) {
                probeX = mx;
                probeY = my;
                probeDistance = distance;
            }
        }
        note("probe critters: hit=%d hidden=%d miss=%d\n", hits, hidden, misses);
        // The hex cursor first: the pointer on the floor beside the hero.
        double pixel[2], x, y;
        scene_renderer::gameViewTilePixel(gDude->tile, pixel);
        if (scene_renderer::staticScreenFromGamePixel(pixel[0] + 96.0, pixel[1] + 24.0, &x, &y)) {
            _mouse_set_position(static_cast<int>(x), static_cast<int>(y));
            const int tile = tileUnderMouse(static_cast<int>(x), static_cast<int>(y));
            note("probe floor at (%d,%d): tile=%d\n", static_cast<int>(x), static_cast<int>(y), tile);
        }
    } else if (stage == 60) {
        takeSnapshot();
        if (probeX >= 0) {
            gameMouseSetMode(GAME_MOUSE_MODE_ARROW);
            _mouse_set_position(probeX, probeY);
        }
    } else if (stage == 110) {
        Object* found = nullptr;
        if (probeX >= 0) scene::pickObject(probeX, probeY, OBJ_TYPE_INVALID, true, &found);
        note("probe hover at (%d,%d): %s\n", probeX, probeY, found != nullptr ? objectGetName(found) : "-");
        takeSnapshot();
        // Then a walk: the pointer on a floor hex a few steps from the hero.
        gameMouseSetMode(GAME_MOUSE_MODE_MOVE);
        double pixel[2], x, y;
        const int target = tileGetTileInDirection(gDude->tile, ROTATION_SE, 4);
        scene_renderer::gameViewTilePixel(target, pixel);
        if (scene_renderer::staticScreenFromGamePixel(pixel[0], pixel[1], &x, &y)) {
            probeX = static_cast<int>(x);
            probeY = static_cast<int>(y);
            _mouse_set_position(probeX, probeY);
        }
        note("probe walk target tile=%d at (%d,%d)\n", target, probeX, probeY);
    } else if (stage == 115) {
        // A left click there, once the game has moved its hex cursor; the
        // game loop takes it (update()), as it takes the player's clicks.
        note("probe click: hex cursor tile=%d\n", gGameMouseHexCursor != nullptr ? gGameMouseHexCursor->tile : -1);
        gPickProbeClick[0] = probeX;
        gPickProbeClick[1] = probeY;
    } else if (stage == 200) {
        note("probe after click (frame %d): hero busy=%d tile=%d\n", stage, animationIsBusy(gDude) == -1 ? 1 : 0, gDude->tile);
    } else if (stage == 400) {
        note("probe after click (frame %d): hero busy=%d tile=%d\n", stage, animationIsBusy(gDude) == -1 ? 1 : 0, gDude->tile);
        if (animationIsBusy(gDude) == -1) {
            gPickProbeStage = 400;
            if (log != nullptr) fclose(log);
            return;
        }
        if (gDude->tile == gPickProbeStartTile) {
            note("outside probe failed: inside move did not move hero\n");
            finishPickProbe();
            if (log != nullptr) fclose(log);
            return;
        }
        note("inside movement control passed: hero=%d->%d\n", gPickProbeStartTile, gDude->tile);
        gameMouseSetMode(GAME_MOUSE_MODE_MOVE);
        for (int direction = ROTATION_FIRST; direction <= ROTATION_LAST; direction++) {
            const int target = tileGetTileInDirection(gDude->tile, static_cast<Rotation>(direction), 1);
            if (target < 0 || _make_path(gDude, gDude->tile, target, nullptr, 1) <= 0) continue;
            double pixel[2], x, y;
            scene_renderer::gameViewTilePixel(target, pixel);
            if (!scene_renderer::staticScreenFromGamePixel(pixel[0], pixel[1], &x, &y)) continue;
            probeX = static_cast<int>(x);
            probeY = static_cast<int>(y);
            if (tileUnderMouse(probeX, probeY) == target) {
                gPickProbeEdgeTarget = target;
                break;
            }
        }
        _mouse_set_position(probeX, probeY);
        note("outside probe target=%d hero=%d\n", gPickProbeEdgeTarget, gDude->tile);
        if (gPickProbeEdgeTarget < 0) {
            finishPickProbe();
            if (log != nullptr) fclose(log);
            return;
        }
    } else if (stage == 401) {
        if (tileUnderMouse(probeX, probeY) != gPickProbeEdgeTarget || gGameMouseHexCursor == nullptr
            || gGameMouseHexCursor->tile != gPickProbeEdgeTarget) {
            note("outside probe failed: valid target not primed\n");
            finishPickProbe();
        } else {
            Rect area = {}, viewport = {};
            const int hasArea = mapEdgeComputeVisibleArea(gElevation, &area) && windowGetRect(gIsoWindow, &viewport) == 0;
            if (hasArea) {
                const int minX = viewport.left + 2, maxX = viewport.right - 3;
                const int minY = viewport.top + 2, maxY = viewport.bottom - 3;
                const int mx = std::clamp((area.left + area.right) / 2, minX, maxX);
                const int my = std::clamp((area.top + area.bottom) / 2, minY, maxY);
                const int xs[] = { std::clamp(area.left - 2, minX, maxX), std::clamp(area.right + 2, minX, maxX), mx, mx };
                const int ys[] = { my, my, std::clamp(area.top - 2, minY, maxY), std::clamp(area.bottom + 2, minY, maxY) };
                for (int i = 0; i < 4 && gPickProbeOutsideX < 0; i++) {
                    if (windowGetAtPoint(xs[i], ys[i]) == gIsoWindow && tileUnderMouse(xs[i], ys[i]) < 0) {
                        gPickProbeOutsideX = xs[i];
                        gPickProbeOutsideY = ys[i];
                    }
                }
            }
            if (gPickProbeOutsideX < 0) {
                note("outside probe failed: no candidate pick=-1\n");
                finishPickProbe();
            } else {
                gPickProbeOutsideHeroTile = gDude->tile;
                _mouse_set_position(gPickProbeOutsideX, gPickProbeOutsideY);
            }
        }
    } else if (stage == 402) {
        const int freshTile = tileUnderMouse(gPickProbeOutsideX, gPickProbeOutsideY);
        const int cursorTile = gGameMouseHexCursor != nullptr ? gGameMouseHexCursor->tile : -1;
        note("outside candidate pick=%d stale=%d hero=%d at (%d,%d)\n", freshTile, cursorTile, gDude->tile,
            gPickProbeOutsideX, gPickProbeOutsideY);
        if (freshTile < 0 && cursorTile == gPickProbeEdgeTarget && gDude->tile == gPickProbeOutsideHeroTile) {
            gPickProbeClick[0] = gPickProbeOutsideX;
            gPickProbeClick[1] = gPickProbeOutsideY;
            gPickProbeOutsideClick = true;
        } else {
            note("outside probe failed: stale target state changed\n");
            finishPickProbe();
        }
    } else if (stage == 430) {
        note("outside probe result: hero=%d expected=%d busy=%d\n", gDude->tile, gPickProbeOutsideHeroTile,
            animationIsBusy(gDude) == -1 ? 1 : 0);
        if (gDude->tile == gPickProbeOutsideHeroTile && animationIsBusy(gDude) != -1) {
            note("outside movement rejected\n");
        } else {
            note("outside probe failed: movement state changed\n");
            finishPickProbe();
        }
    } else if (stage == 500 && gExitProbeDestination[0] != '\0') {
        // Let scripted entry motion finish before repositioning the hero.
        if (animationIsBusy(gDude) == -1) {
            gPickProbeStage = stage;
            return;
        }
        // An exit grid does not block movement. Standing on a neighboring
        // grid would trigger a transition before this probe can take a step.
        std::bitset<HEX_GRID_SIZE> exitTiles;
        for (Object* grid = objectFindFirstAtElevation(gElevation); grid != nullptr;
             grid = objectFindNextAtElevation()) {
            if (hexGridTileIsValid(grid->tile) && isExitGridProtoId(ProtoId(grid->pid))) {
                exitTiles.set(grid->tile);
            }
        }
        Object* chosen = nullptr;
        int approachTile = -1;
        int chosenDistance = 1 << 30;
        // A world gate opens the world map, not the current area's town map.
        const bool worldDest = compat_stricmp(gExitProbeDestination, "world") == 0;
        if (worldDest && gExitExpectedMap[0] == '\0') {
            note("exit probe failed: world requires --dev-exit-expected=map:elevation:tile\n");
            finishPickProbe();
            if (log != nullptr) fclose(log);
            return;
        }
        for (Object* object = objectFindFirstAtElevation(gElevation); object != nullptr;
             object = objectFindNextAtElevation()) {
            if (!isExitGridProtoId(ProtoId(object->pid))) continue;
            if (worldDest) {
                if (object->data.misc.map != MAP_FIRST && object->data.misc.map != MAP_TRANSITION) continue;
                note("exit probe scan: world exit at %d miscMap=%d miscTile=%d miscElev=%d\n",
                    object->tile, object->data.misc.map, object->data.misc.tile,
                    static_cast<int>(object->data.misc.elevation));
            } else {
                char destination[64];
                if (wmMapIdxToName(static_cast<Map>(object->data.misc.map), destination, sizeof(destination)) != 0) {
                    continue;
                }
                char base[64];
                stripMapExtension(destination, base, sizeof(base));
                if (compat_stricmp(base, gExitProbeDestination) != 0) continue;
            }

            int nearTile = -1;
            for (int direction = ROTATION_FIRST; direction <= ROTATION_LAST; direction++) {
                const int candidate = tileGetTileInDirection(object->tile, static_cast<Rotation>(direction), 1);
                if (hexGridTileIsValid(candidate) && !exitTiles.test(candidate)
                    && elevationTileFree(candidate, gElevation)) {
                    nearTile = candidate;
                    break;
                }
            }
            if (nearTile < 0) continue;
            const int distance = tileDistanceBetween(gDude->tile, nearTile);
            if (distance < chosenDistance) {
                chosen = object;
                approachTile = nearTile;
                chosenDistance = distance;
            }
        }
        if (chosen == nullptr || approachTile < 0) {
            note("exit probe failed: no reachable %s exit grid on %s e%d\n",
                gExitProbeDestination, gMapHeader.name, gElevation);
            finishPickProbe();
        } else {
            gExitProbeMap = chosen->data.misc.map;
            gExitProbeTile = chosen->data.misc.tile;
            gExitProbeElevation = chosen->data.misc.elevation;
            gExitProbeSourceTile = chosen->tile;
            gExitProbeSourceMap = gMapHeader.index;
            stripMapExtension(gMapHeader.name, gExitProbeSource, sizeof(gExitProbeSource));
            objectSetLocation(gDude, approachTile, gElevation, nullptr);
            gEgg->x = 0;
            gEgg->y = 0;
            tileSetCenter(approachTile, TILE_SET_CENTER_FLAG_IGNORE_SCROLL_RESTRICTIONS
                | TILE_SET_CENTER_FLAG_IGNORE_BOUNDS | TILE_SET_CENTER_REFRESH_WINDOW);
            scene_renderer::setStaticCameraCenterTile(-1);
            note("exit probe placed: source=%s e%d from=%d exit=%d target=%s/%d/e%d approach=%d distance=%d\n",
                gExitProbeSource, gElevation, gPickProbeStartTile, gExitProbeSourceTile,
                gExitProbeDestination, gExitProbeTile, gExitProbeElevation, approachTile, chosenDistance);
        }
    } else if (stage == 501 && gExitProbeDestination[0] != '\0') {
        Object* exitGrid = nullptr;
        for (Object* object = objectFindFirstAtElevation(gElevation); object != nullptr;
             object = objectFindNextAtElevation()) {
            if (isExitGridProtoId(ProtoId(object->pid)) && object->tile == gExitProbeSourceTile
                && object->data.misc.map == gExitProbeMap) {
                exitGrid = object;
                break;
            }
        }
        double pixel[2], x = 0.0, y = 0.0;
        bool projected = exitGrid != nullptr;
        if (exitGrid == nullptr) {
            int grids = 0;
            for (Object* object = objectFindFirstAtElevation(gElevation); object != nullptr;
                 object = objectFindNextAtElevation()) {
                if (!isExitGridProtoId(ProtoId(object->pid))) continue;
                grids++;
                note("exit probe: grid seen tile=%d map=%d destElev=%d\n",
                    object->tile, static_cast<int>(object->data.misc.map), static_cast<int>(object->data.misc.elevation));
            }
            note("exit probe: stage 501 found no exit grid object at tile=%d map=%d elevation=%d grids=%d\n",
                gExitProbeSourceTile, gExitProbeMap, static_cast<int>(gElevation), grids);
        }
        // The point must sit inside the exit's hex on the scene's picture:
        // the anchor alone round-trips to a neighbour (147, the KLAGRAZ
        // exit), so a small scan takes the first offset the ground pick
        // names the exit's hex with.
        const bool gExitProbeScanDiag = std::getenv("F2CE_EXIT_PROBE_DIAG") != nullptr;
        if (projected) {
            scene_renderer::gameViewTilePixel(gExitProbeSourceTile, pixel);
            for (const auto& offset : kHexScan) {
                double sx = 0.0;
                double sy = 0.0;
                if (!scene_renderer::staticScreenFromGamePixel(pixel[0] + offset[0], pixel[1] + offset[1], &sx, &sy)) {
                    note("exit probe scan: offset=(%d,%d) projection failed\n", offset[0], offset[1]);
                    continue;
                }
                const int cx = static_cast<int>(sx);
                const int cy = static_cast<int>(sy);
                const int pickedTile = tileUnderMouse(cx, cy);
                if (windowGetAtPoint(cx, cy) != gIsoWindow) {
                    note("exit probe scan: offset=(%d,%d) point=(%d,%d) not the iso window\n", offset[0], offset[1], cx, cy);
                    continue;
                }
                if (pickedTile != gExitProbeSourceTile) {
                    note("exit probe scan: offset=(%d,%d) point=(%d,%d) tile=%d\n", offset[0], offset[1], cx, cy, pickedTile);
                    continue;
                }
                x = sx;
                y = sy;
                break;
            }
            projected = x > 0 && y > 0;
        }
        const int mx = projected ? static_cast<int>(x) : -1;
        const int my = projected ? static_cast<int>(y) : -1;
        const bool picked = projected && windowGetAtPoint(mx, my) == gIsoWindow
            && tileUnderMouse(mx, my) == gExitProbeSourceTile;
        if (!picked) {
            note("exit probe failed: grid not pickable source=%s exit=%d projected=%d at (%d,%d) isoWindow=%d pickedTile=%d\n",
                gExitProbeSource, gExitProbeSourceTile, projected ? 1 : 0, mx, my,
                windowGetAtPoint(mx, my) == gIsoWindow ? 1 : 0,
                tileUnderMouse(mx, my));
            finishPickProbe();
        } else {
            gameMouseSetMode(GAME_MOUSE_MODE_MOVE);
            _mouse_set_position(mx, my);
            gPickProbeClick[0] = mx;
            gPickProbeClick[1] = my;
            gExitProbeLoadSerial = mapGetLoadSerial();
            gPickProbeExitPending = true;
            gPickProbeExitWaitFrames = 0;
            note("exit probe queued: source=%s/%d dest=%s/%d/e%d at (%d,%d)\n",
                gExitProbeSource, gExitProbeSourceTile, gExitProbeDestination,
                gExitProbeTile, gExitProbeElevation, mx, my);
        }
    } else if (stage == 500 && gStairsProbe) {
        if (animationIsBusy(gDude) == -1) {
            gPickProbeStage = stage;
            return;
        }
        // An exit grid does not block movement. Standing on a neighboring
        // grid would trigger a transition before this probe can take a step.
        std::bitset<HEX_GRID_SIZE> exitTiles;
        for (Object* grid = objectFindFirstAtElevation(gElevation); grid != nullptr;
             grid = objectFindNextAtElevation()) {
            if (hexGridTileIsValid(grid->tile) && isExitGridProtoId(ProtoId(grid->pid))) {
                exitTiles.set(grid->tile);
            }
        }
        // The nearest stairs whose destination is another elevation of this
        // map. The stairs work through the normal use click: the hero walks
        // up to them and the engine's own useStairs moves them.
        Object* chosen = nullptr;
        int approachTile = -1;
        int chosenDistance = 1 << 30;
        int chosenBuiltTile = -1;
        int chosenDestinationMap = -1;
        int stairsSeen = 0, ladderUpSeen = 0, ladderDownSeen = 0, elevatorSeen = 0, otherSeen = 0;
        for (Object* object = objectFindFirstAtElevation(gElevation); object != nullptr;
             object = objectFindNextAtElevation()) {
            if (ProtoId(object).objectType() != OBJ_TYPE_SCENERY) continue;
            Proto* proto = nullptr;
            if (protoGetProto(ProtoId(object), &proto) == -1 || proto == nullptr) continue;
            if (proto->scenery.type == SCENERY_TYPE_STAIRS) {
                ++stairsSeen;
                note("stairs scan: stairs at %d destMap=%d destBuiltTile=%d\n", object->tile,
                    object->data.scenery.stairs.destinationMap, object->data.scenery.stairs.destinationBuiltTile);
            } else if (proto->scenery.type == SCENERY_TYPE_LADDER_UP) {
                ++ladderUpSeen;
                note("stairs scan: ladder up at %d destMap=%d destBuiltTile=%d\n", object->tile,
                    object->data.scenery.ladder.destinationMap, object->data.scenery.ladder.destinationBuiltTile);
            } else if (proto->scenery.type == SCENERY_TYPE_LADDER_DOWN) {
                ++ladderDownSeen;
                note("stairs scan: ladder down at %d destMap=%d destBuiltTile=%d\n", object->tile,
                    object->data.scenery.ladder.destinationMap, object->data.scenery.ladder.destinationBuiltTile);
            } else if (proto->scenery.type == SCENERY_TYPE_ELEVATOR) {
                ++elevatorSeen;
                note("stairs scan: elevator at %d\n", object->tile);
            } else {
                ++otherSeen;
            }
            int builtTile = -1;
            int destinationMap = -1;
            if (proto->scenery.type == SCENERY_TYPE_STAIRS) {
                builtTile = object->data.scenery.stairs.destinationBuiltTile;
                destinationMap = object->data.scenery.stairs.destinationMap;
            } else if (proto->scenery.type == SCENERY_TYPE_LADDER_UP || proto->scenery.type == SCENERY_TYPE_LADDER_DOWN) {
                builtTile = object->data.scenery.ladder.destinationBuiltTile;
                destinationMap = object->data.scenery.ladder.destinationMap;
            } else {
                continue;
            }
            if (builtTile == -1) continue;
            if (gStairsProbeRequestedTile >= 0 && object->tile != gStairsProbeRequestedTile) continue;
            const MapElevation destinationElevation = builtTileGetElevation(builtTile);
            if (gStairsProbeDestination[0] != '\0') {
                // Cross-map mode: any elevation, the destination map must be
                // the requested one (a Mall ladder lands on KLARATCV e0).
                if (destinationMap <= 0) continue;
                char destName[64];
                char stripped[64];
                if (wmMapIdxToName(static_cast<Map>(destinationMap), destName, sizeof(destName)) != 0) continue;
                stripMapExtension(destName, stripped, sizeof(stripped));
                if (compat_stricmp(stripped, gStairsProbeDestination) != 0) continue;
            } else {
                if (destinationElevation == gElevation) continue;
                if (destinationMap > 0 && destinationMap != gMapHeader.index) continue;
            }
            int nearTile = -1;
            // The normal climb-up action always walks to the SE hex. A
            // scroll marker can limit the camera without blocking that use.
            const bool climbsUp = proto->scenery.type == SCENERY_TYPE_LADDER_UP;
            const int first = climbsUp ? ROTATION_SE : ROTATION_FIRST;
            const int last = climbsUp ? ROTATION_SE : ROTATION_LAST;
            for (int direction = first; direction <= last; direction++) {
                const int candidate = tileGetTileInDirection(object->tile, static_cast<Rotation>(direction), 1);
                if (hexGridTileIsValid(candidate) && !exitTiles.test(candidate)
                    && elevationTileFree(candidate, gElevation, climbsUp ? gDude : nullptr)) {
                    nearTile = candidate;
                    break;
                }
            }
            if (nearTile < 0) continue;
            const int distance = tileDistanceBetween(gDude->tile, nearTile);
            if (distance < chosenDistance) {
                chosen = object;
                approachTile = nearTile;
                chosenDistance = distance;
                chosenBuiltTile = builtTile;
                chosenDestinationMap = destinationMap;
            }
        }
        if (chosen == nullptr || approachTile < 0) {
            note("stairs probe failed: no reachable stairs on %s e%d dest=%s requestedTile=%d (stairs=%d ladderUp=%d ladderDown=%d elevator=%d otherScenery=%d)\n",
                gMapHeader.name, static_cast<int>(gElevation),
                gStairsProbeDestination[0] != '\0' ? gStairsProbeDestination : "(same-map elevation)",
                gStairsProbeRequestedTile, stairsSeen, ladderUpSeen, ladderDownSeen, elevatorSeen, otherSeen);
            finishPickProbe();
        } else {
            gExitProbeMap = gStairsProbeDestination[0] != '\0' ? chosenDestinationMap : gMapHeader.index;
            gExitProbeTile = builtTileGetTile(chosenBuiltTile);
            gExitProbeElevation = builtTileGetElevation(chosenBuiltTile);
            gExitProbeSourceMap = gMapHeader.index;
            gStairsProbeObjectId = chosen->id;
            gStairsProbeObjectPid = chosen->pid;
            gStairsProbeSourceElevation = gElevation;
            gExitProbeLoadSerial = mapGetLoadSerial();
            gExitProbeSourceTile = chosen->tile;
            stripMapExtension(gMapHeader.name, gExitProbeSource, sizeof(gExitProbeSource));
            note("stairs selected: source=%s/e%d/%d id=%d pid=%08x approach=%d dest=map%d/e%d/%d\n",
                gExitProbeSource, static_cast<int>(gElevation), gExitProbeSourceTile, chosen->id,
                static_cast<unsigned int>(chosen->pid), approachTile, gExitProbeMap,
                static_cast<int>(gExitProbeElevation), gExitProbeTile);
            objectSetLocation(gDude, approachTile, gElevation, nullptr);
            gEgg->x = 0;
            gEgg->y = 0;
            tileSetCenter(approachTile, TILE_SET_CENTER_FLAG_IGNORE_SCROLL_RESTRICTIONS
                | TILE_SET_CENTER_FLAG_IGNORE_BOUNDS | TILE_SET_CENTER_REFRESH_WINDOW);
            scene_renderer::setStaticCameraCenterTile(-1);
            // The projection and the click wait for the next tick: the scene
            // needs a frame around the new centre before a hex pick lands.
        }
    } else if (stage == 501 && gStairsProbe) {
        Object* stairs = selectedStairsObject();
        int mx, my;
        if (stairs == nullptr) {
            note("stairs probe failed: selected stairs=%d no longer present on source load and floor\n", gExitProbeSourceTile);
            finishPickProbe();
        } else if (!findStairsUsePoint(stairs, &mx, &my)) {
            note("stairs probe failed: no sampled point picked selected stairs=%d\n", gExitProbeSourceTile);
            finishPickProbe();
        } else {
            // An interactive object: the arrow lets the hover pick the
            // stairs action; the click then walks the hero up and uses.
            gameMouseSetMode(GAME_MOUSE_MODE_ARROW);
            _mouse_set_position(mx, my);
            gPickProbeClick[0] = mx;
            gPickProbeClick[1] = my;
            gPickProbeExitPending = true;
            gPickProbeExitWaitFrames = 0;
            note("stairs probe queued: source=%s/%d stairs=%d dest=map%d/e%d/%d at (%d,%d)\n",
                gExitProbeSource, gExitProbeSourceMap, gExitProbeSourceTile,
                gExitProbeMap, static_cast<int>(gExitProbeElevation), gExitProbeTile, mx, my);
        }
    } else if (stage == 500) {
        if (strcmp(gMapHeader.name, "KLAMALL.MAP") == 0) {
            constexpr int exitTile = 28078;
            Object* exitGrid = nullptr;
            for (Object* object = objectFindFirstAtLocation(gElevation, exitTile); object != nullptr;
                 object = objectFindNextAtLocation()) {
                if (isExitGridProtoId(ProtoId(object->pid))) {
                    exitGrid = object;
                    break;
                }
            }
            double pixel[2], x, y;
            const bool reachable = _make_path(gDude, gDude->tile, exitTile, nullptr, 1) > 0;
            scene_renderer::gameViewTilePixel(exitTile, pixel);
            const bool projected = scene_renderer::staticScreenFromGamePixel(pixel[0], pixel[1], &x, &y);
            const int mx = projected ? static_cast<int>(x) : -1;
            const int my = projected ? static_cast<int>(y) : -1;
            const bool picked = projected && windowGetAtPoint(mx, my) == gIsoWindow
                && tileUnderMouse(mx, my) == exitTile;
            if (exitGrid == nullptr || exitGrid->data.misc.map != 9 || exitGrid->data.misc.tile != 25142
                || exitGrid->data.misc.elevation != ELEVATION_FIRST || !reachable || !picked) {
                note("outside probe failed: exit not ready hero=%d target=%d grid=%d dest=%d/%d reachable=%d picked=%d\n",
                    gDude->tile, exitTile, exitGrid != nullptr, exitGrid != nullptr ? exitGrid->data.misc.map : -1,
                    exitGrid != nullptr ? exitGrid->data.misc.tile : -1, reachable, picked);
                finishPickProbe();
                if (log != nullptr) fclose(log);
                return;
            }
            gameMouseSetMode(GAME_MOUSE_MODE_MOVE);
            _mouse_set_position(mx, my);
            gPickProbeClick[0] = mx;
            gPickProbeClick[1] = my;
            gPickProbeExitPending = true;
            gPickProbeExitWaitFrames = 0;
            note("exit probe queued: map=%s elevation=%d hero=%d exit=%d dest=%d/%d/%d reachable=%d picked=%d at (%d,%d)\n",
                gMapHeader.name, gElevation, gDude->tile, exitTile, exitGrid->data.misc.map,
                exitGrid->data.misc.tile, exitGrid->data.misc.elevation, reachable, picked, mx, my);
            if (log != nullptr) fclose(log);
            return;
        }
        // Then talk: the pointer on the nearest critter the hero can talk to.
        Object* talker = nullptr;
        int talkerX = -1, talkerY = -1, nearest = 1 << 30;
        for (const scene::PickEntry& entry : scene::pickEntries()) {
            Object* object = entry.object;
            if (object == gDude || FrmId(object).objectType() != OBJ_TYPE_CRITTER || !_obj_action_can_talk_to(object)) continue;
            const KillType kind = critterGetKillType(object);
            if (kind != KILL_TYPE_MAN && kind != KILL_TYPE_WOMAN) continue; // brahmin only moo
            double pixel[2], x, y;
            scene_renderer::gameViewTilePixel(entry.tile, pixel);
            if (!scene_renderer::staticScreenFromGamePixel(pixel[0] + object->x, pixel[1] + object->y - 25.0, &x, &y)) continue;
            Object* found = nullptr;
            scene::pickObject(static_cast<int>(x), static_cast<int>(y), OBJ_TYPE_INVALID, true, &found);
            const int distance = tileDistanceBetween(gDude->tile, entry.tile);
            if (found == object && distance < nearest) {
                talker = object;
                talkerX = static_cast<int>(x);
                talkerY = static_cast<int>(y);
                nearest = distance;
            }
        }
        note("probe talk target: %s at (%d,%d)\n", talker != nullptr ? objectGetName(talker) : "-", talkerX, talkerY);
        if (talker != nullptr) {
            gameMouseSetMode(GAME_MOUSE_MODE_ARROW);
            _mouse_set_position(talkerX, talkerY);
            gPickProbeClick[0] = talkerX;
            gPickProbeClick[1] = talkerY;
        }
    } else if (stage >= 1200 && !gPickProbeExitPending) {
        finishPickProbe(); // the click led nowhere the scene leaves for
    }
    if (log != nullptr) fclose(log);
}

void scenePresented(const scene::RefreshResult& refreshed)
{
    if (scene_renderer::waitPlaneActive()) {
        observeTransitionFrame("3d-wait");
        return;
    }
    observeTransitionFrame("3d");
    if (!sceneStartupReady() && !(gCombatFixtureRequested && gStartupFloorPreviewAttempted && !gPendingElevation)) return;
    if (scene::activeView() != scene::View::Full) return;
    if (gCombatFixtureRequested && !gCombatFixtureIsClassic) runCombatFixtureFrame();
    // Frame rate of the 3D view, logged every two seconds: presented frames
    // per second and the share of each frame spent rebuilding live objects.
    static Uint64 windowStart = 0;
    static unsigned int windowFrames = 0;
    static double windowUpdateSeconds = 0.0;
    static double windowShadowSeconds = 0.0;
    const Uint64 now = SDL_GetPerformanceCounter();
    const double frequency = static_cast<double>(SDL_GetPerformanceFrequency());
    if (windowStart == 0) windowStart = now;
    windowFrames++;
    windowUpdateSeconds += refreshed.seconds;
    bool shadowRendered = false;
    double shadowSeconds = 0.0;
    scene_renderer::shadowFrameStats(&shadowRendered, &shadowSeconds);
    windowShadowSeconds += shadowSeconds;
    const double elapsed = static_cast<double>(now - windowStart) / frequency;
    if (elapsed >= 2.0) {
        // A file: the Windows build has no console to print to.
        if (FILE* log = fopen(devLogPath("devperf.log").c_str(), "a")) {
            fprintf(log, "3d fps=%.1f objects=%u update_ms=%.2f shadow=%s shadow_ms=%.2f\n",
                windowFrames / elapsed, scene_renderer::staticObjectCount(),
                windowUpdateSeconds * 1000.0 / windowFrames, shadowRendered ? "on" : "off",
                windowShadowSeconds * 1000.0 / windowFrames);
            fclose(log);
        }
        windowStart = now;
        windowFrames = 0;
        windowUpdateSeconds = 0.0;
    }
    if (refreshed.heroUpdated && gPickProbeStage > 0) {
        runPickProbe();
        return;
    }
    if (refreshed.heroUpdated && gDevCameraTurn != 0) {
        scene::setCameraTurnNow(gDevCameraTurn);
        gDevCameraTurn = 0;
        return; // the snapshot comes with a later frame, turned
    }
    if (refreshed.heroUpdated && gDevFly && !gFlying) {
        startFlying(false);
        const bool circles = gDevFlyTurn != 0.0 || gDevFlyPitch > 0.0 || gDevFlyDistance > 0.0;
        if (!circles) {
            gDevFly = false;
            if (gFlying && gDevFlyLift != 0.0) {
                gFly.eye[1] += static_cast<float>(gDevFlyLift);
                scene_renderer::setStaticFlyCamera(&gFly);
            }
        }
        return; // a circling snapshot comes once the fly camera's axes settle
    }
    if (gDevFly && gFlying) {
        // circleFlight declines to fly until the fly camera's forward points
        // at the ground, and right after takeoff the axes are still the game
        // camera's or unset (093: the same-frame call returned and the camera
        // stayed at the game's offset).  Give them up to 30 frames.
        float forward[3], right[3];
        scene_renderer::staticFlyCameraAxes(gFly, forward, right);
        if (forward[1] < -0.01f || ++gDevFlyCircleFrames >= 30) {
            gDevFlyCircleFrames = 0;
            gDevFly = false;
            circleFlight(gDevFlyTurn, gDevFlyPitch, gDevFlyDistance);
            if (gDevFlyLift != 0.0) {
                gFly.eye[1] += static_cast<float>(gDevFlyLift);
                scene_renderer::setStaticFlyCamera(&gFly);
            }
            return; // the snapshot comes with the next frame, from the air
        }
        return; // still settling
    }
    if (refreshed.heroUpdated && gSnapshotOncePending) {
        if (scene_renderer::perfHolding()) return;
        if (focusMuzzleFixture() || focusWeaponEffectFixture()) return;
        if ((gScrollProbeKey >= 0 && gScrollProbeStage < 2) || (gScrollEdgeDirection >= 0 && gScrollEdgeStage < 2)
            || (gFollowHeroProbe && gFollowHeroStage < 2) || (gWalkProbe && gWalkProbeStage < 2)) return;
        if (gClockLadder && gClockLadderStage < 0) {
            gameTimeSetTime(3u * 864000u + 22u * 36000u);
            scriptsExecMapUpdateProc();
            gClockLadderStage = 0;
            return; // let the scene redraw at 22:00
        }
        gSnapshotOncePending = false;
        const bool captured = takeSnapshot();
        if (captured && gClockLadder) {
            printf("CLOCK_LADDER stage=%d ticks=%u hour=%d ambient=%d daylight=%d sun=%f\n",
                gClockLadderStage, gameTimeGetTime(), gameTimeGetHour(), lightGetAmbientIntensity(),
                scene::sceneDaylight() ? 1 : 0, scene::currentSun().strength);
            const int steps[] = {4, 4, 3, 0};
            for (int i = 0; i < steps[gClockLadderStage]; ++i) handleKey(KEY_CTRL_T);
            if (++gClockLadderStage < 4) gSnapshotOncePending = true;
            else { gClockLadder = false; printf("CLOCK_LADDER PASS\n"); }
            fflush(stdout);
            return;
        }
        printf("devtools: one-shot hero preview snapshot %s: %s\n",
            captured ? "saved" : "failed", gStatus);
        fflush(stdout);
        if (captured && advanceMuzzleFixture()) { gSnapshotOncePending = true; return; }
        if (captured && gGlowLadderStep >= 0 && gGlowLadderStep < static_cast<int>(gGlowLevels.size())) {
            gDevGlowStrength = gGlowLevels[gGlowLadderStep];
            ++gGlowLadderStep;
            gBackgroundGlow = true;
            applyBackgroundGlow();
            gSnapshotOncePending = true;
        }
    }
}

void classicClockLadderFrame()
{
    if (!gClockLadder || !gClassic || gDude == nullptr || gMapHeader.name[0] == '\0'
        || !sceneStartupReady() || inBlockingGameState()) {
        return;
    }
    if (gStartupMap[0] != '\0') {
        char currentMap[64];
        stripMapExtension(gMapHeader.name, currentMap, sizeof(currentMap));
        if (compat_stricmp(currentMap, gStartupMap) != 0
            || static_cast<int>(gElevation) != gStartupElevation) {
            return;
        }
    }

    if (gClockLadderStage < 0) {
        gameTimeSetTime(3u * 864000u + 22u * 36000u);
        scriptsExecMapUpdateProc();
        gClockLadderStage = 0;
        gClassicClockLadderCapturePending = true;
        return;
    }
    if (!gClassicClockLadderCapturePending) return;

    gClassicClockLadderCapturePending = false;
    const bool captured = takeSnapshot();
    if (!captured) {
        printf("CLOCK_LADDER FAIL mode=classic stage=%d reason=%s\n", gClockLadderStage, gStatus);
        gClockLadder = false;
        fflush(stdout);
        return;
    }

    printf("CLOCK_LADDER stage=%d mode=classic ticks=%u hour=%d ambient=%d\n",
        gClockLadderStage, gameTimeGetTime(), gameTimeGetHour(), lightGetAmbientIntensity());
    const int steps[] = { 4, 4, 3, 0 };
    for (int i = 0; i < steps[gClockLadderStage]; i++) handleKey(KEY_CTRL_T);
    if (++gClockLadderStage < 4) {
        gClassicClockLadderCapturePending = true;
    } else {
        gClockLadder = false;
        printf("CLOCK_LADDER PASS mode=classic\n");
    }
    fflush(stdout);
}

static void runDialogFixtureFrame()
{
    if (gDialogFixtureRequested && gDialogFixtureStarted && !gDialogFixtureFinished
        && gameDialogWindowActive()) {
        int ownerIds[2] = { -1, -1 };
        int ownerCount = 0;
        int replyOwnerId = -1;
        int replyOwnerY = -2147483647;
        int runCount = 0;
        bool npcReplyVisible = false;
        int windowCount = 0;
        TextWindowSnapshot firstWindow;
        textCaptureGetWindowSnapshot(0, &firstWindow, &windowCount);
        for (int index = 0; index < windowCount; index++) {
            TextWindowSnapshot window;
            if (!textCaptureGetWindowSnapshot(index, &window, nullptr) || window.hidden || window.pixels == nullptr) {
                continue;
            }
            const scene::TextBufferId buffer = textCaptureBufferId(window.pixels);
            if (buffer == 0) continue;
            const std::vector<scene::TextRecord> records = scene::textCaptureSharpRecords(buffer);
            bool hasEligibleRun = false;
            for (const scene::TextRecord& record : records) {
                if (record.ownerWindow != window.id) continue;
                hasEligibleRun = true;
                if (window.width == 379 && window.height == 58 && !record.run.text.empty()) npcReplyVisible = true;
                runCount++;
            }
            if (hasEligibleRun) {
                if (window.y > replyOwnerY) {
                    replyOwnerY = window.y;
                    replyOwnerId = window.id;
                }
                if (ownerCount < 2) ownerIds[ownerCount++] = window.id;
            }
        }
        // A full-screen backdrop can present while the dialogue is still
        // being built. Old world text is not a completed dialogue fixture.
        if (ownerCount >= 2 && gameDialogGetOptionCount() > 0) {
            if (gDialogFixtureSynthetic) {
                const int optionCount = gameDialogGetOptionCount();
                const int lineHeight = fontGetLineHeight();
                const int linePitch = scene::sharpTextLinePitch(lineHeight, settings.scene3d.sharp_text);
                std::vector<GameDialogOptionLayout> layouts;
                layouts.reserve(optionCount);
                int wrappedOptions = 0;
                bool allOptionsLaidOut = true;
                for (int index = 0; index < optionCount; index++) {
                    GameDialogOptionLayout layout = {};
                    if (!gameDialogGetOptionLayout(index, &layout)) {
                        allOptionsLaidOut = false;
                        break;
                    }
                    if (layout.buttonRight <= layout.buttonLeft || layout.buttonBottom <= layout.buttonTop) {
                        allOptionsLaidOut = false;
                        break;
                    }
                    if (layout.textBottom - layout.textTop > linePitch + 1) wrappedOptions++;
                    layouts.push_back(layout);
                }
                if (allOptionsLaidOut && static_cast<int>(layouts.size()) != optionCount) allOptionsLaidOut = false;
                std::vector<int> firstLineY(optionCount, -1);
                std::vector<bool> observedOption(optionCount, false);
                bool observedWrappedLines = false;
                int optionWindowId = -1;
                for (int index = 0; index < windowCount; index++) {
                    TextWindowSnapshot window;
                    if (!textCaptureGetWindowSnapshot(index, &window, nullptr) || window.hidden || window.pixels == nullptr
                        || window.width != 393 || window.height != 117
                        || layouts.empty() || layouts[0].buttonLeft < window.x || layouts[0].buttonTop < window.y
                        || layouts[0].buttonRight > window.x + window.width
                        || layouts[0].buttonBottom > window.y + window.height) {
                        continue;
                    }
                    for (const GameDialogOptionLayout& layout : layouts) {
                        if (layout.buttonLeft < window.x || layout.buttonTop < window.y
                            || layout.buttonRight > window.x + window.width || layout.buttonBottom > window.y + window.height
                            || layout.textTop < 0 || layout.textBottom > window.height) allOptionsLaidOut = false;
                    }
                    optionWindowId = window.id;
                    const scene::TextBufferId buffer = textCaptureBufferId(window.pixels);
                    if (buffer == 0) continue;
                    const std::vector<scene::TextRecord> records = scene::textCaptureSharpRecords(buffer);
                    for (const scene::TextRecord& record : records) {
                        if (record.ownerWindow != window.id || record.run.text.empty()) continue;
                        for (int row = 0; row < static_cast<int>(layouts.size()); row++) {
                            if (record.run.y >= layouts[row].textTop && record.run.y < layouts[row].textBottom) {
                                observedOption[row] = true;
                                if (firstLineY[row] == -1) firstLineY[row] = record.run.y;
                                else if (firstLineY[row] != record.run.y
                                    && layouts[row].textBottom - layouts[row].textTop > linePitch + 1) observedWrappedLines = true;
                            }
                        }
                    }
                    break;
                }
                if (!allOptionsLaidOut) return;
                if (optionCount != 7 || optionWindowId < 0 || !npcReplyVisible
                        || std::find(observedOption.begin(), observedOption.end(), false) != observedOption.end()
                        || !observedWrappedLines || wrappedOptions == 0) {
                    printf("DIALOG_FIXTURE FAIL reason=synthetic-page-incomplete options=%d wrapped=%d option_window=%d runs=%zu npc=%d\n",
                        optionCount, wrappedOptions, optionWindowId, layouts.size(), npcReplyVisible ? 1 : 0);
                    fflush(stdout);
                    gDialogFixtureFinished = true;
                    return;
                }
                const bool captured = takeSnapshot();
                if (captured) {
                    printf("DIALOG_FIXTURE PASS map=%s elevation=%d script=%s speaker=%d speaker_tile=%d hero=%d answers=%zu wrapped_answers=%d\n",
                        gMapHeader.name, gDialogFixtureSpeakerElevation, gDialogFixtureScript,
                        gDialogFixtureSpeakerId, gDialogFixtureSpeakerTile, gDude != nullptr ? gDude->tile : -1,
                        layouts.size(), wrappedOptions);
                } else {
                    printf("DIALOG_FIXTURE FAIL reason=snapshot-failed status=%s\n", gStatus);
                }
                fflush(stdout);
                gDialogFixtureFinished = true;
                return;
            }
            if (gDialogLayoutCheckRequested) {
                const int optionCount = gameDialogGetOptionCount();
                const int lineHeight = fontGetLineHeight();
                std::vector<GameDialogOptionLayout> layouts;
                layouts.reserve(optionCount);
                int visibleOptions = 0;
                int textRows = 0;
                for (int index = 0; index < optionCount; index++) {
                    GameDialogOptionLayout layout = {};
                    if (gameDialogGetOptionLayout(index, &layout)) {
                        visibleOptions++;
                        textRows += std::max(1, (layout.textBottom - layout.textTop + lineHeight - 1) / lineHeight);
                        layouts.push_back(layout);
                    }
                }

                const int expectedOptionCount = 7;
                const int expectedTextRows = 8;
                const int requiredGroupGap = settings.scene3d.sharp_text ? 4 : 2;
                bool layoutValid = visibleOptions == expectedOptionCount && textRows == expectedTextRows;
                printf("DIALOG_LAYOUT_CHECK PLAN sharp_setting=%d options=%d visible=%d text_rows=%d line_height=%d required_group_gap=%d\n",
                    settings.scene3d.sharp_text ? 1 : 0, optionCount, visibleOptions, textRows, lineHeight, requiredGroupGap);
                for (std::size_t row = 0; row < layouts.size(); row++) {
                    const GameDialogOptionLayout& layout = layouts[row];
                    const int gapFromPrevious = row == 0 ? 0 : layout.textTop - layouts[row - 1].textBottom;
                    if (row > 0 && gapFromPrevious < requiredGroupGap) layoutValid = false;
                    if (layout.buttonRight <= layout.buttonLeft || layout.buttonBottom <= layout.buttonTop
                        || (row > 0 && layouts[row - 1].buttonBottom > layout.buttonTop)) {
                        layoutValid = false;
                    }
                    printf("DIALOG_LAYOUT_CHECK ROW index=%d text_top=%d text_bottom=%d button_left=%d button_top=%d button_right=%d button_bottom=%d gap_from_previous=%d\n",
                        layout.index, layout.textTop, layout.textBottom,
                        layout.buttonLeft, layout.buttonTop, layout.buttonRight, layout.buttonBottom, gapFromPrevious);
                }

                if (layoutValid) {
                    printf("DIALOG_LAYOUT_CHECK PASS geometry=non-overlapping buttons=%d text_rows=%d\n",
                        visibleOptions, textRows);
                } else {
                    printf("DIALOG_LAYOUT_CHECK FAIL geometry=invalid buttons=%d text_rows=%d\n",
                        visibleOptions, textRows);
                }
                fflush(stdout);
                gDialogLayoutCheckRequested = false;
                if (!layoutValid) {
                    gDialogFixtureFinished = true;
                    return;
                }
            }
            if (uiFixtureUsesDialogBarter()) {
                uiFixtureDialogReady(gDialogFixtureScript, gDialogFixtureSpeakerId,
                    gDialogFixtureSpeakerTile, runCount);
                return;
            }
            std::vector<std::string> currentReplyText;
            if (gDialogPageInspectRequested || gDialogCursorCheckRequested) {
                for (int index = 0; index < windowCount; index++) {
                    TextWindowSnapshot window;
                    if (!textCaptureGetWindowSnapshot(index, &window, nullptr) || window.hidden
                        || window.pixels == nullptr || window.id != replyOwnerId) {
                        continue;
                    }
                    const scene::TextBufferId buffer = textCaptureBufferId(window.pixels);
                    if (buffer == 0) continue;
                    const std::vector<scene::TextRecord> records = scene::textCaptureSharpRecords(buffer);
                    for (const scene::TextRecord& record : records) {
                        if (record.ownerWindow == window.id) currentReplyText.push_back(record.run.text);
                    }
                }
            }
            if (gDialogPageInspectRequested) {
                if (gDialogPageInspectStage == 0) {
                    gDialogPageInspectInitialText = currentReplyText;
                    gDialogPageInspectStage = 1;
                    printf("DIALOG_PAGE_INSPECT INPUT key=2 map=%s script=%s speaker=%d speaker_tile=%d hero=%d\n",
                        gMapHeader.name, gDialogFixtureScript, gDialogFixtureSpeakerId,
                        gDialogFixtureSpeakerTile, gDude != nullptr ? gDude->tile : -1);
                    fflush(stdout);
                    enqueueInputEvent(KEY_2);
                    return;
                }
                if (currentReplyText != gDialogPageInspectInitialText) {
                    const int offset = gameDialogGetReplyTextOffset();
                    std::size_t textBytes = 0;
                    for (const std::string& text : currentReplyText) textBytes += text.size();
                    printf("DIALOG_PAGE_INSPECT PASS map=%s script=%s speaker=%d speaker_tile=%d hero=%d reply_window=%d reply_y=%d reply_offset=%d runs=%zu text_bytes=%zu\n",
                        gMapHeader.name, gDialogFixtureScript, gDialogFixtureSpeakerId,
                        gDialogFixtureSpeakerTile, gDude != nullptr ? gDude->tile : -1, replyOwnerId, replyOwnerY,
                        offset, currentReplyText.size(), textBytes);
                    for (std::size_t index = 0; index < currentReplyText.size(); index++) {
                        printf("DIALOG_PAGE_INSPECT TEXT index=%zu bytes=%zu text=%s\n",
                            index, currentReplyText[index].size(), currentReplyText[index].c_str());
                    }
                    fflush(stdout);
                    gDialogFixtureFinished = true;
                    return;
                }
            }
            if (gDialogCursorCheckRequested) {
                auto failCursorCheck = [](const char* reason) {
                    scriptedInputSetExternalMouse(false);
                    printf("DIALOG_CURSOR_CHECK FAIL map=%s script=%s speaker=%d speaker_tile=%d hero=%d reason=%s\n",
                        gMapHeader.name, gDialogFixtureScript, gDialogFixtureSpeakerId,
                        gDialogFixtureSpeakerTile, gDude != nullptr ? gDude->tile : -1, reason);
                    fflush(stdout);
                    gDialogFixtureFinished = true;
                };
                if (gDialogCursorCheckStage == 0) {
                    gDialogCursorCheckStage = 1;
                    printf("DIALOG_CURSOR_CHECK INPUT action=hover-reply map=%s script=%s speaker=%d speaker_tile=%d hero=%d reply_window=%d reply_y=%d runs=%zu\n",
                        gMapHeader.name, gDialogFixtureScript, gDialogFixtureSpeakerId,
                        gDialogFixtureSpeakerTile, gDude != nullptr ? gDude->tile : -1,
                        replyOwnerId, replyOwnerY, currentReplyText.size());
                    fflush(stdout);
                    return;
                }

                const scene_renderer::PreparedSharpTextFrame& frame = scene_renderer::preparedSharpTextFrame();
                if (gDialogCursorCheckStage == 2) {
                    scriptedInputSetExternalMouse(false);
                    if (!frame.active || !frame.drawn || frame.overlay.pixels.empty()
                        || frame.width <= 0 || frame.height <= 0
                        || frame.overlay.width <= 0 || frame.overlay.height <= 0
                        || frame.overlay.pitch < frame.overlay.width * 4
                        || frame.overlay.width != static_cast<int>(gDialogCursorCheckOverlayBefore.size() / 4 / frame.overlay.height)) {
                        failCursorCheck("sharp-overlay-invalid-after-cursor-move");
                        return;
                    }
                    const scene::TextBufferId screenBuffer = gSdlSurface != nullptr && gSdlSurface->pixels != nullptr
                        ? textCaptureBufferId(gSdlSurface->pixels)
                        : 0;
                    const std::vector<scene::TextRecord> screenRecords = screenBuffer != 0
                        ? scene::textCaptureSharpRecords(screenBuffer)
                        : std::vector<scene::TextRecord>();
                    bool sameReplyRun = false;
                    for (const scene::TextRecord& record : screenRecords) {
                        if (record.ownerWindow == replyOwnerId && record.run.text == gDialogCursorCheckRecord.run.text) {
                            sameReplyRun = true;
                            break;
                        }
                    }
                    if (!sameReplyRun) {
                        failCursorCheck("reply-run-changed-after-cursor-move");
                        return;
                    }
                    auto alphaAt = [&](const std::vector<unsigned char>& pixels, int x, int y) {
                        const std::size_t offset = static_cast<std::size_t>(y) * frame.overlay.pitch + x * 4 + 3;
                        return offset < pixels.size() ? pixels[offset] : static_cast<unsigned char>(0);
                    };
                    const unsigned char targetBefore = alphaAt(gDialogCursorCheckOverlayBefore,
                        gDialogCursorCheckTargetPhysicalX, gDialogCursorCheckTargetPhysicalY);
                    const unsigned char targetAfter = alphaAt(frame.overlay.pixels,
                        gDialogCursorCheckTargetPhysicalX, gDialogCursorCheckTargetPhysicalY);
                    const unsigned char transparentBefore = alphaAt(gDialogCursorCheckOverlayBefore,
                        gDialogCursorCheckTransparentPhysicalX, gDialogCursorCheckTransparentPhysicalY);
                    const unsigned char transparentAfter = alphaAt(frame.overlay.pixels,
                        gDialogCursorCheckTransparentPhysicalX, gDialogCursorCheckTransparentPhysicalY);
                    unsigned int beforeInkPixels = 0;
                    unsigned int afterInkPixels = 0;
                    for (const scene::TextPixelCoverage& coverage : gDialogCursorCheckRecord.coverage) {
                        if (coverage.x < 0 || coverage.y < 0 || coverage.x >= frame.width || coverage.y >= frame.height) continue;
                        const int left = coverage.x * frame.overlay.width / frame.width;
                        const int top = coverage.y * frame.overlay.height / frame.height;
                        const int right = std::max(left + 1, (coverage.x + 1) * frame.overlay.width / frame.width);
                        const int bottom = std::max(top + 1, (coverage.y + 1) * frame.overlay.height / frame.height);
                        for (int y = top; y < bottom; y++) {
                            for (int x = left; x < right; x++) {
                                if (alphaAt(gDialogCursorCheckOverlayBefore, x, y) != 0) beforeInkPixels++;
                                if (alphaAt(frame.overlay.pixels, x, y) != 0) afterInkPixels++;
                            }
                        }
                    }
                    TextCursorSnapshot cursor = {};
                    if (!textCaptureGetCursorSnapshot(&cursor) || !cursor.visible || cursor.pixels == nullptr
                        || gDialogCursorCheckTargetLogicalX < cursor.x
                        || gDialogCursorCheckTargetLogicalY < cursor.y
                        || gDialogCursorCheckTargetLogicalX >= cursor.x + cursor.width
                        || gDialogCursorCheckTargetLogicalY >= cursor.y + cursor.height
                        || cursor.pixels[static_cast<std::size_t>(gDialogCursorCheckTargetLogicalY - cursor.y) * cursor.pitch
                            + gDialogCursorCheckTargetLogicalX - cursor.x] == cursor.transparentIndex
                        || gDialogCursorCheckTransparentLogicalX < cursor.x
                        || gDialogCursorCheckTransparentLogicalY < cursor.y
                        || gDialogCursorCheckTransparentLogicalX >= cursor.x + cursor.width
                        || gDialogCursorCheckTransparentLogicalY >= cursor.y + cursor.height
                        || cursor.pixels[static_cast<std::size_t>(gDialogCursorCheckTransparentLogicalY - cursor.y) * cursor.pitch
                            + gDialogCursorCheckTransparentLogicalX - cursor.x] != cursor.transparentIndex) {
                        printf("DIALOG_CURSOR_INPUT actual=%d,%d size=%d,%d pitch=%d visible=%d transparent_index=%u\n",
                            cursor.x, cursor.y, cursor.width, cursor.height, cursor.pitch,
                            cursor.visible ? 1 : 0, static_cast<unsigned>(cursor.transparentIndex));
                        failCursorCheck("engine-cursor-opaque-and-transparent-cells-mismatch");
                        return;
                    }
                    if (gSdlSurface == nullptr || gSdlSurface->pixels == nullptr
                        || gDialogCursorCheckTargetLogicalX < 0 || gDialogCursorCheckTargetLogicalY < 0
                        || gDialogCursorCheckTargetLogicalX >= gSdlSurface->w || gDialogCursorCheckTargetLogicalY >= gSdlSurface->h
                        || frame.originalIndices.empty() || frame.indexPitch < frame.width) {
                        failCursorCheck("cursor-index-frame-unavailable");
                        return;
                    }
                    const std::size_t indexedOffset = static_cast<std::size_t>(gDialogCursorCheckTargetLogicalY) * gSdlSurface->pitch
                        + gDialogCursorCheckTargetLogicalX;
                    const std::size_t preparedOffset = static_cast<std::size_t>(gDialogCursorCheckTargetLogicalY) * frame.indexPitch
                        + gDialogCursorCheckTargetLogicalX;
                    if (preparedOffset >= frame.originalIndices.size()
                        || static_cast<const unsigned char*>(gSdlSurface->pixels)[indexedOffset] != gDialogCursorCheckCursorIndex
                        || frame.originalIndices[preparedOffset] != gDialogCursorCheckCursorIndex) {
                        printf("DIALOG_CURSOR_INDEX live=%u prepared=%d expected=%u cached=%d\n",
                            static_cast<unsigned>(static_cast<const unsigned char*>(gSdlSurface->pixels)[indexedOffset]),
                            preparedOffset < frame.originalIndices.size() ? frame.originalIndices[preparedOffset] : -1,
                            static_cast<unsigned>(gDialogCursorCheckCursorIndex), frame.cached ? 1 : 0);
                        failCursorCheck("cursor-not-drawn-at-target-in-indexed-frame");
                        return;
                    }
                    // Hovering a reply changes its highlight, so non-cursor
                    // glyph alpha can change. The transparent cursor cell must
                    // still show ink; it need not preserve the previous alpha.
                    if (targetBefore == 0 || targetAfter != 0 || transparentBefore == 0
                        || transparentAfter == 0 || beforeInkPixels == 0 || afterInkPixels == 0) {
                        printf("DIALOG_CURSOR_CHECK FAIL map=%s script=%s speaker=%d reason=overlay-assertion opaque_alpha=%u->%u transparent_alpha=%u->%u before_ink=%u after_ink=%u\n",
                            gMapHeader.name, gDialogFixtureScript, gDialogFixtureSpeakerId,
                            targetBefore, targetAfter, transparentBefore, transparentAfter, beforeInkPixels, afterInkPixels);
                        fflush(stdout);
                        gDialogFixtureFinished = true;
                        return;
                    }
                    const bool captured = takeSnapshot();
                    if (!captured) {
                        failCursorCheck("cursor-snapshot-failed");
                        return;
                    }
                    if (gSdlTextureSurface == nullptr || gSdlTextureSurface->pixels == nullptr
                        || gDialogCursorCheckTargetLogicalX < 0 || gDialogCursorCheckTargetLogicalY < 0
                        || gDialogCursorCheckTargetLogicalX >= gSdlTextureSurface->w
                        || gDialogCursorCheckTargetLogicalY >= gSdlTextureSurface->h
                        || gSdlTextureSurface->format == nullptr
                        || gSdlTextureSurface->format->BytesPerPixel <= 0
                        || gSdlTextureSurface->format->BytesPerPixel > sizeof(Uint32)) {
                        failCursorCheck("cursor-png-source-pixel-unavailable");
                        return;
                    }
                    Uint32 rgbaPixel = 0;
                    const unsigned char* rgbaRow = static_cast<const unsigned char*>(gSdlTextureSurface->pixels)
                        + static_cast<std::size_t>(gDialogCursorCheckTargetLogicalY) * gSdlTextureSurface->pitch;
                    std::memcpy(&rgbaPixel, rgbaRow + static_cast<std::size_t>(gDialogCursorCheckTargetLogicalX)
                            * gSdlTextureSurface->format->BytesPerPixel,
                        gSdlTextureSurface->format->BytesPerPixel);
                    Uint8 actualRed = 0;
                    Uint8 actualGreen = 0;
                    Uint8 actualBlue = 0;
                    SDL_GetRGB(rgbaPixel, gSdlTextureSurface->format, &actualRed, &actualGreen, &actualBlue);
                    if (actualRed != gDialogCursorCheckCursorRed || actualGreen != gDialogCursorCheckCursorGreen
                        || actualBlue != gDialogCursorCheckCursorBlue) {
                        printf("DIALOG_CURSOR_CHECK FAIL map=%s script=%s reason=png-source-rgb-mismatch logical=%d,%d expected_rgb=%u,%u,%u actual_rgb=%u,%u,%u\n",
                            gMapHeader.name, gDialogFixtureScript, gDialogCursorCheckTargetLogicalX,
                            gDialogCursorCheckTargetLogicalY, gDialogCursorCheckCursorRed, gDialogCursorCheckCursorGreen,
                            gDialogCursorCheckCursorBlue, actualRed, actualGreen, actualBlue);
                        fflush(stdout);
                        gDialogFixtureFinished = true;
                        return;
                    }
                    constexpr char snapshotPrefix[] = "snapshot: ";
                    if (strncmp(gStatus, snapshotPrefix, sizeof(snapshotPrefix) - 1) != 0) {
                        failCursorCheck("cursor-snapshot-path-unavailable");
                        return;
                    }
                    printf("DIALOG_CURSOR_CHECK PASS map=%s script=%s speaker=%d speaker_tile=%d hero=%d reply_offset=%d reply_bytes=%zu reply_window=%d reply_y=%d opaque_logical=%d,%d opaque_physical=%d,%d transparent_logical=%d,%d transparent_physical=%d,%d cursor_index=%u expected_rgb=%u,%u,%u opaque_alpha=%u->%u transparent_alpha=%u->%u same_run_ink_pixels=%u->%u snapshot=%s\n",
                        gMapHeader.name, gDialogFixtureScript, gDialogFixtureSpeakerId,
                        gDialogFixtureSpeakerTile, gDude != nullptr ? gDude->tile : -1,
                        gameDialogGetReplyTextOffset(), gDialogCursorCheckRecord.run.text.size(), replyOwnerId, replyOwnerY,
                        gDialogCursorCheckTargetLogicalX, gDialogCursorCheckTargetLogicalY,
                        gDialogCursorCheckTargetPhysicalX, gDialogCursorCheckTargetPhysicalY,
                        gDialogCursorCheckTransparentLogicalX, gDialogCursorCheckTransparentLogicalY,
                        gDialogCursorCheckTransparentPhysicalX, gDialogCursorCheckTransparentPhysicalY,
                        gDialogCursorCheckCursorIndex,
                        gDialogCursorCheckCursorRed, gDialogCursorCheckCursorGreen, gDialogCursorCheckCursorBlue,
                        targetBefore, targetAfter, transparentBefore, transparentAfter, beforeInkPixels, afterInkPixels,
                        gStatus + sizeof(snapshotPrefix) - 1);
                    fflush(stdout);
                    gDialogFixtureFinished = true;
                    return;
                }
                if (!frame.active || !frame.drawn || frame.overlay.pixels.empty()
                    || frame.width <= 0 || frame.height <= 0
                    || frame.overlay.width <= 0 || frame.overlay.height <= 0
                    || frame.overlay.pitch < frame.overlay.width * 4) {
                    failCursorCheck("sharp-overlay-not-drawn");
                    return;
                }
                const scene::TextBufferId screenBuffer = gSdlSurface != nullptr && gSdlSurface->pixels != nullptr
                    ? textCaptureBufferId(gSdlSurface->pixels)
                    : 0;
                if (screenBuffer == 0) {
                    failCursorCheck("screen-text-buffer-unavailable");
                    return;
                }
                const std::vector<scene::TextRecord> screenRecords = scene::textCaptureSharpRecords(screenBuffer);
                const scene::TextRecord* replyRecord = nullptr;
                int screenOwnerRecords = 0;
                for (const scene::TextRecord& record : screenRecords) {
                    if (record.ownerWindow == replyOwnerId) screenOwnerRecords++;
                    if (record.ownerWindow == replyOwnerId && !record.run.text.empty() && !record.coverage.empty()) {
                        replyRecord = &record;
                        break;
                    }
                }
                if (replyRecord == nullptr) {
                    for (int index = 0; index < windowCount; index++) {
                        TextWindowSnapshot window;
                        if (!textCaptureGetWindowSnapshot(index, &window, nullptr) || window.id != replyOwnerId
                            || window.pixels == nullptr) continue;
                        const scene::TextBufferId ownerBuffer = textCaptureBufferId(window.pixels);
                        const std::vector<scene::TextRecord> ownerRecords = ownerBuffer != 0
                            ? scene::textCaptureSharpRecords(ownerBuffer)
                            : std::vector<scene::TextRecord>();
                        for (const scene::TextRecord& record : ownerRecords) {
                            printf("DIALOG_CURSOR_CHECK OWNER_RUN window=%d screen=%dx%d owner=%dx%d offset=%d,%d bounds=%d,%d,%d,%d coverage=%zu text=%s\\n",
                                replyOwnerId, gSdlSurface->w, gSdlSurface->h, window.width, window.height,
                                record.ownerOffsetX, record.ownerOffsetY, record.bounds.x, record.bounds.y,
                                record.bounds.width, record.bounds.height, record.coverage.size(), record.run.text.c_str());
                        }
                        break;
                    }
                    printf("DIALOG_CURSOR_CHECK SCREEN_RECORDS buffer=%llu total=%zu owner_matches=%d\\n",
                        static_cast<unsigned long long>(screenBuffer), screenRecords.size(), screenOwnerRecords);
                    fflush(stdout);
                    failCursorCheck("reply-run-not-present-on-screen");
                    return;
                }

                TextCursorSnapshot cursor = {};
                if (!textCaptureGetCursorSnapshot(&cursor) || !cursor.visible || cursor.pixels == nullptr
                    || cursor.width <= 0 || cursor.height <= 0 || cursor.pitch < cursor.width) {
                    failCursorCheck("engine-cursor-not-visible");
                    return;
                }
                int mouseX = 0;
                int mouseY = 0;
                mouseGetPosition(&mouseX, &mouseY);
                const int hotX = mouseX - cursor.x;
                const int hotY = mouseY - cursor.y;
                SDL_Palette* palette = gSdlSurface != nullptr && gSdlSurface->format != nullptr
                    ? gSdlSurface->format->palette
                    : nullptr;
                if (palette == nullptr || COLOR_GREEN >= palette->ncolors) {
                    failCursorCheck("cursor-palette-unavailable");
                    return;
                }
                const SDL_Color greenColor = palette->colors[COLOR_GREEN];
                int cursorPixelX = -1;
                int cursorPixelY = -1;
                for (int y = 0; y < cursor.height && cursorPixelY < 0; y++) {
                    for (int x = 0; x < cursor.width; x++) {
                        const unsigned char pixel = cursor.pixels[static_cast<std::size_t>(y) * cursor.pitch + x];
                        if (pixel == cursor.transparentIndex || pixel >= palette->ncolors) continue;
                        const SDL_Color color = palette->colors[pixel];
                        if (color.r == greenColor.r && color.g == greenColor.g && color.b == greenColor.b) continue;
                        cursorPixelX = x;
                        cursorPixelY = y;
                        break;
                    }
                }
                if (cursorPixelX < 0) {
                    failCursorCheck("engine-cursor-has-no-opaque-nongreen-pixels");
                    return;
                }
                gDialogCursorCheckCursorIndex = cursor.pixels[static_cast<std::size_t>(cursorPixelY) * cursor.pitch + cursorPixelX];
                const SDL_Color cursorColor = palette->colors[gDialogCursorCheckCursorIndex];
                gDialogCursorCheckCursorRed = cursorColor.r;
                gDialogCursorCheckCursorGreen = cursorColor.g;
                gDialogCursorCheckCursorBlue = cursorColor.b;

                int targetLogicalX = -1;
                int targetLogicalY = -1;
                int targetPhysicalX = -1;
                int targetPhysicalY = -1;
                int transparentLogicalX = -1;
                int transparentLogicalY = -1;
                int transparentPhysicalX = -1;
                int transparentPhysicalY = -1;
                struct InkPoint {
                    int logicalX;
                    int logicalY;
                    int physicalX;
                    int physicalY;
                };
                std::vector<InkPoint> inkPoints;
                for (const scene::TextPixelCoverage& coverage : replyRecord->coverage) {
                    if (coverage.x < 0 || coverage.y < 0 || coverage.x >= frame.width || coverage.y >= frame.height) continue;
                    const int left = coverage.x * frame.overlay.width / frame.width;
                    const int top = coverage.y * frame.overlay.height / frame.height;
                    const int right = std::max(left + 1, (coverage.x + 1) * frame.overlay.width / frame.width);
                    const int bottom = std::max(top + 1, (coverage.y + 1) * frame.overlay.height / frame.height);
                    for (int y = top; y < bottom; y++) {
                        for (int x = left; x < right; x++) {
                            const std::size_t offset = static_cast<std::size_t>(y) * frame.overlay.pitch + x * 4;
                            if (offset + 3 < frame.overlay.pixels.size() && frame.overlay.pixels[offset + 3] != 0) {
                                inkPoints.push_back({ coverage.x, coverage.y, x, y });
                                break;
                            }
                        }
                    }
                }
                for (const InkPoint& opaqueTarget : inkPoints) {
                    for (int cursorY = 0; cursorY < cursor.height && transparentPhysicalY < 0; cursorY++) {
                        for (int cursorX = 0; cursorX < cursor.width && transparentPhysicalY < 0; cursorX++) {
                            if (cursor.pixels[static_cast<std::size_t>(cursorY) * cursor.pitch + cursorX]
                                != cursor.transparentIndex) continue;
                            const int candidateX = opaqueTarget.logicalX + cursorX - cursorPixelX;
                            const int candidateY = opaqueTarget.logicalY + cursorY - cursorPixelY;
                            if (candidateX == opaqueTarget.logicalX && candidateY == opaqueTarget.logicalY) continue;
                            for (const InkPoint& transparentTarget : inkPoints) {
                                if (transparentTarget.logicalX != candidateX || transparentTarget.logicalY != candidateY) continue;
                                targetLogicalX = opaqueTarget.logicalX;
                                targetLogicalY = opaqueTarget.logicalY;
                                targetPhysicalX = opaqueTarget.physicalX;
                                targetPhysicalY = opaqueTarget.physicalY;
                                transparentLogicalX = transparentTarget.logicalX;
                                transparentLogicalY = transparentTarget.logicalY;
                                transparentPhysicalX = transparentTarget.physicalX;
                                transparentPhysicalY = transparentTarget.physicalY;
                                break;
                            }
                        }
                    }
                    if (transparentPhysicalY >= 0) break;
                }
                if (targetPhysicalY < 0 || transparentPhysicalY < 0) {
                    failCursorCheck("reply-has-no-opaque-and-transparent-cursor-ink-pair");
                    return;
                }

                gDialogCursorCheckTargetLogicalX = targetLogicalX;
                gDialogCursorCheckTargetLogicalY = targetLogicalY;
                gDialogCursorCheckTargetPhysicalX = targetPhysicalX;
                gDialogCursorCheckTargetPhysicalY = targetPhysicalY;
                gDialogCursorCheckTransparentLogicalX = transparentLogicalX;
                gDialogCursorCheckTransparentLogicalY = transparentLogicalY;
                gDialogCursorCheckTransparentPhysicalX = transparentPhysicalX;
                gDialogCursorCheckTransparentPhysicalY = transparentPhysicalY;
                gDialogCursorCheckRecord = *replyRecord;
                gDialogCursorCheckOverlayBefore = frame.overlay.pixels;
                gDialogCursorCheckCursorMoveInProgress = true;
                const int cursorX = targetLogicalX - cursorPixelX + hotX;
                const int cursorY = targetLogicalY - cursorPixelY + hotY;
                // The next input pump rereads absolute mouse state. Feed
                // the fixture's virtual device as well as moving the engine
                // cursor, so the host pointer cannot reset this probe.
                SDL_Event motion = {};
                motion.type = SDL_MOUSEMOTION;
                motion.motion.which = kScriptMouse;
                motion.motion.x = cursorX;
                motion.motion.y = cursorY;
                scriptedInputSetExternalMouse(true);
                scriptedInputObserveEvent(motion);
                mouseResetAbsoluteSensitivityTracking();
                mouseHideCursor();
                _mouse_set_position(cursorX, cursorY);
                mouseShowCursor();
                gDialogCursorCheckCursorMoveInProgress = false;
                TextCursorSnapshot movedCursor = {};
                if (!textCaptureGetCursorSnapshot(&movedCursor) || !movedCursor.visible || movedCursor.pixels == nullptr
                    || movedCursor.x + cursorPixelX != targetLogicalX
                    || movedCursor.y + cursorPixelY != targetLogicalY
                    || targetLogicalX < movedCursor.x || targetLogicalY < movedCursor.y
                    || targetLogicalX >= movedCursor.x + movedCursor.width
                    || targetLogicalY >= movedCursor.y + movedCursor.height
                    || movedCursor.pixels[static_cast<std::size_t>(targetLogicalY - movedCursor.y) * movedCursor.pitch
                        + targetLogicalX - movedCursor.x] == movedCursor.transparentIndex) {
                    failCursorCheck("engine-cursor-redraw-or-target-mismatch");
                    return;
                }
                gDialogCursorCheckStage = 2;
                printf("DIALOG_CURSOR_CHECK TARGET reply_bytes=%zu opaque_logical=%d,%d opaque_physical=%d,%d transparent_logical=%d,%d transparent_physical=%d,%d cursor_opaque_offset=%d,%d cursor_index=%u expected_rgb=%u,%u,%u reply_window=%d reply_y=%d\n",
                    replyRecord->run.text.size(), targetLogicalX, targetLogicalY,
                    targetPhysicalX, targetPhysicalY, transparentLogicalX, transparentLogicalY,
                    transparentPhysicalX, transparentPhysicalY, cursorPixelX, cursorPixelY, gDialogCursorCheckCursorIndex,
                    gDialogCursorCheckCursorRed, gDialogCursorCheckCursorGreen, gDialogCursorCheckCursorBlue,
                    replyOwnerId, replyOwnerY);
                fflush(stdout);
                return;
            }
            const bool captured = takeSnapshot();
            if (captured) {
                printf("DIALOG_FIXTURE PASS map=%s elevation=%d script=%s speaker=%d speaker_tile=%d hero=%d dialog_owners=%d,%d eligible_runs=%d\n",
                    gMapHeader.name, gDialogFixtureSpeakerElevation, gDialogFixtureScript,
                    gDialogFixtureSpeakerId, gDialogFixtureSpeakerTile, gDude != nullptr ? gDude->tile : -1,
                    ownerIds[0], ownerIds[1], runCount);
            } else {
                printf("DIALOG_FIXTURE FAIL map=%s script=%s speaker=%d speaker_tile=%d hero=%d reason=snapshot-failed status=%s\n",
                    gMapHeader.name, gDialogFixtureScript, gDialogFixtureSpeakerId,
                    gDialogFixtureSpeakerTile, gDude != nullptr ? gDude->tile : -1, gStatus);
            }
            fflush(stdout);
            gDialogFixtureFinished = true;
            return;
        }
    }
}

// Read the completed back buffer on the same path that swaps it to the window.
static void observeCacheBuildFrame(const char* mode)
{
    static const bool watch = SDL_getenv("F2CE_DEV_CACHE_BUILD_WATCH") != nullptr;
    if (!watch || !gEnabled || !sceneStartupReady() || mapIsTransitioning() || isoIsDisabled()
        || gameGetState() != GameState::Normal || GameMode::getCurrentGameMode() != GameMode::kNone
        || gMapHeader.name[0] == '\0') return;
    Rect mapWindow;
    if (windowGetRect(gIsoWindow, &mapWindow) != 0
        || windowGetAtPoint((mapWindow.left + mapWindow.right) / 2, (mapWindow.top + mapWindow.bottom) / 2) != gIsoWindow) {
        return;
    }

    static int lastLoad = -1;
    static int lastElevation = -1;
    static const char* lastMode = "";
    const int load = mapGetLoadSerial();
    const int elevation = static_cast<int>(gElevation);
    if (lastLoad == load && lastElevation == elevation && strcmp(lastMode, mode) == 0) return;
    lastLoad = load;
    lastElevation = elevation;
    lastMode = mode;

    char name[64] = "-";
    std::string error;
    bool captured = true;
    if (strcmp(mode, "2d") != 0) {
        snprintf(name, sizeof(name), "first-%s-%d-e%d.png", mode, load, elevation);
        captured = scene_renderer::capturePresentedFramePng(devLogPath(name), nullptr, nullptr, &error);
    }
    if (FILE* log = fopen(devLogPath("cache-build-frames.log").c_str(), "a")) {
        fprintf(log, "local-present mode=%s result=%s map=%s load=%d elevation=%d ticks=%u image=%s %s\n",
            mode, captured ? "pass" : "fail", gMapHeader.name, load, elevation, SDL_GetTicks(), name, error.c_str());
        fclose(log);
    }
}

void vanillaPresented()
{
    observeCacheBuildFrame("2d");
    observeTransitionFrame("2d");
    // The world map loops inside mapHandleTransition, where the main loop's
    // update() never runs: its presented frames pump a scene script instead.
    if (scriptedInputActive() && scriptedInputStarted()
        && (GameMode::getCurrentGameMode() & GameMode::kWorldmap) != GameMode::kNone) {
        scriptedInputPump();
        if (scriptedInputTakeSnapshotRequest()) takeSnapshot(true);
    }
    if (gClockLadder && gClassic) classicClockLadderFrame();
    if (gDialogCursorCheckCursorMoveInProgress) return;
    if (gCombatFixtureRequested && gCombatFixtureIsClassic) runCombatFixtureFrame();
    uiFixtureVanillaPresented();
    if (!gDialogFixtureSynthetic) runDialogFixtureFrame();
    if (!gSnapshotOncePending || !gEnabled || !sceneStartupReady() || !gStartupFloorPreviewAttempted
        || scene::activeView() != scene::View::Off) {
        return;
    }
    if ((gScrollProbeKey >= 0 && gScrollProbeStage < 2) || (gScrollEdgeDirection >= 0 && gScrollEdgeStage < 2)
            || (gFollowHeroProbe && gFollowHeroStage < 2) || (gWalkProbe && gWalkProbeStage < 2)) return;
    gSnapshotOncePending = false;
    const bool captured = takeSnapshot();
    printf("devtools: one-shot vanilla snapshot %s: %s\n", captured ? "saved" : "failed", gStatus);
    fflush(stdout);
}

void sceneOverlayPresented()
{
    uiFixtureScenePresented();
    if (!gDialogFixtureSynthetic) runDialogFixtureFrame();
}

void dialogFixtureBeforePresent()
{
    if (!gDialogFixtureSynthetic || !gDialogFixtureRequested || gDialogFixtureFinished) return;
    if (!scene_renderer::isActive()) {
        if (gameDialogWindowActive()) {
            printf("DIALOG_FIXTURE FAIL reason=presented-frame-capture-unavailable\n");
            fflush(stdout);
            gDialogFixtureFinished = true;
        }
        return;
    }
    gForceLiveSnapshot = true;
    runDialogFixtureFrame();
    gForceLiveSnapshot = false;
}

void sceneLiveFrameReady()
{
    if (scene_renderer::waitPlaneActive()) {
        observeCacheBuildFrame("wait");
        return;
    }
    observeCacheBuildFrame("3d");
    if (gTransitionLiveCapturePending) {
        // The back buffer holds the frame about to be shown: read it back.
        gTransitionLiveCapturePending = false;
        gForceLiveSnapshot = true;
        const bool captured = takeSnapshot();
        gForceLiveSnapshot = false;
        if (FILE* log = fopen(devLogPath("devtransitions.log").c_str(), "a")) {
            fprintf(log, "first-3d-frame-capture result=%s status=%s load=%d\n",
                captured ? "pass" : "fail", gStatus, mapGetLoadSerial());
            fclose(log);
        }
    }
    if (gScriptedModalSnapshotPending) {
        gScriptedModalSnapshotPending = false;
        gForceLiveSnapshot = true;
        takeSnapshot(true);
        gForceLiveSnapshot = false;
    }
    if (!gLiveSnapshotOncePending || !scene_renderer::isActive() || !scene::shouldPresent()
        || scene::activeView() != scene::View::Full || gSdlTextureSurface == nullptr
        || gSdlTextureSurface->pixels == nullptr) return;
    if (static_cast<Sint32>(SDL_GetTicks() - gLiveSnapshotNotBefore) < 0) return;
    gLiveSnapshotOncePending = false;
    gForceLiveSnapshot = true;
    const bool captured = takeSnapshot();
    gForceLiveSnapshot = false;
    printf("devtools: one-shot live frame snapshot %s: %s\n", captured ? "saved" : "failed", gStatus);
    fflush(stdout);
}

void sceneOverlaySynced(bool on)
{
    // --dev-pick-probe: the click took the game out of the scene (a dialog).
    // The exit and stairs probes launch into the boot itself and must live
    // through its overlay switches, so only the plain pick probe dies here.
    if (!on && gPickProbeStage > 115 && !gPickProbeExitPending && gExitProbeDestination[0] == '\0'
        && !gStairsProbe) {
        finishPickProbe();
    }
}

void takeScriptedModalSnapshot()
{
    gScriptedModalSnapshotPending = true;
    renderPresent();
    // The 3D path captures its back buffer before swapping. The 2D path
    // can still read its indexed surface after the present.
    if (gScriptedModalSnapshotPending) {
        gScriptedModalSnapshotPending = false;
        takeSnapshot(true);
    }
}

// Ctrl+F11: the window between 16:9 and 21:9. The engine sizes its screen once
// at start, so tools/dev-launch.ps1 starts the game again in the other shape as
// soon as this one has quit.
void restartInOtherAspect()
{
#if defined(_WIN32)
    const bool wide = settings.screen.resolution_x * 9 > settings.screen.resolution_y * 17;
    const char* aspect = wide ? "16:9" : "21:9";
    const std::filesystem::path launcher = std::filesystem::current_path().parent_path() / "tools" / "dev-launch.ps1";
    std::error_code error;
    if (!std::filesystem::exists(launcher, error)) {
        setStatus("window shape switch needs tools/dev-launch.ps1");
        return;
    }
    std::string command = "powershell.exe -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File \""
        + launcher.string() + "\" -Aspect " + aspect + " -WaitPid " + std::to_string(GetCurrentProcessId());
    STARTUPINFOA startup = {};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process = {};
    if (!CreateProcessA(nullptr, command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr,
            &startup, &process)) {
        setStatus("window shape switch could not start the launcher");
        return;
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    printf("devtools: restarting in %s\n", aspect);
    fflush(stdout);
    _game_user_wants_to_quit = GAME_QUIT_REQUEST_EXIT;
#else
    setStatus("window shape switch is Windows only");
#endif
}

void landFlight()
{
    stopFlying("fly camera landed: the 3D scene is not shown", false);
}

// 215: Ctrl+F11 in normal play — take off, or land when already flying.
void toggleFly()
{
    if (gFlying) {
        stopFlying("fly camera landed", true);
    } else {
        startFlying(true);
    }
}

void gameReset()
{
    gFlyRestorePending = false;
}

int shadowDebugRequested()
{
    return gShadowDebug;
}

double cloudPhaseRequested()
{
    return gDevCloudPhase;
}

bool handleKey(int key)
{
    // These belong to the game even while the fly camera owns other keys.
    if (key == KEY_CTRL_F12 || key == KEY_CTRL_F11 || (gFlying && key == KEY_CTRL_F10)) return false;
    if (!gEnabled) {
        // A flying camera owns the keyboard in normal play too; Ctrl+F11
        // lands it through the game's own hotkey.
        if (!gFlying || key == KEY_CTRL_F11) return false;
        if (key == KEY_ESCAPE) stopFlying("fly camera landed", true);
        return true;
    }

    // Ctrl+T steps the game hour forward, Alt+T backward, the [3d] sun the
    // owner reads shadows by: the options panel's plain T answers only while
    // the panel is open (063), and the fly camera below would eat the key.
    // The step keeps the minute and advances the calendar across midnight.
    // The status line shows the current hour even when it is dark.
    if ((key == KEY_CTRL_T || key == KEY_ALT_T) && (scene::enabled() || (gClassic && gClockLadder))) {
        const unsigned int ticks = gameTimeGetTime();
        gameTimeSetTime(scene::stepClockHour(ticks, key == KEY_CTRL_T ? 1 : -1));
        // Time jumps bypass the periodic map-update script that sets ambient
        // light. Refresh it now so dawn does not keep the last night value.
        scriptsExecMapUpdateProc();
        const unsigned int hour = gameTimeGetTime() / 36000u % 24u;
        const unsigned int minute = gameTimeGetTime() % 36000u;
        char status[32];
        snprintf(status, sizeof(status), "hour %u:%02u", hour, minute / 600u);
        setStatus(status);
        return true;
    }

    // A flying camera owns the keyboard: the game gets no key.
    if (gFlying) {
        if (key == KEY_ESCAPE) stopFlying("fly camera landed", true);
        if (key == KEY_F9) takeSnapshot();
        return true;
    }

    if (key == KEY_CTRL_F10) {
        if (!scene::enabled()) {
            if (!setSceneSettingEnabled(true)) return true;
            std::string message;
            if (!scene::enable(scene::View::Full, &message)) setStatus(message.c_str());
            else setStatus("3D scene on (Ctrl+F10 to return)");
            return true;
        }
        // The game as it was: its own picture and its own pixel text.
        if (scene::requestedView() != scene::View::Off) {
            if (scene::showOriginal()) {
                gStartupFloorPreviewFramesRemaining = 0;
                setStatus("original game view (Ctrl+F10 to return)");
            }
            return true;
        }
        // Back to the whole 3D scene, as the game starts it.
        enableStaticPreview(true, true);
        return true;
    }

    // F7 duplicates Alt+D: window-message automation (tools/game-input.ps1)
    // posts plain virtual keys and cannot hold the Alt modifier.
    if (key == KEY_ALT_D || key == KEY_F7) {
        if (!gPanelOpen) {
            rebuildMapList();
        }
        gPanelOpen = !gPanelOpen;
        setStatus(gPanelOpen ? "panel opened" : "panel closed");
        return true;
    }

    if (!gPanelOpen) {
        if (key == KEY_F9) {
            takeSnapshot();
            return true;
        }
        return false;
    }

    switch (key) {
    case KEY_ARROW_UP:
        if (gSelected > 0) {
            gSelected--;
        }
        return true;
    case KEY_ARROW_DOWN:
        if (gSelected < static_cast<int>(gFiltered.size()) - 1) {
            gSelected++;
        }
        return true;
    case KEY_ARROW_LEFT:
        if (gSelectedElevation > 0) {
            gSelectedElevation--;
        }
        return true;
    case KEY_ARROW_RIGHT:
        if (gSelectedElevation < ELEVATION_COUNT - 1) {
            gSelectedElevation++;
        }
        return true;
    case KEY_RETURN:
        if (!gFiltered.empty()) {
            requestMapChange(gMaps[gFiltered[gSelected]].c_str(), gSelectedElevation);
        } else {
            setStatus("no map selected");
        }
        return true;
    case KEY_ESCAPE:
        gPanelOpen = false;
        setStatus("panel closed");
        return true;
    case KEY_BACKSPACE:
        if (gFilter[0] != '\0') {
            gFilter[strlen(gFilter) - 1] = '\0';
            refreshFiltered();
        }
        return true;
    case KEY_TAB:
        return true; // keep TAB (inventory) from leaking while typing
    case KEY_UPPERCASE_T:
    case KEY_LOWERCASE_T:
        // The TP button's twin: teleport to the selected map and elevation,
        // the filter's digits name the hex when they parse as one.
        if (!gFiltered.empty()) {
            int tile = -1;
            if (gFilter[0] != '\0') {
                const bool digitsOnly = strspn(gFilter, "0123456789") == strlen(gFilter);
                if (digitsOnly) {
                    const int hex = atoi(gFilter);
                    if (hex >= 0 && hex < HEX_GRID_WIDTH * HEX_GRID_HEIGHT) tile = hex;
                }
            }
            if (!owner_shot::requestTeleport(gMaps[gFiltered[gSelected]].c_str(), gSelectedElevation, tile)) {
                setStatus("teleport refused (see stdout)");
            }
        } else {
            setStatus("no map selected");
        }
        return true;
    case KEY_F9:
        takeSnapshot();
        return true;
    case 0x31:
    case 0x32:
    case 0x33:
        // Digits pick the wanted elevation (arrows do not survive the
        // scroll layer in every input path).
        gSelectedElevation = key - 0x31;
        setStatus("elevation changed");
        return true;
    default:
        break;
    }

    int ch = key & 0xFF;
    if (key >= KEY_SPACE && key < 0x0100 && ch >= 0x20 && ch < 0x7F) {
        if (ch >= 'A' && ch <= 'Z') {
            ch = ch - 'A' + 'a';
        }
        size_t len = strlen(gFilter);
        if (len + 1 < sizeof(gFilter)) {
            gFilter[len] = static_cast<char>(ch);
            gFilter[len + 1] = '\0';
            refreshFiltered();
        }
        return true;
    }

    return false;
}

bool handleClick(int mouseX, int mouseY)
{
    if (!gEnabled || !gPanelOpen || !gZonesValid) {
        return false;
    }

    if (!hitTest({ kPanelX, kPanelY, kPanelW, kPanelH }, mouseX, mouseY)) {
        return false;
    }

    if (hitTest(gListRect, mouseX, mouseY)) {
        // The draw starts kListRows/2 rows above the selection - mirror it,
        // using the row height that was captured while drawing (font 101),
        // not whatever font is active at click time.
        if (gListRowHeight <= 0) {
            return true;
        }
        int row = (mouseY - gListRect.y) / gListRowHeight;
        int idx = gSelected - kListRows / 2 + row;
        if (idx >= 0 && idx < static_cast<int>(gFiltered.size())) {
            gSelected = idx;
        }
        return true;
    }

    if (hitTest(gElevRect, mouseX, mouseY)) {
        int e = (mouseX - gElevRect.x) / 24;
        if (e < 0) {
            e = 0;
        }
        if (e > ELEVATION_COUNT - 1) {
            e = ELEVATION_COUNT - 1;
        }
        gSelectedElevation = e;
        setStatus("elevation changed");
        return true;
    }

    if (hitTest(gPrevRect, mouseX, mouseY)) {
        if (!gFiltered.empty()) {
            gSelected = (gSelected - 1 + static_cast<int>(gFiltered.size())) % static_cast<int>(gFiltered.size());
        }
        return true;
    }

    if (hitTest(gNextRect, mouseX, mouseY)) {
        if (!gFiltered.empty()) {
            gSelected = (gSelected + 1) % static_cast<int>(gFiltered.size());
        }
        return true;
    }

    if (hitTest(gGoRect, mouseX, mouseY)) {
        if (!gFiltered.empty()) {
            requestMapChange(gMaps[gFiltered[gSelected]].c_str(), gSelectedElevation);
        } else {
            setStatus("no map selected");
        }
        return true;
    }

    if (hitTest(gTeleportRect, mouseX, mouseY)) {
        if (!gFiltered.empty()) {
            // The filter's digits name the hex; without them the safe pick
            // decides where on the target the hero lands.
            int tile = -1;
            if (gFilter[0] != '\0') {
                const bool digitsOnly = strspn(gFilter, "0123456789") == strlen(gFilter);
                if (digitsOnly) {
                    const int hex = atoi(gFilter);
                    if (hex >= 0 && hex < HEX_GRID_WIDTH * HEX_GRID_HEIGHT) tile = hex;
                }
            }
            const char* mapName = gMaps[gFiltered[gSelected]].c_str();
            if (!owner_shot::requestTeleport(mapName, gSelectedElevation, tile)) {
                setStatus("teleport refused (see stdout)");
            }
        } else {
            setStatus("no map selected");
        }
        return true;
    }
    if (hitTest(gSnapRect, mouseX, mouseY)) {
        takeSnapshot();
        return true;
    }

    return true; // inside panel: consumed regardless
}

void draw(unsigned char* surface, int width, int height, int pitch)
{
    if (!gEnabled || !gPanelOpen) {
        gZonesValid = false;
        return;
    }
    if (surface == nullptr || width < kPanelX + kPanelW || height < kPanelY + kPanelH) {
        gZonesValid = false;
        return;
    }

    ScopedFont scopedFont(101);
    int lineHeight = fontGetLineHeight();
    int rowHeight = lineHeight + 2;
    gListRowHeight = rowHeight;

    bufferFill(surface + pitch * kPanelY + kPanelX, kPanelW, kPanelH, pitch, COLOR_BLACK);
    for (int x = kPanelX; x < kPanelX + kPanelW; x++) {
        surface[pitch * kPanelY + x] = COLOR_GREY;
        surface[pitch * (kPanelY + kPanelH - 1) + x] = COLOR_GREY;
    }
    for (int y = kPanelY; y < kPanelY + kPanelH; y++) {
        surface[pitch * y + kPanelX] = COLOR_GREY;
        surface[pitch * y + kPanelX + kPanelW - 1] = COLOR_GREY;
    }

    char line[128];
    int y = kPanelY + 4;

    snprintf(line, sizeof(line), "%s", uiText("DEV TOOLS  (Alt+D close)"));
    fontDrawText(surface + pitch * y + kPanelX + 6, line, kPanelW - 12, pitch, DT_TITLE_COLOR);
    y += lineHeight + 1;

    char mapName[32];
    currentMapName(mapName, sizeof(mapName));
    snprintf(line, sizeof(line), uiText("map: %s e%d (want e%d)"), mapName,
        static_cast<int>(gElevation), gSelectedElevation);
    fontDrawText(surface + pitch * y + kPanelX + 6, line, kPanelW - 12, pitch, DT_TEXT_COLOR);
    y += lineHeight;

    snprintf(line, sizeof(line), uiText("render: %s  light: off"), activeRendererName());
    fontDrawText(surface + pitch * y + kPanelX + 6, line, kPanelW - 12, pitch, DT_ACTIVE_COLOR);
    y += lineHeight + 1;

    snprintf(line, sizeof(line), uiText("filter: %s_"), gFilter);
    fontDrawText(surface + pitch * y + kPanelX + 6, line, kPanelW - 12, pitch, DT_TEXT_COLOR);
    y += lineHeight + 1;

    gListRect = textButton(kPanelX + 4, y, kPanelW - 8, kListRows * rowHeight);
    for (int row = 0; row < kListRows; row++) {
        int idx = gSelected - kListRows / 2 + row;
        if (idx < 0 || idx >= static_cast<int>(gFiltered.size())) {
            continue;
        }
        ColorWithFlags color = idx == gSelected ? ColorWithFlags{ DT_HIGHLIGHT_COLOR } : ColorWithFlags{ DT_TEXT_COLOR };
        char base[64];
        stripMapExtension(gMaps[gFiltered[idx]].c_str(), base, sizeof(base));
        snprintf(line, sizeof(line), "%s%s", idx == gSelected ? "> " : "  ", base);
        fontDrawText(surface + pitch * (y + row * rowHeight) + kPanelX + 6, line, kPanelW - 12, pitch, color);
    }
    if (gFiltered.empty()) {
        fontDrawText(surface + pitch * y + kPanelX + 6, uiText("(no maps match)"), kPanelW - 12, pitch, DT_ERROR_COLOR);
    }
    y += kListRows * rowHeight + 1;

    // Elevation row: the click zone starts where the labels start.
    int elevX = kPanelX + 6 + 40;
    snprintf(line, sizeof(line), "%s", uiText("elev:"));
    fontDrawText(surface + pitch * y + kPanelX + 6, line, 40, pitch, DT_TEXT_COLOR);
    gElevRect = textButton(elevX, y, ELEVATION_COUNT * 24, lineHeight + 2);
    for (int e = 0; e < ELEVATION_COUNT; e++) {
        bool present = elevationPresent(e);
        snprintf(line, sizeof(line), "[%d]%s", e, present ? "" : "-");
        fontDrawText(surface + pitch * y + elevX + e * 24, line, 24, pitch,
            e == gSelectedElevation ? ColorWithFlags{ DT_HIGHLIGHT_COLOR }
                                    : (present ? ColorWithFlags{ DT_TEXT_COLOR } : ColorWithFlags{ COLOR_GREY }));
    }
    y += lineHeight + 2;

    int bw = (kPanelW - 20) / 5;
    gPrevRect = textButton(kPanelX + 4, y, bw, lineHeight + 2);
    gNextRect = textButton(kPanelX + 4 + bw, y, bw, lineHeight + 2);
    gGoRect = textButton(kPanelX + 4 + 2 * bw, y, bw, lineHeight + 2);
    gTeleportRect = textButton(kPanelX + 4 + 3 * bw, y, bw, lineHeight + 2);
    gSnapRect = textButton(kPanelX + 4 + 4 * bw, y, bw, lineHeight + 2);
    fontDrawText(surface + pitch * y + gPrevRect.x + 2, uiText("<prev"), bw - 4, pitch, DT_TEXT_COLOR);
    fontDrawText(surface + pitch * y + gNextRect.x + 2, uiText("next>"), bw - 4, pitch, DT_TEXT_COLOR);
    fontDrawText(surface + pitch * y + gGoRect.x + 2, uiText("GO"), bw - 4, pitch, DT_ACTIVE_COLOR);
    fontDrawText(surface + pitch * y + gTeleportRect.x + 2, uiText("TP"), bw - 4, pitch, DT_ACTIVE_COLOR);
    fontDrawText(surface + pitch * y + gSnapRect.x + 2, uiText("SNAP"), bw - 4, pitch, DT_TEXT_COLOR);
    y += lineHeight + 2;

    const std::string localizedStatus = scene::menuStatusText(gStatus, settings.system.language);
    snprintf(line, sizeof(line), "%s", localizedStatus.c_str());
    fontDrawText(surface + pitch * y + kPanelX + 6, line, kPanelW - 12, pitch, COLOR_LIGHT_GREY);
    gZonesValid = true;
}

void currentMapName(char* buffer, size_t size)
{
    if (gMapHeader.name[0] != '\0') {
        snprintf(buffer, size, "%s", gMapHeader.name);
    } else {
        snprintf(buffer, size, "%s", uiText("(none)"));
    }
}

const char* activeRendererName()
{
    if (scene_renderer::isActive()) {
        return "scene-gl";
    }
    return "sdl-renderer";
}

bool menuSnapshotRequested() { return gMenuSnapshot; }
bool menuWithoutWideArt() { return gMenuWithoutWideArt; }

bool takeSnapshot(bool scriptedInput)
{
    // 157: the capture (a draw, a readback, a PNG) is the test game's own work;
    // on newr1 it put 400 ms into the load time before the first frame.
    struct LoadClockPause {
        Uint64 start = SDL_GetPerformanceCounter();
        ~LoadClockPause() { scene_renderer::perfLoadSkip(SDL_GetPerformanceCounter() - start); }
    } loadClockPause;
    namespace fs = std::filesystem;
    const bool previewRequested = scene::activeView() != scene::View::Off;
    const bool preview = !gForceLiveSnapshot && scene_renderer::isActive() && scene::shouldPresent();
    const bool heroPreview = preview && scene::activeView() == scene::View::Full;
    const bool wallPreview = preview && scene::activeView() == scene::View::Walls;
    const bool withWalls = wallPreview || heroPreview;
    if (!preview && (gSdlSurface == nullptr || gSdlSurface->pixels == nullptr)) {
        setStatus("snapshot: no framebuffer");
        return false;
    }

    char stamp[32] = {};
    {
        std::time_t t = time(nullptr);
        struct tm* tmv = localtime(&t);
        if (tmv == nullptr || strftime(stamp, sizeof(stamp), "%Y%m%d-%H%M%S", tmv) == 0) {
            setStatus("snapshot: clock unavailable");
            return false;
        }
    }

    fs::path imagePath;
    fs::path sidecarPath;
    std::string imageFile;
    int capturedWidth = 0;
    int capturedHeight = 0;
    try {
        // Dev snapshots and their sidecars land in shots/dev/<date>/, the
        // classic screenshot in shots/game/; the root keeps only the game's
        // own files. An empty folder degrades to the bare game-folder paths.
        char dateStamp[11] = {};
        snprintf(dateStamp, sizeof(dateStamp), "%.4s-%.2s-%.2s", stamp, stamp + 4, stamp + 6);
        const fs::path devShots = dev_output::outputDirectory("shots/dev", dateStamp);
        const fs::path gameShots = dev_output::outputDirectory("shots/game");
        if (preview) {
            for (int suffix = 0; suffix < 1000; suffix++) {
                char stem[64];
                snprintf(stem, sizeof(stem), "%s-%s-%03d",
                    staticWalkPreviewActive() ? "devwalk" : heroPreview ? "devhero" : wallPreview ? "devwall" : "devfloor", stamp, suffix);
                fs::path candidateImage = devShots / (std::string(stem) + ".png");
                fs::path candidateSidecar = devShots / (std::string("devshot-") + stamp + "-" +
                    (suffix < 10 ? "00" : suffix < 100 ? "0" : "") + std::to_string(suffix) + ".json");
                if (!fs::exists(candidateImage) && !fs::exists(candidateSidecar)) {
                    imagePath = candidateImage;
                    sidecarPath = candidateSidecar;
                    imageFile = candidateImage.filename().string();
                    break;
                }
            }
            if (imagePath.empty()) {
                setStatus("snapshot: no unique filename available");
                return false;
            }
            std::string error;
            if (!scene_renderer::captureStaticPreviewPng(imagePath, withWalls, heroPreview,
                    &capturedWidth, &capturedHeight, &error, gGlowLadderStep < 0)) {
                std::string message = "snapshot failed: " + error;
                setStatus(message.c_str());
                return false;
            }
        } else {
            // The vanilla snapshot handler uses the first free scrNNNNN.png.
            int index = 0;
            char name[16];
            for (; index < 100000; index++) {
                snprintf(name, sizeof(name), "scr%.5d.png", index);
                if (!fs::exists(gameShots / name)) break;
            }
            if (index == 100000) {
                setStatus("snapshot: no screenshot filename available");
                return false;
            }
            imagePath = gameShots / name;
            imageFile = name;
            if (scene_renderer::isActive()) {
                // As the window shows it, the same size as scene snapshots.
                std::string error;
                const bool captured = gForceLiveSnapshot
                    ? scene_renderer::capturePresentedFramePng(imagePath, &capturedWidth, &capturedHeight, &error)
                    : (SDL_BlitSurface(gSdlSurface, nullptr, gSdlTextureSurface, nullptr),
                        scene_renderer::captureFramePng(imagePath, static_cast<const unsigned char*>(gSdlTextureSurface->pixels),
                            gSdlTextureSurface->w, gSdlTextureSurface->h, gSdlTextureSurface->pitch,
                            &capturedWidth, &capturedHeight, &error));
                if (!captured) {
                    std::string message = "snapshot failed: " + error;
                    setStatus(message.c_str());
                    return false;
                }
            } else {
                unsigned char* palette = directDrawGetPalette();
                std::vector<unsigned char> tightlyPacked(static_cast<size_t>(gSdlSurface->w) * gSdlSurface->h);
                if (!copySnapshotRowsTightly(static_cast<const unsigned char*>(gSdlSurface->pixels),
                        gSdlSurface->w, gSdlSurface->h, gSdlSurface->pitch,
                        tightlyPacked.data(), tightlyPacked.size())) {
                    setStatus("snapshot: invalid framebuffer row pitch");
                    return false;
                }
                if (screenshotHandlerPngImpl(gSdlSurface->w, gSdlSurface->h,
                        tightlyPacked.data(), palette) != 0) {
                    setStatus("snapshot: vanilla PNG write failed");
                    return false;
                }
                capturedWidth = gSdlSurface->w;
                capturedHeight = gSdlSurface->h;
            }
            char sidecar[64];
            snprintf(sidecar, sizeof(sidecar), "devshot-%s.json", stamp);
            sidecarPath = devShots / sidecar;
            for (int suffix = 1; fs::exists(sidecarPath) && suffix < 1000; suffix++) {
                snprintf(sidecar, sizeof(sidecar), "devshot-%s-%03d.json", stamp, suffix);
                sidecarPath = devShots / sidecar;
            }
        }
    } catch (const std::exception& exception) {
        std::string message = std::string("snapshot failed: ") + exception.what();
        setStatus(message.c_str());
        return false;
    }

    char exePath[MAX_PATH + 1] = {};
#if defined(_WIN32)
    GetModuleFileNameA(nullptr, exePath, MAX_PATH);
#endif
    char exeSha[80];
    sha256File(exePath, exeSha, sizeof(exeSha));

    char mapName[32];
    currentMapName(mapName, sizeof(mapName));
    char camera[256];
    if (preview) {
        const scene_renderer::StaticPreviewCamera info = scene_renderer::staticPreviewCamera(withWalls);
        snprintf(camera, sizeof(camera), "fixed eye=(%.5f,%.5f,%.5f), target=(%.5f,%.5f,%.5f), fov_y=%.1f, near=%.1f, far=%.1f, screen_right=%s",
            info.eye[0], info.eye[1], info.eye[2], info.target[0], info.target[1], info.target[2],
            info.fovY, info.nearPlane, info.farPlane,
            info.donorScreenRight ? "-cross(forward,world_up)" : "cross(forward,world_up)");
    } else {
        snprintf(camera, sizeof(camera), "center tile %d", gCenterTile);
    }
    int drawableW = capturedWidth;
    int drawableH = capturedHeight;
    int windowW = capturedWidth;
    int windowH = capturedHeight;
    int windowX = 0;
    int windowY = 0;
    int sdlDrawableW = capturedWidth;
    int sdlDrawableH = capturedHeight;
    Uint32 windowFlags = 0;
    unsigned int wallTriangles = 0;
    unsigned int wallPages = 0;
    if (withWalls) scene_renderer::staticWallStats(&wallTriangles, &wallPages);
    scene_renderer::StaticHeroInfo heroInfo = {};
    const bool haveHeroInfo = heroPreview && scene_renderer::staticHeroInfo(&heroInfo);
    char heroMetadata[256];
    if (haveHeroInfo) {
        snprintf(heroMetadata, sizeof(heroMetadata),
            "{\"tile\":%d,\"fid\":%d,\"frame\":%d,\"rotation\":%d,\"world_anchor\":[%.9f,%.9f]}",
            heroInfo.tile, heroInfo.fid, heroInfo.frame, heroInfo.rotation, heroInfo.worldU, heroInfo.worldV);
    } else {
        snprintf(heroMetadata, sizeof(heroMetadata), "null");
    }
    int eggLeft = 0, eggTop = 0, eggWidth = 0, eggHeight = 0;
    double eggZoom = 1.0;
    const bool haveEgg = scene_renderer::staticEggInfo(&eggLeft, &eggTop, &eggWidth, &eggHeight, &eggZoom);
    int wallSeeThroughRows = 0;
    bool wallSeeThroughAny = false;
    scene_renderer::staticWallSeeThroughStats(&wallSeeThroughRows, &wallSeeThroughAny);
    char eggMetadata[256];
    if (haveEgg) {
        snprintf(eggMetadata, sizeof(eggMetadata),
            "{\"shown\":true,\"rect\":[%d,%d,%d,%d],\"zoom\":%.4f,\"wall_rows_marked\":%d,\"wall_rows_any\":%s}",
            eggLeft, eggTop, eggWidth, eggHeight, eggZoom, wallSeeThroughRows, wallSeeThroughAny ? "true" : "false");
    } else {
        snprintf(eggMetadata, sizeof(eggMetadata),
            "{\"shown\":false,\"wall_rows_marked\":%d,\"wall_rows_any\":%s}",
            wallSeeThroughRows, wallSeeThroughAny ? "true" : "false");
    }
    const scene_renderer::MapClip mapClip = scene_renderer::staticMapClip();
    if (mapEdgeIsLoaded()) {
        const EdgeElevationData& edgeData = mapEdgeGetElevationData(static_cast<MapElevation>(gElevation));
        Rect squareRect = {};
        mapEdgeGetSquareRect(static_cast<MapElevation>(gElevation), &squareRect);
        printf("MAP_EDGE map=%s elevation=%d zones=%zu square_rect=%d,%d,%d,%d\n",
            mapName, static_cast<int>(gElevation), edgeData.zones.size(), squareRect.left, squareRect.top,
            squareRect.right, squareRect.bottom);
        for (size_t index = 0; index < edgeData.zones.size(); index++) {
            const EdgeZone& zone = edgeData.zones[index];
            printf("MAP_EDGE zone=%zu tiles=%d,%d,%d,%d pixels=%d,%d,%d,%d scroll_border=%d,%d,%d,%d\n",
                index, zone.tileRect.left, zone.tileRect.top, zone.tileRect.right, zone.tileRect.bottom,
                zone.pixelRect.left, zone.pixelRect.top, zone.pixelRect.right, zone.pixelRect.bottom,
                zone.scrollBorderRect.left, zone.scrollBorderRect.top, zone.scrollBorderRect.right,
                zone.scrollBorderRect.bottom);
        }
        fflush(stdout);
    }
    const char* clipSource = mapClip.source == scene_renderer::MapClipSource::Authored ? "authored"
        : mapClip.source == scene_renderer::MapClipSource::Floor ? "floor"
        : mapClip.source == scene_renderer::MapClipSource::FloorGridFallback ? "floor-grid-fallback" : "disabled";
    const char* clipVariant = "off";
    if (scene::cleanEdges()) {
        const char* requested = isEnabled() ? SDL_getenv("F2CE_DEV_CLEAN_EDGES") : nullptr;
        clipVariant = requested != nullptr && strcmp(requested, "floor") == 0 ? "floor"
            : requested != nullptr && strcmp(requested, "off") == 0 ? "off" : "authored";
    }
    char clipMetadata[768];
    if (mapClip.enabled) {
        snprintf(clipMetadata, sizeof(clipMetadata),
            "{\"enabled\":true,\"setting_enabled\":%s,\"variant\":\"%s\",\"source\":\"%s\","
            "\"world_bounds\":[%.6f,%.6f,%.6f,%.6f],\"planes\":[[%.7f,%.7f,%.7f],[%.7f,%.7f,%.7f],"
            "[%.7f,%.7f,%.7f],[%.7f,%.7f,%.7f]]}",
            scene::cleanEdges() ? "true" : "false", clipVariant, clipSource,
            mapClip.left, mapClip.top, mapClip.right, mapClip.bottom,
            mapClip.planes[0].x, mapClip.planes[0].z, mapClip.planes[0].offset,
            mapClip.planes[1].x, mapClip.planes[1].z, mapClip.planes[1].offset,
            mapClip.planes[2].x, mapClip.planes[2].z, mapClip.planes[2].offset,
            mapClip.planes[3].x, mapClip.planes[3].z, mapClip.planes[3].offset);
    } else {
        snprintf(clipMetadata, sizeof(clipMetadata),
            "{\"enabled\":false,\"setting_enabled\":%s,\"variant\":\"%s\",\"source\":\"disabled\"}",
            scene::cleanEdges() ? "true" : "false", clipVariant);
    }
    if (gSdlWindow != nullptr) {
        SDL_GetWindowPosition(gSdlWindow, &windowX, &windowY);
        SDL_GetWindowSize(gSdlWindow, &windowW, &windowH);
        SDL_GL_GetDrawableSize(gSdlWindow, &sdlDrawableW, &sdlDrawableH);
        windowFlags = SDL_GetWindowFlags(gSdlWindow);
    }
    if (!preview && gSdlWindow != nullptr) {
        drawableW = sdlDrawableW;
        drawableH = sdlDrawableH;
    }
    // Preview snapshots come before the first frame that would update it.
    scene::updateSunFromGame();
    const scene::Sun& sun = scene::currentSun();
    // Read the uniforms left by the draw saved above. Cloud shadows only shade
    // the scene when both uCloudOn and uShadowOn are enabled in the shader.
    int effectiveSunShadowUniform = 0;
    int effectiveCloudShadowUniform = 0;
    int effectivePointLightCount = 0;
    float effectiveAmbient = 0.0f;
    const auto getUniformInt = reinterpret_cast<PFNGLGETUNIFORMIVPROC>(SDL_GL_GetProcAddress("glGetUniformiv"));
    const auto getUniformFloat = reinterpret_cast<PFNGLGETUNIFORMFVPROC>(SDL_GL_GetProcAddress("glGetUniformfv"));
    bool shadowStateAvailable = preview && scene_renderer::internal::gSceneProgram != 0
        && scene_renderer::internal::gSceneShadowOnLocation >= 0
        && scene_renderer::internal::gSceneCloudOnLocation >= 0
        && getUniformInt != nullptr;
    const bool lightDrawActive = heroPreview && haveHeroInfo && scene_renderer::internal::lightShown();
    bool lightStateAvailable = lightDrawActive && scene_renderer::internal::gSceneProgram != 0
        && scene_renderer::internal::gSceneLightCountLocation >= 0
        && scene_renderer::internal::gSceneAmbientLocation >= 0
        && getUniformInt != nullptr && getUniformFloat != nullptr;
    if (shadowStateAvailable) {
        getUniformInt(scene_renderer::internal::gSceneProgram, scene_renderer::internal::gSceneShadowOnLocation,
            &effectiveSunShadowUniform);
        getUniformInt(scene_renderer::internal::gSceneProgram, scene_renderer::internal::gSceneCloudOnLocation,
            &effectiveCloudShadowUniform);
    }
    if (lightStateAvailable) {
        getUniformInt(scene_renderer::internal::gSceneProgram, scene_renderer::internal::gSceneLightCountLocation,
            &effectivePointLightCount);
        getUniformFloat(scene_renderer::internal::gSceneProgram, scene_renderer::internal::gSceneAmbientLocation,
            &effectiveAmbient);
    }
    // The preview draw has completed before its sidecar is written. A GL error
    // makes queried uniforms untrustworthy, so report them as unknown.
    bool uniformQueryError = false;
    if (scene_renderer::glGetError == nullptr) uniformQueryError = true;
    else while (scene_renderer::glGetError() != 0) uniformQueryError = true;
    if (uniformQueryError) {
        shadowStateAvailable = false;
        lightStateAvailable = false;
    }
    const bool validSunShadow = shadowStateAvailable
        && (effectiveSunShadowUniform == 0 || effectiveSunShadowUniform == 1);
    const bool validCloudShadow = validSunShadow
        && (effectiveCloudShadowUniform == 0 || effectiveCloudShadowUniform == 1);
    const bool validPointLights = heroPreview && (!lightDrawActive
        || (lightStateAvailable && effectivePointLightCount >= 0));
    const bool validAmbient = lightDrawActive && lightStateAvailable && std::isfinite(effectiveAmbient)
        && effectiveAmbient >= 0.0f && effectiveAmbient <= 1.0f;
    // glowActive() only reports that the pass is configured. It does not say
    // whether beginSceneCapture could bind its targets for this captured draw.
    const bool glowKnownOff = !preview || !scene_renderer::glowActive();
    char ambientValue[32];
    if (validAmbient) snprintf(ambientValue, sizeof(ambientValue), "%.6f", effectiveAmbient);
    else snprintf(ambientValue, sizeof(ambientValue), "null");
    char effectiveRenderState[256];
    snprintf(effectiveRenderState, sizeof(effectiveRenderState),
        "{\"sun_shadows\":%s,\"cloud_shadows\":%s,\"point_lights\":%s,\"glow\":%s,\"ambient\":%s}",
        validSunShadow ? (effectiveSunShadowUniform != 0 ? "true" : "false") : "null",
        validCloudShadow ? (effectiveSunShadowUniform != 0 && effectiveCloudShadowUniform != 0 ? "true" : "false") : "null",
        validPointLights ? (effectivePointLightCount > 0 ? "true" : "false") : "null",
        glowKnownOff ? "false" : "null", ambientValue);
    char sunMetadata[384];
    snprintf(sunMetadata, sizeof(sunMetadata),
        "{\"setting\":%s,\"daylight\":%s,\"game_time\":%u,\"ambient\":%d,\"up\":%s,\"moon\":%s,\"height\":%.3f,\"azimuth\":%.3f,"
        "\"direction\":[%.5f,%.5f,%.5f],\"color\":[%.4f,%.4f,%.4f],\"strength\":%.4f}",
        settings.scene3d.sun ? "true" : "false", scene::sceneDaylight() ? "true" : "false", gameTimeGetTime(),
        lightGetAmbientIntensity(),
        sun.up ? "true" : "false", sun.moon ? "true" : "false", sun.height, sun.azimuth, sun.direction[0], sun.direction[1], sun.direction[2],
        sun.color[0], sun.color[1], sun.color[2], sun.strength);
    const scene_renderer::PreparedSharpTextFrame& sharpText = scene_renderer::preparedSharpTextFrame();
    const char* combatPhase = !gCombatFixtureRequested ? "none"
        : gCombatFixturePhase == 1 ? "player-targeting"
        : gCombatFixturePhase == 2 ? "player-attack"
        : gCombatFixturePhase == 3 ? "enemy-turn"
        : gCombatFixturePhase == 4 ? "combat-ended" : "pending";

    FILE* f = fopen(sidecarPath.string().c_str(), "w");
    if (f == nullptr) {
        if (preview) {
            std::error_code ec;
            fs::remove(imagePath, ec);
        }
        setStatus("snapshot: metadata write failed");
        return false;
    }
    fprintf(f,
        "{\n"
        "  \"image\": \"%s\",\n"
        "  \"view\": \"%s\",\n"
        "  \"map\": \"%s\",\n"
        "  \"elevation\": %d,\n"
        "  \"still_snapshot\": %s,\n"
        "  \"combat_fixture\": {\"phase\":\"%s\",\"in_combat\":%s,\"player_turn\":%s,\"enemy_turn\":%s,\"scene_availability\":\"%s\"},\n"
        "  \"snapshot_run\": \"%s\",\n"
        "  \"scripted_input\": %s,\n"
        "  \"view_tile\": %d,\n"
        "  \"preview_requested\": %s,\n"
        "  \"scene_3d_enabled\": %s,\n"
        "  \"scene_view\": \"%s\",\n"
        "  \"sharp_text\": {\"setting\":%s,\"active\":%s,\"drawn\":%s,\"runs\":%u,\"glyphs\":%u,\"restored_pixels\":%u,\"prepare_ms\":%.3f},\n"
        "  \"map_clip\": %s,\n"
        "  \"camera\": \"%s\",\n"
        "  \"camera_turn\": %.4f,\n"
        "  \"wall_triangles\": %u,\n"
        "  \"wall_pages\": %u,\n"
        "  \"hero\": %s,\n"
        "  \"egg\": %s,\n"
        "  \"objects\": {\"drawn\":%u,\"skipped\":%u},\n"
        "  \"preview_availability\": \"%s\",\n"
        "  \"renderer\": \"%s\",\n"
        "  \"light\": \"%s\",\n"
        "  \"effective_render_state\": %s,\n"
        "  \"effect_emission\": %s,\n"
        "  \"glow\": {\"enabled\":%s,\"strength\":%.3f},\n"
        "  \"weapon_effect\": %s,\n"
        "  \"muzzle\": %s,\n"
        "  \"sun\": %s,\n"
        "  \"resolution\": \"%dx%d\",\n"
        "  \"logical_resolution\": \"%dx%d\",\n"
        "  \"scale\": %d,\n"
        "  \"scale_factor\": %.1f,\n"
        "  \"windowed\": %s,\n"
        "  \"drawable\": \"%dx%d\",\n"
        "  \"sdl_window\": {\"flags\": %u,\"window_position\": \"%d,%d\",\"window_size\": \"%dx%d\",\"drawable_size\": \"%dx%d\","
        "\"fullscreen\": %s,\"fullscreen_desktop\": %s,\"borderless\": %s},\n"
        "  \"ce_commit\": \"%s\",\n"
        "  \"tools_commit\": \"%s\",\n"
        "  \"exe_sha256\": \"%s\",\n"
        "  \"taken\": \"%s\",\n",
        imageFile.c_str(),
        gDialogFixtureSynthetic && gForceLiveSnapshot ? "presented-frame"
            : heroPreview ? "static-wall-plus-hero-preview" : wallPreview ? "static-wall-preview"
            : preview ? "static-floor-preview" : "vanilla-framebuffer",
        snapshot_json::gameText(mapName).c_str(),
        static_cast<int>(gElevation),
        stillSnapshotRequested() ? "true" : "false",
        combatPhase,
        isInCombat() ? "true" : "false",
        (gCombatState & COMBAT_STATE_PLAYER_TURN) != 0 ? "true" : "false",
        // The engine holds COMBAT_STATE_PLAYER_TURN through enemy turns too
        // (it gates the player's nested input loop, 146); the turn holder
        // says whose turn it really is.
        isInCombat() && _combat_whose_turn() != gDude ? "true" : "false",
        scene::availability(),
        gSnapshotRun,
        scriptedInput ? "true" : "false",
        gCenterTile,
        previewRequested ? "true" : "false",
        scene::enabled() ? "true" : "false",
        scene::activeView() == scene::View::Full ? "full"
            : scene::activeView() == scene::View::Walls ? "walls"
            : scene::activeView() == scene::View::Floor ? "floor" : "off",
        settings.scene3d.sharp_text ? "true" : "false",
        sharpText.active ? "true" : "false",
        sharpText.drawn ? "true" : "false",
        sharpText.runCount,
        sharpText.glyphCount,
        sharpText.restoredPixelCount,
        sharpText.prepareMilliseconds,
        clipMetadata,
        camera,
        scene::cameraTurnAngle(),
        wallTriangles,
        wallPages,
        heroMetadata,
        eggMetadata,
        heroPreview ? scene_renderer::staticObjectCount() : 0u,
        heroPreview ? scene::objectCardsSkipped() : 0u,
        previewRequested ? (scene_renderer::isActive() ? scene::availability() : "renderer-inactive") : "not-requested",
        activeRendererName(),
        settings.scene3d.lights ? "enabled" : "off",
        effectiveRenderState,
        scene::gEffectEmissionEnabled ? "true" : "false",
        settings.scene3d.glow ? "true" : "false",
        settings.scene3d.glow_strength,
        weaponEffectMetadata().c_str(),
        muzzleFixtureMetadata().c_str(),
        sunMetadata,
        capturedWidth,
        capturedHeight,
        screenGetWidth(),
        screenGetHeight(),
        settings.screen.scale,
        settings.screen.scale_factor,
        settings.screen.windowed == WindowMode::Windowed ? "true" : "false",
        drawableW,
        drawableH,
        windowFlags,
        windowX,
        windowY,
        windowW,
        windowH,
        sdlDrawableW,
        sdlDrawableH,
        (windowFlags & SDL_WINDOW_FULLSCREEN) != 0 ? "true" : "false",
        (windowFlags & SDL_WINDOW_FULLSCREEN_DESKTOP) == SDL_WINDOW_FULLSCREEN_DESKTOP ? "true" : "false",
        ((windowFlags & SDL_WINDOW_BORDERLESS) != 0
                || (windowFlags & SDL_WINDOW_FULLSCREEN_DESKTOP) == SDL_WINDOW_FULLSCREEN_DESKTOP) ? "true" : "false",
        _BUILD_HASH,
        snapshot_json::gameText(gToolsCommit).c_str(),
        exeSha,
        stamp);
    fprintf(f, "  \"dialogue_answers\": {\"coordinate_space\":\"logical\",\"items\":[");
    bool firstDialogAnswer = true;
    if (gDialogFixtureRequested && gameDialogWindowActive()) {
        const int optionCount = gameDialogGetOptionCount();
        const int lineHeight = fontGetLineHeight();
        const int linePitch = scene::sharpTextLinePitch(lineHeight, settings.scene3d.sharp_text);
        for (int index = 0; index < optionCount; index++) {
            GameDialogOptionLayout layout = {};
            if (!gameDialogGetOptionLayout(index, &layout)) continue;
            fprintf(f, "%s{\"index\":%d,\"text_top\":%d,\"text_bottom\":%d,\"wrapped\":%s,\"rect\":[%d,%d,%d,%d]}",
                firstDialogAnswer ? "" : ",", layout.index, layout.textTop, layout.textBottom,
                layout.textBottom - layout.textTop > linePitch + 1 ? "true" : "false",
                layout.buttonLeft, layout.buttonTop, layout.buttonRight, layout.buttonBottom);
            firstDialogAnswer = false;
        }
    }
    fprintf(f, "]}\n}\n");
    const bool metadataOk = fclose(f) == 0;
    if (!metadataOk) {
        std::error_code ec;
        fs::remove(sidecarPath, ec);
        if (preview) fs::remove(imagePath, ec);
        setStatus("snapshot: metadata write failed");
        return false;
    }

    snprintf(gStatus, sizeof(gStatus), uiText("snapshot: %s"), sidecarPath.filename().string().c_str());
    return true;
}

bool savePreviewFixtureActive()
{
    return gSavePreviewFixtureActive;
}

bool savePreviewFixtureLoadActive()
{
    return gSavePreviewFixtureLoadActive;
}

void savePreviewFixtureComplete(bool captured)
{
    gSavePreviewFixtureCaptured = captured;
}

void savePreviewFixtureLoadComplete(bool captured)
{
    gSavePreviewFixtureLoadCaptured = captured;
}

} // namespace devtools
} // namespace fallout
