#ifndef PATCHVERSION9TO10_H
#define PATCHVERSION9TO10_H

#include "core/CommonPatchFunctions.h"

namespace patchVersion9to10Namespace {
	constexpr uint16_t INVALID_EVENT_FLAG = -1;
	constexpr int NUM_EVENTS = 0x8ff;
	constexpr uint8_t TEXT_DELAY_MASK = 0x03;
	constexpr uint8_t ralphName[] = { 0x91, 0xA0, 0xAB, 0xAF, 0xA7, 0x53 };
	constexpr int PLAYER_NAME_LENGTH = 8;
	constexpr int PARTY_LENGTH = 6;
	constexpr int NO_EXP_OPT = 2;
	constexpr int RESET_INIT_OPTS = 7;
	using mailmsg_struct_v10 = MailMessage;

	// Converts a version 9 event flag to a version 10 event flag
	uint16_t mapV9EventFlagToV10(uint16_t v9);

	/// Translate events, mail text and option state from the v9 save into v10.
	bool patchVersion9to10(SaveBinary& save9, SaveBinary& save10);

	/// Expand v9 mail text into its fixed-width v10 message field.
	mailmsg_struct_v10 convertMailmsgV9toV10(const mailmsg_struct_v10& mailmsg);

	/// Expand v9 n-grams and stop at the first text terminator or the supplied byte limit.
	std::vector<uint8_t> decodeV9ToChar(const uint8_t* data, size_t length);
}

#endif