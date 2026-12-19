#include "patching/CenterWarpV8To10.h"
#include "patching/FixVersion9PCWarpID.h"

#include "patching/SaveRepair.h"

namespace fixVersion9PCWarpIDNamespace {

bool fixVersion9PCWarpID(SaveBinary& oldsave, SaveBinary& patchedsave) {
	auto repair = SaveRepair::forVersion9(oldsave, patchedsave);
	if (!repair.validate()) return false;

	if (!checkPokemonCenterUpstairs(repair.target, repair.symbols)) return false;
	repairCenterWarpV8To10(repair.cursor, repair.symbols);
	repair.finish();
	return true;
}

} // namespace fixVersion9PCWarpIDNamespace
