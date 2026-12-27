#ifndef FALLOUT_COMPOSITE_PAIRS_H
#define FALLOUT_COMPOSITE_PAIRS_H

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numeric>
#include <utility>
#include <vector>

namespace fallout::scene_renderer {

// Calls connect(a, b) in exactly the original a-then-b order.
template <typename Rect, typename Connect>
void compositeTouchingPairs(std::size_t count, Rect rect, Connect connect)
{
    auto touches = [&](std::size_t a, std::size_t b) {
        const float* ra = rect(a);
        const float* rb = rect(b);
        return ra[0] <= rb[2] + 1.0f && rb[0] <= ra[2] + 1.0f
            && ra[1] <= rb[3] + 1.0f && rb[1] <= ra[3] + 1.0f;
    };
    auto original = [&] {
        for (std::size_t a = 0; a < count; ++a)
            for (std::size_t b = a + 1; b < count; ++b)
                if (touches(a, b)) connect(a, b);
    };
    if (count < 64) { original(); return; }
    for (std::size_t i = 0; i < count; ++i)
        for (int k = 0; k < 4; ++k)
            if (!std::isfinite(rect(i)[k])) { original(); return; }

    std::vector<std::size_t> order(count);
    std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
        const float x = rect(a)[0], y = rect(b)[0];
        return x < y || (x == y && a < b);
    });
    std::vector<std::pair<std::size_t, std::size_t>> pairs;
    constexpr std::size_t kLimit = 65536; // At most 1 MiB of pairs on x64.
    // Very dense sets are cheaper in the original loop. No union has
    // been performed yet, so fallback cannot change any group IDs.
    const std::size_t compareLimit = count * 256;
    std::size_t comparisons = 0;
    for (std::size_t i = 0; i < count; ++i) {
        const std::size_t left = order[i];
        for (std::size_t j = i + 1; j < count; ++j) {
            const std::size_t right = order[j];
            if (rect(right)[0] > rect(left)[2] + 1.0f) break;
            if (++comparisons > compareLimit) { original(); return; }
            const auto a = std::min(left, right), b = std::max(left, right);
            if (touches(a, b)) {
                if (pairs.size() == kLimit) { original(); return; }
                pairs.emplace_back(a, b);
            }
        }
    }
    std::sort(pairs.begin(), pairs.end());
    for (const auto& pair : pairs) connect(pair.first, pair.second);
}
}

#endif
