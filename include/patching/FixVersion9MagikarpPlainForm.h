#pragma once

#include "core/SaveBinary.h"

namespace fixVersion9MagikarpPlainFormNamespace {

/// Repair v9 Magikarp records carrying the corrupt 0xff personality byte.
bool fixVersion9MagikarpPlainForm(SaveBinary& oldsave, SaveBinary& patchedsave);

} // namespace fixVersion9MagikarpPlainFormNamespace
