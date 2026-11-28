#include "patching/CenterWarpV9V10.h"
#include "patching/FixVersion9PCWarpID.h"

#include "patching/SaveRepair.h"

namespace fixVersion9PCWarpIDNamespace {

bool fixVersion9PCWarpID(SaveBinary& oldsave, SaveBinary& patchedsave) {
	auto repair = SaveRepair::forVersion9(oldsave, patchedsave);
	if (!repair.validate()) return false;

	if (!checkPokemonCenterUpstairs(repair.target, repair.symbols)) return false;
	if (!repairCenterWarpV9V10(repair.cursor, repair.symbols)) return true;
	repair.finish();
	return true;
}

} // namespace fixVersion9PCWarpIDNamespace
