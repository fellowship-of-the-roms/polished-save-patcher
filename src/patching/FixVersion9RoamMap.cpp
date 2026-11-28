#include "patching/FixVersion9RoamMap.h"

#include "patching/SaveRepair.h"
#include "core/PokemonRecords.h"

namespace fixVersion9RoamMapNamespace {

bool fixVersion9RoamMap(SaveBinary& oldsave, SaveBinary& patchedsave) {
	auto repair = SaveRepair::forVersion9(oldsave, patchedsave);
	if (!repair.validate()) return false;

	pokemon_record::patchRoamers(repair.target, repair.symbols, [](pokemon_record::Roamer& mon) {
		if (mon.species && (mon.map_group || mon.map_number)) return false;
		constexpr uint8_t NO_MAP = 0xff;
		mon.setMap({NO_MAP, NO_MAP});
		return true;
	});
	repair.finish();
	return true;
}

} // namespace fixVersion9RoamMapNamespace
