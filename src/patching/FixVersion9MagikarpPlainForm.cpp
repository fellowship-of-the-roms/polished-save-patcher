#include "patching/FixVersion9MagikarpPlainForm.h"
#include "core/CommonPatchFunctions.h"
#include "core/PokemonRecords.h"
#include "patching/SaveRepair.h"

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
	auto repair = SaveRepair::forVersion9(oldsave, patchedsave);
	if (!repair.validate()) return false;

	patchBoxRecords(repair.target, repair.symbols, [](BoxMon& mon) { return repairForm(mon.species, mon.personality.form); });
	repairPartyAndDayCare(repair.target, repair.symbols, repairForm);
	repair.finish();
	return true;
}

} // namespace fixVersion9MagikarpPlainFormNamespace
