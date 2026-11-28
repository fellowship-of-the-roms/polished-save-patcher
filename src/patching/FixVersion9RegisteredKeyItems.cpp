#include "patching/FixVersion9RegisteredKeyItems.h"

#include "patching/SaveRepair.h"

namespace fixVersion9RegisteredKeyItemsNamespace {

bool fixVersion9RegisteredKeyItems(SaveBinary& oldsave, SaveBinary& patchedsave) {
	auto repair = SaveRepair::forVersion9(oldsave, patchedsave);
	if (!repair.validate()) return false;

	const auto first = repair.symbols.getPokemonDataAddress("wRegisteredItems");
	for (unsigned slot = 0; slot < REGISTERED_ITEM_SLOTS; ++slot) {
		if (repair.target.getByte(first + slot) == 0xff) {
			js_info << "Clearing invalid registered item in slot " << slot << std::endl;
			repair.target.setByte(first + slot, 0);
		}
	}
	repair.finish();
	return true;
}

} // namespace fixVersion9RegisteredKeyItemsNamespace
