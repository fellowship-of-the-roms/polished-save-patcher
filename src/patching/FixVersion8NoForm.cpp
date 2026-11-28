#include "patching/FixVersion8NoForm.h"
#include "core/CommonPatchFunctions.h"
#include "core/PokemonRecords.h"
#include "core/SymbolDatabaseContents.h"

namespace fixVersion8NoFormNamespace {
using namespace pokemon_record;
namespace {

/// Restore PLAIN_FORM in v8 records whose form ID is zero, including active roamers.
bool repairForm(uint8_t, FormFlags& form) {
	if (form.id() != 0) return false;
	form.setForm(PLAIN_FORM);
	js_info << "Patched form from 0x00 to 0x01" << std::endl;
	return true;
}
} // namespace

bool fixVersion8NoForm(SaveBinary& oldsave, SaveBinary& patchedsave) {
	patchedsave = oldsave;

	SymbolDatabase sym8(version8_sym_data, version8_sym_len);

	uint16_t saveVersion = oldsave.getWordBE(SAVE_VERSION_ABS_ADDRESS);
	if (saveVersion != 0x08) {
		js_error << "Unsupported save version: " << std::hex << saveVersion << std::endl;
		return false;
	}

	const GameDataBlocks gameData(sym8);
	if (!gameData.verify(patchedsave)) return false;

	patchBoxRecords(patchedsave, sym8, [](BoxMon& mon) { return repairForm(mon.species, mon.personality.form); });
	repairPartyAndDayCare(patchedsave, sym8, repairForm);
	SaveBinary::Iterator cursor(patchedsave, 0);
	for (const auto name : {"wRoamMon1", "wRoamMon2", "wRoamMon3"}) {
		const auto address = sym8.getPokemonDataAddress(name);
		auto mon = loadStruct<Roamer>(cursor, address);
		if (mon.species && repairForm(mon.species, mon.personality.form)) writeStruct(cursor, address, mon);
	}
	gameData.writeChecksums(patchedsave);
	return true;
}

} // namespace fixVersion8NoFormNamespace
