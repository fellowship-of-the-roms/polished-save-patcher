#pragma once

#include "core/SaveBinary.h"

namespace fixVersion9RegisteredKeyItemsNamespace {

/// Clear invalid registered-item entries in a v9 save and update its checksums.
bool fixVersion9RegisteredKeyItems(SaveBinary& oldsave, SaveBinary& patchedsave);

} // namespace fixVersion9RegisteredKeyItemsNamespace
