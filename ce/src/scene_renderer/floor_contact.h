#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <map>
#include <vector>

namespace fallout::scene_renderer::internal {

struct WallFace {
    bool alongZ; // the face's plane is x = at (it runs along z)
    float at, lo, hi;
};

struct ContactRect {
    float x0 = 50, z0 = 50, x1 = -50, z1 = -50;
    float area() const { return x1 > x0 && z1 > z0 ? (x1 - x0) * (z1 - z0) : 0; }
    void include(ContactRect r)
    {
        x0 = std::min(x0, r.x0);
        z0 = std::min(z0, r.z0);
        x1 = std::max(x1, r.x1);
        z1 = std::max(z1, r.z1);
    }
};

// The broadest low horizontal face covers the seat, including single
// sheets. Closed supports have soles. Open painted sides end at the feet.
struct FloorContact {
    std::vector<ContactRect> feet;
    ContactRect overhang, base;

    void add(ContactRect rect, float height)
    {
        if (rect.x0 < -50 || rect.z0 < -50 || rect.x1 > 50 || rect.z1 > 50
            || height < 0 || height > 0.4f) return;
        if (height == 0) {
            base.include(rect);
            if (rect.area() == 0) return;
            // Both triangles of a box face have the same bounds.
            if (!feet.empty() && feet.back().x0 == rect.x0 && feet.back().z0 == rect.z0
                && feet.back().x1 == rect.x1 && feet.back().z1 == rect.z1) return;
            feet.push_back(rect);
        } else if (rect.area() > overhang.area()) {
            overhang = rect;
        }
    }
};

struct FloorContactMap {
    // A texel is about 1.4 native pixels. Crop to the occupied area and
    // keep a transparent rim for linear filtering on both sides of the crop.
    static constexpr int scale = 40;
    int left = 0, top = 0, width = 0, height = 0;
    std::vector<unsigned char> shade;

    FloorContactMap(const std::map<std::size_t, FloorContact>& objects, const std::vector<WallFace>& walls)
    {
        ContactRect bounds;
        for (const auto& entry : objects) {
            const FloorContact& object = entry.second;
            if (object.base.area() == 0) continue;
            bounds.include(object.base);
            bounds.include(object.overhang);
        }
        if (bounds.x1 <= bounds.x0) return;
        constexpr int margin = 10;
        left = static_cast<int>(std::floor(bounds.x0 * scale)) - margin;
        top = static_cast<int>(std::floor(bounds.z0 * scale)) - margin;
        width = static_cast<int>(std::ceil(bounds.x1 * scale)) + margin - left;
        height = static_cast<int>(std::ceil(bounds.z1 * scale)) + margin - top;
        shade.resize(width * height);

        for (const auto& entry : objects) {
            const FloorContact& object = entry.second;
            if (object.base.area() == 0) continue;
            const auto centre = object.overhang.area() > 0 ? object.overhang : object.base;
            if (object.feet.empty()) {
                // Do not stamp solid stripes across the cutouts between legs.
                for (float x : { object.base.x0, object.base.x1 }) {
                    for (float z : { object.base.z0, object.base.z1 }) {
                        stamp({ x, z, x, z }, centre, walls, 0.0f, 0.095f, 150);
                    }
                }
            }
            for (auto foot : object.feet) stamp(foot, centre, walls, 0.0f, 0.08f, 150);
            if (object.overhang.area() > 0) stamp(centre, centre, walls, 0.09f, 0.19f, 90);
        }
    }

    void stamp(ContactRect r, ContactRect centre, const std::vector<WallFace>& walls,
        float inset, float reach, float strength)
    {
        const float cx = (r.x0 + r.x1) * 0.5f, cz = (r.z0 + r.z1) * 0.5f;
        const float rx = std::max(0.0f, (r.x1 - r.x0) * 0.5f - inset);
        const float rz = std::max(0.0f, (r.z1 - r.z0) * 0.5f - inset);
        float x0 = cx - rx - reach, x1 = cx + rx + reach;
        float z0 = cz - rz - reach, z1 = cz + rz + reach;
        // Clip to the object's side with room for the bilinear filter.
        for (const auto& wall : walls) {
            if (wall.alongZ ? wall.hi <= z0 || wall.lo >= z1 : wall.hi <= x0 || wall.lo >= x1) continue;
            const float axis = wall.alongZ ? centre.x0 + centre.x1 : centre.z0 + centre.z1;
            float& lo = wall.alongZ ? x0 : z0;
            float& hi = wall.alongZ ? x1 : z1;
            if (axis < 2 * wall.at) hi = std::min(hi, wall.at - 1.0f / scale);
            else lo = std::max(lo, wall.at + 1.0f / scale);
        }
        auto first = [](float p) { return static_cast<int>(std::ceil(p * scale - 0.5f)); };
        const int begin = first(x0), end = first(x1);
        for (int j = first(z0); j < first(z1); j++) {
            const float z = (j + 0.5f) / scale;
            const float dz = std::max(0.0f, std::abs(z - cz) - rz);
            for (int i = begin; i < end; i++) {
                const float x = (i + 0.5f) / scale;
                const float dx = std::max(0.0f, std::abs(x - cx) - rx);
                const float t = std::max(0.0f, 1.0f - std::sqrt(dx * dx + dz * dz) / reach);
                auto& value = shade[(j - top) * width + (i - left)];
                value = std::max(value, static_cast<unsigned char>(strength * t * t * (3 - 2 * t) + 0.5f));
            }
        }
    }
};

} // namespace fallout::scene_renderer::internal
