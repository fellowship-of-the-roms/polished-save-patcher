#pragma once
#ifndef FIXVERSION9REGISTEREDKEYITEMS_H
#define FIXVERSION9REGISTEREDKEYITEMS_H

#include "core/SaveBinary.h"
#include "core/SymbolDatabase.h"
#include "core/PatcherConstants.h"
#include "core/CommonPatchFunctions.h"

namespace fixVersion9RegisteredKeyItemsNamespace {
	/// Clear invalid registered-item entries in a v9 save and update its checksums.
	bool fixVersion9RegisteredKeyItems(SaveBinary& oldsave, SaveBinary& patchedsave);
}
#endif