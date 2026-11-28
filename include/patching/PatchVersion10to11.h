#pragma once

#include "core/SaveBinary.h"

namespace patchVersion10to11Namespace {

/// Migrate a released v10 upstairs save and write both v11 copies. Return false on invalid input.
bool patchVersion10to11(SaveBinary& save10, SaveBinary& save11);

}
