#pragma once

#include "core/SaveBinary.h"

namespace fixVersion8NoFormNamespace {

/// Restore PLAIN_FORM in v8 records whose form ID is zero, including active roamers.
bool fixVersion8NoForm(SaveBinary& oldsave, SaveBinary& patchedsave);

} // namespace fixVersion8NoFormNamespace
