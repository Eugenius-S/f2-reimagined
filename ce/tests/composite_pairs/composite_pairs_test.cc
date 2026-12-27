#include "composite_pairs.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <limits>
#include <map>
#include <numeric>
#include <random>
#include <utility>
#include <vector>

struct Item {
    std::array<float, 4> rect;
    int file;
    bool tall;
};

using Pair = std::pair<std::size_t, std::size_t>;

static std::vector<Pair> referencePairs(const std::vector<Item>& items)
{
    std::vector<Pair> pairs;
    for (std::size_t a = 0; a < items.size(); ++a) {
        const auto& ra = items[a].rect;
        for (std::size_t b = a + 1; b < items.size(); ++b) {
            const auto& rb = items[b].rect;
            if (ra[0] <= rb[2] + 1.0f && rb[0] <= ra[2] + 1.0f
                && ra[1] <= rb[3] + 1.0f && rb[1] <= ra[3] + 1.0f) pairs.emplace_back(a, b);
        }
    }
    return pairs;
}

static std::vector<Pair> candidatePairs(const std::vector<Item>& items)
{
    std::vector<Pair> pairs;
    fallout::scene_renderer::compositeTouchingPairs(items.size(),
        [&](std::size_t i) { return items[i].rect.data(); },
        [&](std::size_t a, std::size_t b) { pairs.emplace_back(a, b); });
    return pairs;
}

struct Output { std::vector<int> roots; std::vector<int> groups; };

static Output grouping(const std::vector<Item>& items, const std::vector<Pair>& pairs, bool skipSingleFile)
{
    Output out;
    out.roots.resize(items.size());
    out.groups.assign(items.size(), -1);
    std::iota(out.roots.begin(), out.roots.end(), 0);
    if (items.size() < 2 || std::none_of(items.begin(), items.end(), [](const Item& i) { return i.tall; })) return out;
    if (skipSingleFile && std::all_of(items.begin() + 1, items.end(), [&](const Item& i) { return i.file == items[0].file; })) return out;
    auto root = [&](int k) {
        while (out.roots[k] != k) k = out.roots[k] = out.roots[out.roots[k]];
        return k;
    };
    for (const auto& p : pairs) out.roots[root(static_cast<int>(p.first))] = root(static_cast<int>(p.second));
    std::map<int, std::vector<int>> parts;
    for (std::size_t i = 0; i < items.size(); ++i) parts[root(static_cast<int>(i))].push_back(static_cast<int>(i));
    int groups = 0;
    for (const auto& [top, part] : parts) {
        if (part.size() < 2 || groups >= 254) continue;
        std::vector<int> files;
        for (int i : part) files.push_back(items[i].file);
        std::sort(files.begin(), files.end());
        if (std::adjacent_find(files.begin(), files.end()) != files.end()) continue;
        if (std::none_of(part.begin(), part.end(), [&](int i) { return items[i].tall; })) continue;
        for (int i : part) out.groups[i] = groups;
        ++groups;
    }
    return out;
}

static bool check(const char* name, const std::vector<Item>& items)
{
    const auto expected = referencePairs(items);
    const auto actual = candidatePairs(items);
    if (expected != actual) { std::fprintf(stderr, "%s: pair order mismatch\n", name); return false; }
    const Output base = grouping(items, expected, false);
    const Output candidate = grouping(items, actual, false);
    const Output skipped = grouping(items, actual, true);
    if (base.roots != candidate.roots || base.groups != candidate.groups || base.groups != skipped.groups) {
        std::fprintf(stderr, "%s: roots or groups mismatch\n", name); return false;
    }
    return true;
}

int main()
{
    if (!check("empty", {})) return 1;
    if (!check("edge", {{{-10, -10, 0, 0}, 1, true}, {{1, -3, 4, 1}, 2, false}, {{5.01f, -3, 8, 1}, 3, false}})) return 1;
    std::vector<Item> allSame(100, {{-2, -2, 2, 2}, 7, true});
    if (!check("one-file", allSame)) return 1;
    std::vector<Item> dense;
    for (int i = 0; i < 400; ++i) dense.push_back({{-1, -1, 1, 1}, i % 13, true});
    if (!check("dense", dense)) return 1;
    std::vector<Item> many;
    for (int i = 0; i < 700; ++i) many.push_back({{float(i * 10), -20, float(i * 10 + 2), -18}, i % 2, true});
    if (!check("sparse", many)) return 1;
    std::vector<Item> groups;
    for (int i = 0; i < 300; ++i) {
        const float x = float(i * 20 - 3000);
        groups.push_back({{x, 0, x + 4, 4}, i * 2, true});
        groups.push_back({{x + 5, 0, x + 8, 4}, i * 2 + 1, false});
    }
    if (!check("group-limit", groups)) return 1;
    auto special = many;
    special[7].rect[0] = std::numeric_limits<float>::quiet_NaN();
    special[8].rect[2] = std::numeric_limits<float>::infinity();
    if (!check("nonfinite", special)) return 1;
    std::mt19937 rng(0x472272);
    std::uniform_int_distribution<int> pos(-1000, 1000), size(0, 40), file(0, 25);
    for (int run = 0; run < 40; ++run) {
        std::vector<Item> random;
        for (int i = 0; i < 170; ++i) {
            const float x = static_cast<float>(pos(rng)), y = static_cast<float>(pos(rng));
            random.push_back({{x, y, x + size(rng), y + size(rng)}, file(rng), (i % 4) == 0});
        }
        if (!check("random", random)) return 1;
    }
    return 0;
}
