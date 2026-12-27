#include "floor_contact.h"

#include <cstdio>

using namespace fallout::scene_renderer::internal;

int main()
{
    int failures = 0;
    auto check = [&](bool ok, const char* what) {
        if (!ok) {
            std::printf("FAIL: %s\n", what);
            failures++;
        }
    };
    auto sample = [](const FloorContactMap& map, int x, int z) {
        x -= map.left;
        z -= map.top;
        if (x < 0 || x >= map.width || z < 0 || z >= map.height) return 0;
        return static_cast<int>(map.shade[z * map.width + x]);
    };

    FloorContact chair;
    chair.add({ -0.15f, -0.15f, 0.15f, 0.15f }, 0.31f);
    chair.add({ -1, -1, 1, 1 }, 0.9f);
    chair.add({ -1000, -1000, 1000, 1000 }, 0);
    check(FloorContactMap({ { 0, chair } }, {}).shade.empty(), "no shadow from a floating or invalid box");
    for (float x : { -0.125f, 0.125f }) {
        for (float z : { -0.125f, 0.125f }) {
            for (int triangle = 0; triangle < 2; triangle++) {
                chair.add({ x - 0.016f, z - 0.016f, x + 0.016f, z + 0.016f }, 0);
            }
        }
    }
    check(chair.feet.size() == 4, "four contacts from eight triangles");
    FloorContactMap map({ { 0, chair } }, {});
    check(sample(map, 5, -5) > sample(map, 0, 0) && sample(map, 0, 0) > 0, "foot darker than cushion");
    check(sample(map, 6, 5) > sample(map, 7, 5) && sample(map, 7, 5) > 0 && sample(map, 11, 5) == 0, "soft rim");
    check(FloorContactMap({ { 0, chair }, { 1, chair } }, {}).shade == map.shade, "overlap uses maximum");
    FloorContactMap clipped({ { 0, chair } }, { { true, 0.1f, -1, 1 }, { false, -0.1f, -1, 1 } });
    check(sample(clipped, -5, 5) == sample(map, -5, 5), "same room keeps its contact");
    check(sample(clipped, 4, 0) == 0 && sample(clipped, 0, -5) == 0, "both wall axes stop shade");

    FloorContact open;
    open.add({ -0.16f, -0.16f, 0.16f, 0.16f }, 0.372f);
    for (float s : { -0.145f, 0.145f }) {
        open.add({ s, -0.145f, s, 0.145f }, 0);
        open.add({ -0.145f, s, 0.145f, s }, 0);
    }
    FloorContactMap panels({ { 0, open } }, {});
    check(sample(panels, 0, 0) > 0, "open chair still shades the floor");
    for (int x : { -6, 5 }) {
        for (int z : { -6, 5 }) {
            check(sample(panels, x, z) > sample(panels, 0, z), "painted foot has a distinct contact");
        }
    }

    FloorContact bench;
    bench.add({ 12, -4, 12.5f, -3.75f }, 0);
    FloorContactMap row({ { 0, bench } }, {});
    check(sample(row, 490, -155) > 0 && sample(row, 500, -155) > 0 && sample(row, 504, -155) == 0,
        "shortened base stays at its fitted world position");
    FloorContact neighbour;
    neighbour.add({ 12.508f, -4, 13.008f, -3.75f }, 0);
    FloorContactMap joined({ { 0, bench }, { 1, neighbour } }, {});
    check(sample(joined, 499, -155) == sample(joined, 500, -155), "no stripe at a fitted joint");
    FloorContactMap behind({ { 0, open } }, { { true, 0.12f, -1, 1 } });
    check(sample(behind, 5, 5) == 0 && sample(behind, -6, 5) > 0, "wall clips the far pair of painted feet");
    return failures == 0 ? 0 : 1;
}
