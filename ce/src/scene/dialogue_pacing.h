#ifndef FALLOUT_SCENE_DIALOGUE_PACING_H
#define FALLOUT_SCENE_DIALOGUE_PACING_H

#include <cstdint>

namespace fallout::scene {

bool dialogueMaySplitPacing(bool interactiveTalk);

// A configured limit up to 60 keeps the original dialog's 60 FPS policy.
inline bool dialoguePacingEligibleLimit(double fps)
{
    return fps == 0.0 || fps > 60.0;
}

// Run at most one ticker pass per frame. Allow one delayed tick for timer jitter.
class DialoguePacing {
public:
    void reset() { active_ = false; }
    bool tick(std::uint32_t now, bool split)
    {
        if (!split) { reset(); return true; }
        if (!active_) {
            active_ = true;
            last_ = now;
            phase_ = 0;
            return true;
        }
        const std::uint32_t elapsed = now - last_;
        last_ = now;
        if (elapsed >= 250) { phase_ = 0; return true; }
        phase_ += elapsed * 60;
        if (phase_ < 1000) return false;
        phase_ -= 1000;
        if (phase_ > 1000) phase_ = 1000;
        return true;
    }
private:
    std::uint32_t last_ = 0;
    std::uint32_t phase_ = 0;
    bool active_ = false;
};

} // namespace fallout::scene
#endif
