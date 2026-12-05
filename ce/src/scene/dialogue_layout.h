#ifndef FALLOUT_SCENE_DIALOGUE_LAYOUT_H
#define FALLOUT_SCENE_DIALOGUE_LAYOUT_H

#include <cstddef>
#include <functional>
#include <vector>

namespace fallout {
namespace scene {

struct DialogueOptionLayoutProbe {
    bool accepted = false;
    int estimatedBottom = 0;
    int drawnBottom = 0;
    int top = 0;
};

struct DialogueOptionPlacement {
    bool accepted = false;
    int top = 0;
};

struct DialogueLayout {
    std::vector<DialogueOptionPlacement> options;
    int groupGap = 0;
};

int dialogueOptionTextOffset(bool firstLine, bool bulletLead,
    int initialIndent, int bulletAdvance, int spaceAdvance);

// Returns a uniform modern-only gap that preserves every option accepted by
// the baseline layout. Bottom is exclusive, matching Rect and draw bounds.
int dialogueOptionGroupGap(const std::vector<DialogueOptionLayoutProbe>& options,
    int bottom, bool enabled);

// Simulates fit before drawing. Sharp text can reclaim gaps between options
// on a dense page and add spacing on a page with room.
DialogueLayout layoutDialogueOptions(std::size_t optionCount, int top, int bottom,
    bool enabled,
    const std::function<int(std::size_t, int)>& estimateBottom,
    const std::function<int(std::size_t, int)>& drawBottom);

} // namespace scene
} // namespace fallout

#endif // FALLOUT_SCENE_DIALOGUE_LAYOUT_H
