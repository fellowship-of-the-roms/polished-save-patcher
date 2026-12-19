#ifndef PATCHVERSION9TO10_H
#define PATCHVERSION9TO10_H

#include "core/CommonPatchFunctions.h"

namespace patchVersion9to10Namespace {
	constexpr uint8_t TEXT_DELAY_MASK = 0x03;
	constexpr uint8_t ralphName[] = { 0x91, 0xA0, 0xAB, 0xAF, 0xA7, 0x53 };
	constexpr int NO_EXP_OPT = 2;
	constexpr int RESET_INIT_OPTS = 7;

	/// Translate events, mail text and option state from the v9 save into v10.
	bool patchVersion9to10(SaveBinary& save9, SaveBinary& save10);
}

#endif
