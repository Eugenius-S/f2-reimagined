#pragma once

#include "art.h"
#include "art_invalidation_path.h"
#include "platform_compat.h"

namespace fallout {

template <auto localize, typename Descriptions, typename Aliases>
inline int artAliasMatchesImpl(int fid, const void* context, const Descriptions& descriptions, const Aliases* aliases)
{
    const FrmId id(fid);
    if (!id.valid() || !objectTypeIsValid(id.objectType()) || id.frameId() < 0
        || id.frameId() >= descriptions[id.objectType()].fileNamesLength
        || descriptions[id.objectType()].fileNames == nullptr) return -1;
    if (id.objectType() == OBJ_TYPE_HEAD) {
        const int animation = static_cast<int>(id.animationType());
        if (animation < 0 || animation >= 12) return -1;
    }
    if (id.objectType() == OBJ_TYPE_CRITTER) {
        if (aliases == nullptr) return -1;
        const int alias = static_cast<int>(aliases[id.frameId()]);
        if (alias < 0 || alias >= descriptions[OBJ_TYPE_CRITTER].fileNamesLength) return -1;
    }
    const char* base = id.filePath();
    if (base == nullptr) return -1;
    const char* target = static_cast<const char*>(context);
    if (artInvalidationPathEqual(base, target)) return 1;
    char localized[COMPAT_MAX_PATH];
    if (localize(base, localized) && artInvalidationPathEqual(localized, target)) return 1;
    return 0;
}


} // namespace fallout
