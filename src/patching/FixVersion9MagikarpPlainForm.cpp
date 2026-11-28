#include "patching/FixVersion9MagikarpPlainForm.h"
#include "core/CommonPatchFunctions.h"
#include "core/PokemonRecords.h"
#include "core/SymbolDatabaseContents.h"

namespace fixVersion9MagikarpPlainFormNamespace {
using namespace pokemon_record;
namespace {

/// Repair v9 Magikarp records carrying the corrupt 0xff personality byte.
bool repairForm(uint8_t species, FormFlags& form) {
	constexpr uint8_t MAGIKARP = 0x81;
	if (species != MAGIKARP || form.bits != 0xff) return false;
	form.bits = PLAIN_FORM;
	js_warning << "Found Magikarp with corrupted personality byte. Fixing, but gender information has been lost!" << std::endl;
	js_warning << "Alternatively, you can repatch from your original save file." << std::endl;
	return true;
}
} // namespace

bool fixVersion9MagikarpPlainForm(SaveBinary& oldsave, SaveBinary& patchedsave) {
	patchedsave = oldsave;

	SymbolDatabase sym9(version9_sym_data, version9_sym_len);

	uint16_t saveVersion = oldsave.getWordBE(SAVE_VERSION_ABS_ADDRESS);
	if (saveVersion != 0x09) {
		js_error << "Unsupported save version: " << std::hex << saveVersion << std::endl;
		return false;
	}

	const GameDataBlocks gameData(sym9);
	if (!gameData.verify(patchedsave)) return false;

	patchBoxRecords(patchedsave, sym9, [](BoxMon& mon) { return repairForm(mon.species, mon.personality.form); });
	repairPartyAndDayCare(patchedsave, sym9, repairForm);
	gameData.writeChecksums(patchedsave);
	return true;
}

} // namespace fixVersion9MagikarpPlainFormNamespace
