#include "patching/FixVersion8NoForm.h"
#include "core/CommonPatchFunctions.h"
#include "core/PokemonRecords.h"
#include "patching/SaveRepair.h"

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
	auto repair = SaveRepair::forVersion8(oldsave, patchedsave);
	if (!repair.validate()) return false;

	patchBoxRecords(repair.target, repair.symbols, [](BoxMon& mon) { return repairForm(mon.species, mon.personality.form); });
	repairPartyAndDayCare(repair.target, repair.symbols, repairForm);
	patchRoamers(repair.target, repair.symbols, [](Roamer& mon) {
		return mon.species && repairForm(mon.species, mon.personality.form);
	});
	repair.finish();
	return true;
}

} // namespace fixVersion8NoFormNamespace
