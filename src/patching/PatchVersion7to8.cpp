#include "patching/PatchVersion7to8.h"
#include "core/CommonPatchFunctions.h"
#include "core/SymbolDatabase.h"
#include "core/Logging.h"
#include "core/SymbolDatabaseContents.h"
#include <algorithm>

namespace patchVersion7to8Namespace {

namespace {
/// Species discovered while converting box, party, Day Care and Hall of Fame records.
struct DexEvidence {
	std::vector<uint16_t> seen, caught;
};

/// Combine the mapped v7 Pokédex with the species/form indexes found in stored Pokémon.
void rebuildDexFlags(SourceDest& sd, const char* name, const std::vector<uint16_t>& recorded) {
	const auto source = sd.sourceSym.getPokemonDataAddress(name);
	const auto dest = sd.destSym.getPokemonDataAddress(name);
	clearDataBlock(sd, dest, flag_array(NUM_UNIQUE_POKEMON_V8));
	for (uint16_t bit = 0; bit < NUM_POKEMON_V7; ++bit) {
		if (!isFlagBitSet(sd.sourceSave, source, bit)) continue;
		const uint16_t mappedBit = mapV7PkmnToV8(bit + 1) - 1;
		if (mappedBit != INVALID_SPECIES) setFlagBit(sd.destSave, dest, mappedBit);
	}
	for (const auto species : recorded) setFlagBit(sd.destSave, dest, static_cast<uint16_t>(species - 1));
}

/// Record native catches in the ROM's two flag bytes, in its species order.
void writeNativeCatchFlags(SourceDest& sd, const std::vector<uint16_t>& caught) {
	static constexpr uint16_t speciesByBit[] = {
		HO_OH_V8, LUGIA_V8, RAIKOU_V8, ENTEI_V8, SUICUNE_V8, ARTICUNO_V8, ZAPDOS_V8, MOLTRES_V8,
		MEW_V8, MEWTWO_V8, CELEBI_V8, SUDOWOODO_V8,
	};
	const auto first = sd.destSym.getPlayerDataAddress("wPlayerCaught");
	const auto second = sd.destSym.getPlayerDataAddress("wPlayerCaught2");
	sd.destSave.setByte(first, 0);
	sd.destSave.setByte(second, 0);
	for (unsigned bit = 0; bit < std::size(speciesByBit); ++bit) {
		if (std::find(caught.begin(), caught.end(), speciesByBit[bit]) != caught.end()) {
			setFlagBit(sd.destSave, bit < 8 ? first : second, bit % 8);
		}
	}
}

/// Expand the box database and convert every checksummed entry in the two source banks.
void migrateBoxes(SourceDest& sd, SaveBinary& save8, DexEvidence& evidence) {
	auto& [it7, it8, sym7, sym8] = sd;
	migrateBoxData(sd, "sNewBox");
	migrateBoxData(sd, "sBackupNewBox");

	// copy sBoxMons1 to sBoxMons1A
	js_info <<  "Copying from sBoxMons1 to sBoxMons1A..." << std::endl;
	copyDataBlock(sd, sym7.getSRAMAddress("sBoxMons1"), sym8.getSRAMAddress("sBoxMons1A"), MONDB_ENTRIES_A_V8 * sizeof(savemon_struct_v8));

	js_info << "Clearing " << "sBoxMons1B" << "..." << std::endl;
	clearDataBlock(sd, sym8.getSRAMAddress("sBoxMons1B"), MONDB_ENTRIES_B_V8 * sizeof(savemon_struct_v8));
	js_info << "Clearing " << "sBoxMons1C" << "..." << std::endl;
	clearDataBlock(sd, sym8.getSRAMAddress("sBoxMons1C"), MONDB_ENTRIES_C_V8 * sizeof(savemon_struct_v8));

	// copy sBoxMons2 to SBoxMons2A
	js_info <<  "Copying from sBoxMons2 to sBoxMons2A..." << std::endl;
	copyDataBlock(sd, sym7.getSRAMAddress("sBoxMons2"), sym8.getSRAMAddress("sBoxMons2A"), MONDB_ENTRIES_A_V8 * sizeof(savemon_struct_v8));

	js_info << "Clearing " << "sBoxMons2B" << "..." << std::endl;
	clearDataBlock(sd, sym8.getSRAMAddress("sBoxMons2B"), MONDB_ENTRIES_B_V8 * sizeof(savemon_struct_v8));
	js_info << "Clearing " << "sBoxMons2C" << "..." << std::endl;
	clearDataBlock(sd, sym8.getSRAMAddress("sBoxMons2C"), MONDB_ENTRIES_C_V8 * sizeof(savemon_struct_v8));

	savemon_struct_v8 savemon;
	// Patching sBoxMons1A if checksums match
	js_info <<  "Checking sBoxMons1A checksums..." << std::endl;
	for (int i = 0; i < MONDB_ENTRIES_A_V8; i++) {
		it8.seek(sym8.getSRAMAddress("sBoxMons1A") + i * sizeof(savemon_struct_v8));
		if (newboxChecksumMatches(save8, sym8.getSRAMAddress("sBoxMons1A") + i * sizeof(savemon_struct_v8))) {
			savemon = convertSavemonV7toV8(loadStruct<savemon_struct_v8>(it8, sym8.getSRAMAddress("sBoxMons1A") + i * sizeof(savemon_struct_v8)), evidence.seen, evidence.caught);
			writeStruct<savemon_struct_v8>(it8, sym8.getSRAMAddress("sBoxMons1A") + i * sizeof(savemon_struct_v8), savemon);
			// write the new checksum
			writeNewboxChecksum(save8, sym8.getSRAMAddress("sBoxMons1A") + i * sizeof(savemon_struct_v8));
		}
	}

	// Patching sBoxMons2A if checksums match
	js_info <<  "Checking sBoxMons2A checksums..." << std::endl;
	for (int i = 0; i < MONDB_ENTRIES_A_V8; i++) {
		it8.seek(sym8.getSRAMAddress("sBoxMons2A") + i * sizeof(savemon_struct_v8));
		if (newboxChecksumMatches(save8, sym8.getSRAMAddress("sBoxMons2A") + i * sizeof(savemon_struct_v8))) {
			savemon = convertSavemonV7toV8(loadStruct<savemon_struct_v8>(it8, sym8.getSRAMAddress("sBoxMons2A") + i * sizeof(savemon_struct_v8)), evidence.seen, evidence.caught);
			writeStruct<savemon_struct_v8>(it8, sym8.getSRAMAddress("sBoxMons2A") + i * sizeof(savemon_struct_v8), savemon);
			// write the new checksum
			writeNewboxChecksum(save8, sym8.getSRAMAddress("sBoxMons2A") + i * sizeof(savemon_struct_v8));
		}
	}
}

/// Move link records, facility state, mail and options into their v8 slots.
void migrateRecordsAndOptions(SourceDest& sd) {
	auto& [it7, it8, sym7, sym8] = sd;
	// copy from [sLinkBattleResults, sLinkBattleStatsEnd)
	js_info << "Copying from [sLinkBattleResults, sLinkBattleStatsEnd)" << std::endl;
	copyDataBlock(sd, sym7.getSRAMAddress("sLinkBattleResults"), sym8.getSRAMAddress("sLinkBattleResults"), sym7.getSRAMAddress("sLinkBattleStatsEnd") - sym7.getSRAMAddress("sLinkBattleResults"));

	// copy from [sBattleTowerChallengeState, sBT_OTMonParty3 + BATTLETOWER_PARTYDATA_SIZE]
	js_info << "Copying from [sBattleTowerChallengeState, sBT_OTMonParty3 + BATTLETOWER_PARTYDATA_SIZE]" << std::endl;
	copyDataBlock(sd, sym7.getSRAMAddress("sBattleTowerChallengeState"), sym8.getSRAMAddress("sBattleTowerChallengeState"), sym7.getSRAMAddress("sBT_OTMonParty3") + BATTLETOWER_PARTYDATA_SIZE + 1 - sym7.getSRAMAddress("sBattleTowerChallengeState"));

	// copy from [sPartyMail, sSaveVersion)
	js_info << "Copying from [sPartyMail, sSaveVersion)" << std::endl;
	copyDataBlock(sd, sym7.getSRAMAddress("sPartyMail"), sym8.getSRAMAddress("sPartyMail"), sym7.getSRAMAddress("sSaveVersion") - sym7.getSRAMAddress("sPartyMail"));

	// This SRAM area was already relocated. Convert its destination bytes in place.
	SourceDest mail{it8, it8, sym8, sym8};
	convertMailRecords(mail, convertMailmsgV7toV8);

	// copy from [sUpgradeStep, sWritingBackup]
	js_info << "Copying from [sUpgradeStep, sWritingBackup + 1]" << std::endl;
	copyDataBlock(sd, sym7.getSRAMAddress("sUpgradeStep"), sym8.getSRAMAddress("sUpgradeStep"), sym7.getSRAMAddress("sWritingBackup") + 1 - sym7.getSRAMAddress("sUpgradeStep"));

	// copy from [sRTCStatusFlags, sLuckyIDNumber]
	js_info << "Copying from [sRTCStatusFlags, sLuckyIDNumber]" << std::endl;
	copyDataBlock(sd, sym7.getSRAMAddress("sRTCStatusFlags"), sym8.getSRAMAddress("sRTCStatusFlags"), sym7.getSRAMAddress("sLuckyIDNumber") + 2 - sym7.getSRAMAddress("sRTCStatusFlags"));

	// copy from [sOptions, sGameData)
	js_info <<  "Copying from [sOptions, sGameData)" << std::endl;
	copyDataBlock(sd, sym7.getSRAMAddress("sOptions"), sym8.getSRAMAddress("sOptions"), sym7.getSRAMAddress("sGameData") - sym7.getSRAMAddress("sOptions"));

	// Reset NUZLOCKE bit to off; this becomes the affection option.
	js_info <<  "Resetting NUZLOCKE bit..." << std::endl;
	it8.resetBit(sym8.getOptionsAddress("wInitialOptions"), AFFECTION_OPT); // previously NUZLOCKE_OPT

	// Make sure wInitialOptions2 is clear in v8
	js_info <<  "Clearing wInitialOptions2..." << std::endl;
	it8.next();
	it8.setByte(0);

	// Set EVS_OPT_CLASSIC in wInitialOptions2 that is the lower two bits of wInitialOptions2 is 0b01
	js_info <<  "Setting EVS_OPT_CLASSIC..." << std::endl;
	it8.setBit(EVS_OPT_CLASSIC);

	// Reset Initial Options so the game asks the player to set them again.
	js_info <<  "Resetting Initial Options..." << std::endl;
	it8.setBit(RESET_INIT_OPTS);
}

/// Expand each object with its palette index and move the surrounding player state.
void migratePlayerObjects(SourceDest& sd, const SaveBinary& save7) {
	auto& [it7, it8, sym7, sym8] = sd;
	// copy from [wPlayerData, wObjectStructs)
	js_info <<  "Copying from [wPlayerData, wObjectStructs)" << std::endl;
	copyDataBlock(sd, sym7.getPlayerDataAddress("wPlayerData"), sym8.getPlayerDataAddress("wPlayerData"), sym7.getPlayerDataAddress("wObjectStructs") - sym7.getPlayerDataAddress("wPlayerData"));

	// clear unused bytes after wRTC, [wRTC + 4, wRTC + 8)
	js_info << "Clearing 4 unused bytes after wRTC" << std::endl;
	clearDataBlock(sd, sym8.getPlayerDataAddress("wRTC") + 4, 4);

	js_info <<  "Patching Object Structs..." << std::endl;

	// version 8 expanded each object struct by 1 byte to add the palette index byte at the end.
	// we need to copy the lower nybble of OBJECT_PALETTE_V7 to the new OBJECT_PAL_INDEX_V8
	// and then copy the rest of the object struct from version 7 to version 8
	for (int i = 0; i < NUM_OBJECT_STRUCTS; i++) {
		it7.seek(sym7.getPlayerDataAddress("wObjectStructs") + i * OBJECT_LENGTH_V7);
		it8.seek(sym8.getPlayerDataAddress("wObjectStructs") + i * OBJECT_LENGTH_V8);

		// string is equal to "wObject" + string(i) + "Structs"
		std::string objectStruct;
		if (i == 0) {
			objectStruct = "wPlayerStruct";
		} else {
			objectStruct = "wObject" + std::to_string(i) + "Struct";
		}
		// assert that current address is equal to objectStruct
		if (it7.getAddress() != sym7.getPlayerDataAddress(objectStruct)) {
			js_error <<  "Unexpected address for " << objectStruct << " in version 7 save file: " << std::hex << it7.getAddress() << ", expected: " << sym7.getPlayerDataAddress(objectStruct) << std::endl;
		}
		if (it8.getAddress() != sym8.getPlayerDataAddress(objectStruct)) {
			js_error <<  "Unexpected address for " << objectStruct << " in version 8 save file: " << std::hex << it8.getAddress() << ", expected: " << sym8.getPlayerDataAddress(objectStruct) << std::endl;
		}
		it8.copy(it7, OBJECT_LENGTH_V7);
		// copy the lower nybble of OBJECT_PALETTE_V7 to OBJECT_PAL_INDEX_V8
		uint8_t palette = save7.getByte(sym7.getPlayerDataAddress("wObjectStructs") + i * OBJECT_LENGTH_V7 + OBJECT_PALETTE_V7) & 0x0F;
		js_info <<  objectStruct << " Palette: " << std::hex << static_cast<int>(palette) << std::endl;
		it8.setByte(palette);
	}

	// copy from [wStoneTableAddress, wBattleFactorySwapCount]
	js_info <<  "Copying from [wStoneTableAddress, wBattleFactorySwapCount]" << std::endl;
	copyDataBlock(sd, sym7.getPlayerDataAddress("wObjectStructsEnd"), sym8.getPlayerDataAddress("wObjectStructsEnd"), sym7.getPlayerDataAddress("wBattleFactorySwapCount") + 1 - sym7.getPlayerDataAddress("wObjectStructsEnd"));

	// copy from [wMapObjects, wEnteredMapFromContinue)
	js_info <<  "Copying from [wMapObjects, wEnteredMapFromContinue)" << std::endl;
	copyDataBlock(sd, sym7.getPlayerDataAddress("wMapObjects"), sym8.getPlayerDataAddress("wMapObjects"), sym7.getPlayerDataAddress("wEnteredMapFromContinue") - sym7.getPlayerDataAddress("wMapObjects"));

	// copy it7 wEnteredMapFromContinue to it8 wEnteredMapFromContinue
	js_info <<  "Copy wEnteredMapFromContinue" << std::endl;
	copyDataByte(sd, sym7.getPlayerDataAddress("wEnteredMapFromContinue"), sym8.getPlayerDataAddress("wEnteredMapFromContinue"));

	js_info <<  "Copy wStatusFlags3" << std::endl;
	// copy it7 wStatusFlags3 to it8 wStatusFlags3
	copyDataByte(sd, sym7.getPlayerDataAddress("wStatusFlags3"), sym8.getPlayerDataAddress("wStatusFlags3"));

	// copy from [wTimeOfDayPal, wBadgesEnd)
	js_info <<  "Copying from [wTimeOfDayPal, wBadgesEnd)" << std::endl;
	copyDataBlock(sd, sym7.getPlayerDataAddress("wTimeOfDayPal"), sym8.getPlayerDataAddress("wTimeOfDayPal"), sym7.getPlayerDataAddress("wBadgesEnd") - sym7.getPlayerDataAddress("wTimeOfDayPal"));

	// clear unused bytes after wTimeOfDayPal, [wTimeOfDayPal + 1, wTimeOfDayPal + 5)
	js_info << "Clearing 4 unused bytes after wTimeOfDayPal" << std::endl;
	clearDataBlock(sd, sym8.getPlayerDataAddress("wTimeOfDayPal") + 1, 4);

	// clear save 8 [wPokemonJournals, wPokemonJournalsEnd)
	js_info <<  "Clearing save 8 [wPok****Journals, wPok****JournalsEnd)" << std::endl;
	clearDataBlock(sd, sym8.getPlayerDataAddress("wPokemonJournals"), sym8.getPlayerDataAddress("wPokemonJournalsEnd") - sym8.getPlayerDataAddress("wPokemonJournals"));

	// copy from [wPokemonJournals, wPokemonJournalsEnd)
	js_info <<  "Copying from [wPok****Journals, wPok****JournalsEnd)" << std::endl;
	copyDataBlock(sd, sym7.getPlayerDataAddress("wPokemonJournals"), sym8.getPlayerDataAddress("wPokemonJournals"), sym7.getPlayerDataAddress("wPokemonJournalsEnd") - sym7.getPlayerDataAddress("wPokemonJournals"));
}

/// Convert the key-item bitset and remap bag and PC item IDs.
void migrateInventory(SourceDest& sd) {
	auto& [it7, it8, sym7, sym8] = sd;
	// copy from [wTMsHMs, wTMsHMsEnd)
	js_info <<  "Copying from [wTMsHMs, wTMsHMsEnd)" << std::endl;
	copyDataBlock(sd, sym7.getPlayerDataAddress("wTMsHMs"), sym8.getPlayerDataAddress("wTMsHMs"), sym7.getPlayerDataAddress("wTMsHMsEnd") - sym7.getPlayerDataAddress("wTMsHMs"));

	// clear save 8 wKeyItems
	js_info <<  "Clearing save 8 [wKeyItems, wKeyItemsEnd)" << std::endl;
	clearDataBlock(sd, sym8.getPlayerDataAddress("wKeyItems"), sym8.getPlayerDataAddress("wKeyItemsEnd") - sym8.getPlayerDataAddress("wKeyItems"));

	js_info <<  "Patching wKeyItems..." << std::endl;
	it7.seek(sym7.getPlayerDataAddress("wKeyItems"));
	it8.seek(sym8.getPlayerDataAddress("wKeyItems"));
	// it7 wKeyItems is a bit flag array of NUM_KEY_ITEMS_V7 bits. If v7 bit is set, lookup the bit index in the map and write the index to the next byte in it8.
	for (int i = 0; i < NUM_KEY_ITEMS_V7; i++) {
		// check if the bit is set
		if (isFlagBitSet(it7, sym7.getPlayerDataAddress("wKeyItems"), i)) {
			// get the key item index is equal to the bit index
			uint8_t keyItemIndex = i;
			// map the version 7 key item to the version 8 key item
			uint8_t keyItemIndexV8 = mapV7KeyItemToV8(keyItemIndex);
			// if the key item is found write to the next byte in it8.
			if (keyItemIndexV8 != 0xFF) {
				// print found key itemv7 and converted key itemv8
				if (keyItemIndex != keyItemIndexV8){
					js_info <<  "Key Item " << std::hex << static_cast<int>(keyItemIndex) << " converted to " << std::hex << static_cast<int>(keyItemIndexV8) << std::endl;
				}
				it8.setByte(keyItemIndexV8);
				it8.next();
			} else {
				// warn we couldn't find v7 key item in v8
				js_error <<  "Key Item " << std::hex << keyItemIndex << " not found in version 8 key item list." << std::endl;
			}
		}
	}
	// write 0x00 to the end of wKeyItems
	it8.setByte(0x00);

	convertItemList(sd, sym7.getPlayerDataAddress("wNumItems"), sym7.getPlayerDataAddress("wItems"), sym8.getPlayerDataAddress("wNumItems"), sym8.getPlayerDataAddress("wItems"), "wItems");
	convertItemList(sd, sym7.getPlayerDataAddress("wNumMedicine"), sym7.getPlayerDataAddress("wMedicine"), sym8.getPlayerDataAddress("wNumMedicine"), sym8.getPlayerDataAddress("wMedicine"), "wMedicine");
	convertItemList(sd, sym7.getPlayerDataAddress("wNumBalls"), sym7.getPlayerDataAddress("wBalls"), sym8.getPlayerDataAddress("wNumBalls"), sym8.getPlayerDataAddress("wBalls"), "wBalls");
	convertItemList(sd, sym7.getPlayerDataAddress("wNumBerries"), sym7.getPlayerDataAddress("wBerries"), sym8.getPlayerDataAddress("wNumBerries"), sym8.getPlayerDataAddress("wBerries"), "wBerries");
	convertItemList(sd, sym7.getPlayerDataAddress("wNumPCItems"), sym7.getPlayerDataAddress("wPCItems"), sym8.getPlayerDataAddress("wNumPCItems"), sym8.getPlayerDataAddress("wPCItems"), "wPCItems");

	// copy from [wApricorns, wApricorns + NUM_APRICORNS)
	js_info << "Copying from [wApricorns, wApricorns + NUM_APRICORNS)" << std::endl;
	copyDataBlock(sd, sym7.getPlayerDataAddress("wApricorns"), sym8.getPlayerDataAddress("wApricorns"), NUM_APRICORNS);
}

/// Move persistent scenes, translate event IDs and initialize the Navel Rock event.
void migrateScenesAndEvents(SourceDest& sd) {
	auto& [it7, it8, sym7, sym8] = sd;
	// copy from [wPokegearFlags, wAlways0SceneID)
	js_info <<  "Copy from [wPok*gearFlags, wAlways0SceneID)" << std::endl;
	copyDataBlock(sd, sym7.getPlayerDataAddress("wPokegearFlags"), sym8.getPlayerDataAddress("wPokegearFlags"), sym7.getPlayerDataAddress("wAlways0SceneID") - sym7.getPlayerDataAddress("wPokegearFlags"));

	// clear byte before wMooMooBerries
	js_info << "Clearing byte before wMooMooBerries..." << std::endl;
	it8.setByte(sym8.getPlayerDataAddress("wMooMooBerries") - 1, 0x00);

	// copy from [wAlways0SceneID, wEcruteakHouseSceneID]
	js_info <<  "Copy from [wAlways0SceneID, wEcru****HouseSceneID]" << std::endl;
	copyDataBlock(sd, sym7.getPlayerDataAddress("wAlways0SceneID"), sym8.getPlayerDataAddress("wAlways0SceneID"), sym7.getPlayerDataAddress("wEcruteakHouseSceneID") + 1 - sym7.getPlayerDataAddress("wAlways0SceneID"));

	// clear wEcruteakPokecenter1FSceneID as it is no longer used
	js_info <<  "Clear wEcru********center1FSceneID..." << std::endl;
	it8.setByte(sym8.getPlayerDataAddress("wEcruteakHouseSceneID") + 1, 0x00);

	// copy from [wElmsLabSceneID, wEventFlags)
	js_info <<  "Copy from [wE***LabSceneID, wEventFlags)" << std::endl;
	copyDataBlock(sd, sym7.getPlayerDataAddress("wElmsLabSceneID"), sym8.getPlayerDataAddress("wElmsLabSceneID"), sym7.getPlayerDataAddress("wEventFlags") - sym7.getPlayerDataAddress("wElmsLabSceneID"));

	remapEventFlags(sd, NUM_EVENTS, flag_array(NUM_EVENTS), mapV7EventFlagToV8);

	// Initialize EVENT_CRYS_IN_NAVEL_ROCK
	js_info << "Initialize EVENT_CRYS_IN_NAVEL_ROCK..." << std::endl;
	setFlagBit(it8, sym8.getPlayerDataAddress("wEventFlags"), EVENT_CRYS_IN_NAVEL_ROCK);
}

/// Move the remaining player data and convert phone contacts to a bitset.
void migratePlayerProgress(SourceDest& sd) {
	auto& [it7, it8, sym7, sym8] = sd;
	// copy v7 wCurBox to v8 wCurBox
	js_info <<  "Copy wCurBox" << std::endl;
	copyDataByte(sd, sym7.getPlayerDataAddress("wCurBox"), sym8.getPlayerDataAddress("wCurBox"));

	// clear from [wUsedObjectPals, wNeededPalIndex]
	js_info <<  "Clear from [wUsedObjectPals, wNeededPalIndex]" << std::endl;
	clearDataBlock(sd, sym8.getPlayerDataAddress("wUsedObjectPals"), sym8.getPlayerDataAddress("wNeededPalIndex") + 1 - sym8.getPlayerDataAddress("wUsedObjectPals"));

	// set it8 wLoadedObjPal0-7 to -1
	js_info <<  "Set wLoadedObjPal0-7 to -1..." << std::endl;
	fillDataBlock(sd, sym8.getPlayerDataAddress("wLoadedObjPal0"), 8, 0xFF);

	// clear 70 bytes after wEmotePal
	js_info << "Clear 70 bytes after wEmotePal..." << std::endl;
	clearDataBlock(sd, sym8.getPlayerDataAddress("wEmotePal") + 1, 70);

	// copy from [wCelebiEvent, wCurMapCallbacksPointer]
	js_info <<  "Copy from [wCel***Event, wCurMapCallbacksPointer]" << std::endl;
	copyDataBlock(sd, sym7.getPlayerDataAddress("wCelebiEvent"), sym8.getPlayerDataAddress("wCelebiEvent"), sym7.getPlayerDataAddress("wCurMapCallbacksPointer") + 2 - sym7.getPlayerDataAddress("wCelebiEvent"));

	// clear byte before wDecoBed
	js_info << "Clear unused byte before wDecoBed..." << std::endl;
	it8.setByte(sym8.getPlayerDataAddress("wDecoBed") - 1, 0x00);

	// copy from wDecoBed to wFruitTreeFlags
	js_info <<  "Copy from wDecoBed to wFruitTreeFlags..." << std::endl;
	copyDataBlock(sd, sym7.getPlayerDataAddress("wDecoBed"), sym8.getPlayerDataAddress("wDecoBed"), sym7.getPlayerDataAddress("wFruitTreeFlags") - sym7.getPlayerDataAddress("wDecoBed"));

	// Copy wFruitTreeFlags
	js_info <<  "Copy wFruitTreeFlags..." << std::endl;
	copyDataBlock(sd, sym7.getPlayerDataAddress("wFruitTreeFlags"), sym8.getPlayerDataAddress("wFruitTreeFlags"), flag_array(NUM_FRUIT_TREES_V7));

	// clear 19 bytes after wFruitTreeFlags
	js_info << "Clear 19 bytes after wFruitTreeFlags..." << std::endl;
	clearDataBlock(sd, sym8.getPlayerDataAddress("wFruitTreeFlags") + flag_array(NUM_FRUIT_TREES_V8), 19);

	// Clear wNuzlockeLandmarkFlags
	js_info <<  "Clear wNuzlockeLandmarkFlags..." << std::endl;
	clearDataBlock(sd, it8.getAddress(), flag_array(NUM_LANDMARKS_V8));

	// Clear from [wHiddenGrottoContents, wCurHiddenGrotto]
	js_info <<  "Clear from [wHiddenGrottoContents, wCurHiddenGrotto]" << std::endl;
	clearDataBlock(sd, sym8.getPlayerDataAddress("wHiddenGrottoContents"), sym8.getPlayerDataAddress("wCurHiddenGrotto") + 1 - sym8.getPlayerDataAddress("wHiddenGrottoContents"));

	// copy from [wLuckyNumberDayBuffer, wPhoneList)
	js_info <<  "Copy from [wLuckyNumberDayBuffer, wPhoneList)" << std::endl;
	copyDataBlock(sd, sym7.getPlayerDataAddress("wLuckyNumberDayBuffer"), sym8.getPlayerDataAddress("wLuckyNumberDayBuffer"), sym7.getPlayerDataAddress("wPhoneList") - sym7.getPlayerDataAddress("wLuckyNumberDayBuffer"));

	// Clear v8 wPhoneList
	js_info <<  "Clear wPhoneList..." << std::endl;
	clearDataBlock(sd, sym8.getPlayerDataAddress("wPhoneList"), flag_array(NUM_PHONE_CONTACTS_V8));

	// wPhoneList has been converted to a bit flag array in version 8.
	// for each byte in v7 up to CONTACT_LIST_SIZE_V7, if the byte is non-zero, set the corresponding bit in v8
	js_info <<  "Patching wPhoneList..." << std::endl;
	it7.seek(sym7.getPlayerDataAddress("wPhoneList"));
	it8.seek(sym8.getPlayerDataAddress("wPhoneList"));
	for (int i = 0; i < CONTACT_LIST_SIZE_V7; i++) {
		// check if the byte is non-zero
		if (it7.getByte() != 0x00) {
			// map the version 7 contact to the version 8 contact
			uint8_t contactIndexV8 = it7.getByte();
			// print found contact v7 index
			js_info <<  "Found Contact Index " << std::hex << static_cast<int>(contactIndexV8) << std::endl;
			// seek to the byte containing the bit
			contactIndexV8--; // bit index starts at 0 not 1
			// set the bit
			setFlagBit(it8, sym8.getPlayerDataAddress("wPhoneList"), contactIndexV8);
		}
		it7.next();
	}

	// clear unused byte after wPhoneList (wPhoneListEnd)
	js_info << "Clear unused byte after wPhoneList..." << std::endl;
	it8.setByte(sym8.getPlayerDataAddress("wPhoneListEnd"), 0x00);

	// copy from [wParkBallsRemaining, wPlayerDataEnd)
	js_info <<  "Copy from [wParkBallsRemaining, wPlayerDataEnd)" << std::endl;
	copyDataBlock(sd, sym7.getPlayerDataAddress("wParkBallsRemaining"), sym8.getPlayerDataAddress("wParkBallsRemaining"), sym7.getPlayerDataAddress("wPlayerDataEnd") - sym7.getPlayerDataAddress("wParkBallsRemaining"));
}

/// Translate Fly flags and persistent map references into the new map layout.
void migrateMapData(SourceDest& sd) {
	auto& [it7, it8, sym7, sym8] = sd;
	// clear wVisitedSpawns in v8 before patching
	js_info <<  "Clear wVisitedSpawns..." << std::endl;
	clearDataBlock(sd, sym8.getMapDataAddress("wVisitedSpawns"), flag_array(NUM_SPAWNS_V8));

	// wVisitedSpawns is a flag_array of NUM_SPAWNS bits. If v7 bit is set, lookup the bit index in the map and set the corresponding bit in v8
	js_info <<  "Patching wVisitedSpawns..." << std::endl;
	it7.seek(sym7.getMapDataAddress("wVisitedSpawns"));
	it8.seek(sym8.getMapDataAddress("wVisitedSpawns"));
	// print current address
	js_info <<  "Current Address: " << std::hex << it7.getAddress() << std::endl;
	for (int i = 0; i < NUM_SPAWNS_V7; i++) {
		// check if the bit is set
		if (isFlagBitSet(it7, sym7.getMapDataAddress("wVisitedSpawns"), i)) {
			// get the spawn index is equal to the bit index
			uint8_t spawnIndex = i;
			// map the version 7 spawn to the version 8 spawn
			uint8_t spawnIndexV8 = mapV7SpawnToV8(spawnIndex);
			// if the spawn is found set the corresponding bit in it8
			if (spawnIndexV8 != 0xFF) {
				// print found spawnv7 and converted spawnv8
				if (spawnIndex != spawnIndexV8){
					js_info <<  "Spawn " << std::hex << static_cast<int>(spawnIndex) << " converted to " << std::hex << static_cast<int>(spawnIndexV8) << std::endl;
				}
				// set the bit
				setFlagBit(it8, sym8.getMapDataAddress("wVisitedSpawns"), spawnIndexV8);
			}
		}
	}

	// Copy from [wDigWarpNumber, wCurMapDataEnd)
	js_info <<  "Copy from [wDigWarpNumber, wCurMapDataEnd)" << std::endl;
	copyDataBlock(sd, sym7.getMapDataAddress("wDigWarpNumber"), sym8.getMapDataAddress("wDigWarpNumber"), sym7.getMapDataAddress("wCurMapDataEnd") - sym7.getMapDataAddress("wDigWarpNumber"));

	mapAndWriteMapGroupNumber(sd, sym7.getMapDataAddress("wDigMapGroup"), sym8.getMapDataAddress("wDigMapGroup"), sym7.getMapDataAddress("wDigMapNumber"), sym8.getMapDataAddress("wDigMapNumber"), "wDigMap");
	mapAndWriteMapGroupNumber(sd, sym7.getMapDataAddress("wBackupMapGroup"), sym8.getMapDataAddress("wBackupMapGroup"), sym7.getMapDataAddress("wBackupMapNumber"), sym8.getMapDataAddress("wBackupMapNumber"), "wBackupMap");
	mapAndWriteMapGroupNumber(sd, sym7.getMapDataAddress("wLastSpawnMapGroup"), sym8.getMapDataAddress("wLastSpawnMapGroup"), sym7.getMapDataAddress("wLastSpawnMapNumber"), sym8.getMapDataAddress("wLastSpawnMapNumber"), "wLastSpawnMap");
	mapAndWriteMapGroupNumber(sd, sym7.getMapDataAddress("wMapGroup"), sym8.getMapDataAddress("wMapGroup"), sym7.getMapDataAddress("wMapNumber"), sym8.getMapDataAddress("wMapNumber"), "wMap");
}

/// Convert the party, Day Care and contest records and move the surrounding Pokémon data.
void migratePartyAndDayCare(SourceDest& sd, DexEvidence& evidence) {
	auto& [it7, it8, sym7, sym8] = sd;
	// Copy wPartyCount
	js_info <<  "Copy wPartyCount..." << std::endl;
	copyDataByte(sd, sym7.getPokemonDataAddress("wPartyCount"), sym8.getPokemonDataAddress("wPartyCount"));

	// clear 7 unused bytes after wPartyCount
	js_info << "Clear 7 unused bytes after wPartyCount..." << std::endl;
	clearDataBlock(sd, sym8.getPokemonDataAddress("wPartyCount") + 1, 7);

	// copy wPartyMons sizeof(party_struct_v7) * PARTY_LENGTH
	js_info <<  "Copy wPartyMons..." << std::endl;
	copyDataBlock(sd, sym7.getPokemonDataAddress("wPartyMons"), sym8.getPokemonDataAddress("wPartyMons"), sizeof(party_struct_v8) * PARTY_LENGTH);

	party_struct_v8 partymon;
	// fix the party mons
	js_info <<  "Fix party mons..." << std::endl;
	for (int i = 0; i < PARTY_LENGTH; i++) {
		uint16_t species = it8.getByte(sym8.getPokemonDataAddress("wPartyMons") + i * sizeof(party_struct_v8));
		if (species == 0x00) {
			continue;
		}
		partymon = convertPartyV7toV8(loadStruct<party_struct_v8>(it8, sym8.getPokemonDataAddress("wPartyMons") + i * sizeof(party_struct_v8)), evidence.seen, evidence.caught);
		writeStruct<party_struct_v8>(it8, sym8.getPokemonDataAddress("wPartyMons") + i * sizeof(party_struct_v8), partymon);
	}

	// copy wPartyMonOTs
	js_info <<  "Copy wPartyMonOTs..." << std::endl;
	copyDataBlock(sd, sym7.getPokemonDataAddress("wPartyMonOTs"), sym8.getPokemonDataAddress("wPartyMonOTs"), PARTY_LENGTH * (PLAYER_NAME_LENGTH + 3));

	// copy wPartyMonNicknames PARTY_LENGTH * MON_NAME_LENGTH
	js_info <<  "Copy wPartyMonNicknames..." << std::endl;
	copyDataBlock(sd, sym7.getPokemonDataAddress("wPartyMonNicknames"), sym8.getPokemonDataAddress("wPartyMonNicknames"), MON_NAME_LENGTH * PARTY_LENGTH);

	// clear unused byte after wPartyMonNicknames
	js_info << "Clear unused byte after wPartyMonNicknames..." << std::endl;
	it8.setByte(sym8.getPokemonDataAddress("wPartyMonNicknamesEnd"), 0x00);

	// We will convert the pokedex caught flags last as we need the full list of caught mons

	// clear unused byte after wPokedexCaught
	js_info << "Clear unused byte after wPok*dexCaught..." << std::endl;
	it8.setByte(sym8.getPokemonDataAddress("wEndPokedexCaught"), 0x00);

	// We will convert the pokedex seen flags last as we need the full list of seen mons

	// clear unused byte after wPokedexSeen
	js_info << "Clear unused byte after wPok*dexSeen..." << std::endl;
	it8.setByte(sym8.getPokemonDataAddress("wEndPokedexSeen"), 0x00);

	// copy wUnlockedUnowns
	js_info <<  "Copy wUnlockedUnowns..." << std::endl;
	copyDataByte(sd, sym7.getPokemonDataAddress("wUnlockedUnowns"), sym8.getPokemonDataAddress("wUnlockedUnowns"));

	// clear 2 unused bytes after wUnlockedUnowns
	js_info << "Clear 2 unused bytes after wUnlockedUnowns..." << std::endl;
	clearDataBlock(sd, sym8.getPokemonDataAddress("wUnlockedUnowns") + 1, 2);

	// Copy from [wDayCareMan, wBreedMon2 + sizeof(breed_struct_mon)
	js_info <<  "Copy [wDayCareMan, wBreedMon2 + sizeof(breed_struct_mon)" << std::endl;
	copyDataBlock(sd, sym7.getPokemonDataAddress("wDayCareMan"), sym8.getPokemonDataAddress("wDayCareMan"), sym7.getPokemonDataAddress("wBreedMon2") + sizeof(breedmon_struct_v8) - sym7.getPokemonDataAddress("wDayCareMan"));

	breedmon_struct_v8 breedmon;
	// fix and copy wBreedMon1
	js_info <<  "fix and copy wBreedMon1..." << std::endl;
	uint16_t species = it8.getByte(sym8.getPokemonDataAddress("wBreedMon1Species"));
	if (species != 0x00) {
		breedmon = convertBreedmonV7toV8(loadStruct<breedmon_struct_v8>(it8, sym8.getPokemonDataAddress("wBreedMon1")), evidence.seen, evidence.caught);
		writeStruct<breedmon_struct_v8>(it8, sym8.getPokemonDataAddress("wBreedMon1"), breedmon);
	}

	// fix wBreedMon2...
	js_info <<  "Fix wBreedMon2Species..." << std::endl;
	species = it8.getByte(sym8.getPokemonDataAddress("wBreedMon2Species"));
	if (species != 0x00) {
		breedmon = convertBreedmonV7toV8(loadStruct<breedmon_struct_v8>(it8, sym8.getPokemonDataAddress("wBreedMon2")), evidence.seen, evidence.caught);
		writeStruct<breedmon_struct_v8>(it8, sym8.getPokemonDataAddress("wBreedMon2"), breedmon);
	}

	// Clear from [wLevelUpMonNickname to wBugContestBackupPartyCount)
	js_info <<  "Clear from [wLevelUpMonNickname to wBugContestBackupPartyCount)" << std::endl;
	clearDataBlock(sd, sym8.getPokemonDataAddress("wLevelUpMonNickname"), sym8.getPokemonDataAddress("wBugContestBackupPartyCount") - sym8.getPokemonDataAddress("wLevelUpMonNickname"));

	// Clear wBugContestBackupPartyCount
	js_info <<  "Clear wBugContestBackupPartyCount..." << std::endl;
	it8.setByte(sym8.getPokemonDataAddress("wBugContestBackupPartyCount"), 0x00);

	// copy from wContestMon to wPokemonDataEnd
	js_info <<  "Copy from wContestMon to w****monDataEnd..." << std::endl;
	copyDataBlock(sd, sym7.getPokemonDataAddress("wContestMon"), sym8.getPokemonDataAddress("wContestMon"), sym7.getPokemonDataAddress("wPokemonDataEnd") - sym7.getPokemonDataAddress("wContestMon"));

	// fix wContestMonSpecies and wContestMonExtSpecies
	js_info <<  "Fix wContestMon..." << std::endl;
	species = it8.getByte(sym8.getPokemonDataAddress("wContestMonSpecies"));
	if (species != 0x00) {
		partymon = convertPartyV7toV8(loadStruct<party_struct_v8>(it8, sym8.getPokemonDataAddress("wContestMon")), evidence.seen, evidence.caught);
		writeStruct<party_struct_v8>(it8, sym8.getPokemonDataAddress("wContestMon"), partymon);
	}

	mapAndWriteMapGroupNumber(sd, sym7.getPokemonDataAddress("wDunsparceMapGroup"), sym8.getPokemonDataAddress("wDunsparceMapGroup"), sym7.getPokemonDataAddress("wDunsparceMapNumber"), sym8.getPokemonDataAddress("wDunsparceMapNumber"), "wDunsp****");

	for (const auto name : {"wRoamMon1", "wRoamMon2", "wRoamMon3"}) {
		const auto address = sym8.getPokemonDataAddress(name);
		auto roamer = loadStruct<roam_struct_v8>(it8, address);
		js_info << "Fix " << name << "..." << std::endl;
		if (roamer.species != 0) {
			roamer = convertRoamV7toV8(roamer);
		} else {
			roamer.setMap({0xff, 0xff});
		}
		writeStruct(it8, address, roamer);
	}

	// clear 4 unused bytes after wRoamMon3
	js_info << "Clear 4 unused bytes after wRoamMon3..." << std::endl;
	clearDataBlock(sd, sym8.getPokemonDataAddress("wRoamMon3") + sizeof(roam_struct_v8), 4);

	// fix wRegisteredItems...
	js_info << "Fix wRegisteredItems..." << std::endl;
	for (int i = 0; i < 4; i++) {
		uint8_t item = it8.getByte(sym8.getPokemonDataAddress("wRegisteredItems") + i);
		if (item == 0x00) { continue; }
		item = mapV7KeyItemToV8(item - 1);
		if (item != 0xFF) {
			it8.setByte(sym8.getPokemonDataAddress("wRegisteredItems") + i, item);
		} else {
			js_warning << "Registered Item " << std::hex << static_cast<int>(it8.getByte(sym8.getPokemonDataAddress("wRegisteredItems") + i)) << " not found in version 8 key item list." << std::endl;
			it8.setByte(sym8.getPokemonDataAddress("wRegisteredItems") + i, 0x00);
		}
	}
}

/// Preserve the historical backup snapshot and collect Pokédex evidence from Hall of Fame teams.
void migrateHallOfFame(SourceDest& sd, SaveBinary& save8, DexEvidence& evidence) {
	auto& [it7, it8, sym7, sym8] = sd;
	// copy sCheckValue2
	js_info <<  "Copy sCheckValue2..." << std::endl;
	copyDataByte(sd, sym7.getSRAMAddress("sCheckValue2"), sym8.getSRAMAddress("sCheckValue2"));

	// copy it8 Save to it8 Backup Save
	js_info <<  "Copy Main Save to Backup Save..." << std::endl;
	for (int i = 0; i < sym8.getSRAMAddress("sCheckValue2") + 1 - sym8.getSRAMAddress("sOptions"); i++) {
		save8.setByte(sym8.getSRAMAddress("sBackupOptions") + i, save8.getByte(sym8.getSRAMAddress("sOptions") + i));
	}

	// copy from sHallOfFame to sHallOfFameEnd
	js_info <<  "Copy from sHallOfFame to sHallOfFameEnd..." << std::endl;
	copyDataBlock(sd, sym7.getSRAMAddress("sHallOfFame"), sym8.getSRAMAddress("sHallOfFame"), sym8.getSRAMAddress("sHallOfFameEnd") - sym8.getSRAMAddress("sHallOfFame"));

	const auto firstTeam = sym8.getSRAMAddress("sHallOfFame");
	for (int team = 0; team < NUM_HOF_TEAMS_V8; ++team) {
		const auto address = firstTeam + team * sizeof(pokemon_record::HallOfFameTeam);
		auto record = loadStruct<pokemon_record::HallOfFameTeam>(it8, address);
		for (auto& mon : record.party) {
			if (mon.species != 0) mon = convertHofmonV7toV8(mon, evidence.seen, evidence.caught);
		}
		writeStruct(it8, address, record);
	}
}

} // namespace

bool patchVersion7to8(SaveBinary& save7, SaveBinary& save8) {
	// copy the old save file to the new save file
	save8 = save7;

	// create the iterators
	SaveBinary::Iterator it7(save7, 0);
	SaveBinary::Iterator it8(save8, 0);

	// Load the version 7 and version 8 sym files
	SymbolDatabase sym7(version7_sym_data, version7_sym_len);
	SymbolDatabase sym8(version8_sym_data, version8_sym_len);

	SourceDest sd = {it7, it8, sym7, sym8};

	if (!GameDataBlocks(sym7).verify(save7)) return false;

	// check if the player in the PKMN Center 2nd Floor
	uint8_t map_group = it7.getByte(sym7.getMapDataAddress("wMapGroup"));
	it7.next();
	uint8_t map_num = it7.getByte();
	if (map_group != MON_CENTER_2F_GROUP || map_num != MON_CENTER_2F_MAP) {
		js_error <<  "Player is not in the PKMN Center 2nd Floor. Go to where you heal in game, and head upstairs. Then re-save your game and try again." << std::endl;
		return false;
	}

	// Due to a change in map blocks for the SHAMOUTI_POKECENTER, we don't support saving here.
	uint8_t prev_map_group = it7.getByte(sym7.getMapDataAddress("wBackupMapGroup"));
	uint8_t prev_map_num = it7.getByte(sym7.getMapDataAddress("wBackupMapNumber"));
	if (prev_map_group == SHAMOUTI_POKECENTER_1F.first && prev_map_num == SHAMOUTI_POKECENTER_1F.second) {
		js_error << "Due to a change in map blocks, we cannot support saving in the Shamouti PKMN center!" << std::endl;
		return false;
	}

	DexEvidence evidence;
	migrateBoxes(sd, save8, evidence);
	migrateRecordsAndOptions(sd);
	migratePlayerObjects(sd, save7);
	migrateInventory(sd);
	migrateScenesAndEvents(sd);
	migratePlayerProgress(sd);
	migrateMapData(sd);
	migratePartyAndDayCare(sd, evidence);
	migrateHallOfFame(sd, save8, evidence);
	rebuildDexFlags(sd, "wPokedexCaught", evidence.caught);
	rebuildDexFlags(sd, "wPokedexSeen", evidence.seen);
	writeNativeCatchFlags(sd, evidence.caught);

	clearCachedSceneScripts(it8, sym8);

	// write the new save version number big endian
	js_info <<  "Write new save version number..." << std::endl;
	uint16_t new_save_version = 0x08;
	save8.setWordBE(SAVE_VERSION_ABS_ADDRESS, new_save_version);

	// Copy sGameData to sBackupGameData
	js_info << "Copy sGameData to sBackupGameData..." << std::endl;
	copyDataBlock(sd, sym8.getSRAMAddress("sGameData"), sym8.getSRAMAddress("sBackupGameData"), sym8.getSRAMAddress("sGameDataEnd") - sym8.getSRAMAddress("sGameData"));

	// write new checksums to the version 8 save file
	js_info <<  "Write new checksums..." << std::endl;
	GameDataBlocks(sym8).writeChecksums(save8);

	// write the modified save file to the output file and print success message
	js_info <<  "Sucessfully patched to 3.0.0 save version 8!" << std::endl;
	return true;
}

// Writes the default box name for the given box number
void writeDefaultBoxName(SaveBinary::Iterator& it, int boxNum) {
	// '  BOX XX' where XX is the box number
	uint8_t box_name_char[] = {0x7f, 0x7f, 0x81, 0xae, 0xb7, 0x7f, static_cast<uint8_t>(0xe0 + (boxNum / 10)), static_cast<uint8_t>(0xe0 + (boxNum % 10))};
	for (uint8_t box_char : box_name_char) {
		it.setByte(box_char);
		it.next();
	}
}

// Migrate the newbox box data from version 7 to version 8
void migrateBoxData(SourceDest &sd, const std::string &prefix) {
	// Clear the boxes
	js_info << "Clearing v8 " << prefix << " boxes..." << std::endl;
	for (int n = 1; n < NUM_BOXES_V8 + 1; n++) {
		clearDataBlock(sd, sd.destSym.getSRAMAddress(prefix + std::to_string(n)), NEWBOX_SIZE);
	}

	// Copy the boxes
	for (int n = 1; n < NUM_BOXES_V7 + 1; n++) {
		js_info << "Copying v7 " << prefix << n << " to v8..." << std::endl;
		copyDataBlock(sd, sd.sourceSym.getSRAMAddress(prefix + std::to_string(n)), sd.destSym.getSRAMAddress(prefix + std::to_string(n)), NEWBOX_SIZE);
	}

	// Write default box names from NUM_BOXES_V7 + 1 to NUM_BOXES_V8
	js_info <<  "Writing " << prefix << " default box names..." << std::endl;
	for (int n = NUM_BOXES_V7 + 1; n < NUM_BOXES_V8 + 1; n++) {
		sd.destSave.seek(sd.destSym.getSRAMAddress(prefix + std::to_string(n) + "Name"));
		js_info <<  "Writing default box name for " << prefix << n << "..." << std::endl;
		writeDefaultBoxName(sd.destSave, n);
	}

	// convert pc box themes
	js_info <<  "Converting " << prefix << " box themes..." << std::endl;
	for (int n = 1; n < NUM_BOXES_V8 + 1; n++) {
		uint8_t theme = sd.destSave.getByte(sd.destSym.getSRAMAddress(prefix + std::to_string(n) + "Theme"));
		uint8_t theme_v8 = mapV7ThemeToV8(theme);
		if (theme != theme_v8) {
			js_info <<  "Theme " << std::hex << static_cast<int>(theme) << " converted to " << std::hex << static_cast<int>(theme_v8) << std::endl;
			sd.destSave.setByte(theme_v8);
		}
	}
}

// a helper function to convert item lists
void convertItemList(SourceDest &sd, uint32_t numItemsAddr7, uint32_t itemsAddr7, uint32_t numItemsAddr8, uint32_t itemsAddr8, const std::string &itemListName){
	js_info << "Copy " << itemListName << "..." << std::endl;

	// Set iterators to the number-of-items address
	sd.sourceSave.seek(numItemsAddr7);
	uint8_t numItemsV7 = sd.sourceSave.getByte();
	uint8_t numItemsV8 = 0;
	sd.destSave.setByte(numItemsAddr8, numItemsV7);
	sd.sourceSave.next();
	sd.destSave.next();

	js_info << "Patching " << itemListName << "..." << std::endl;
	for (int i = 0; i < numItemsV7 + 1; i++) {
		uint8_t itemIDV7 = sd.sourceSave.getByte();
		sd.sourceSave.next();
		if (itemIDV7 == 0xFF) {
			sd.destSave.setByte(0xFF);
			break;
		}

		uint8_t itemIDV8 = mapV7ItemToV8(itemIDV7);
		if (itemIDV8 != 0xFF) {
			if (itemIDV7 != itemIDV8) {
				js_info << "Item " << std::hex << static_cast<int>(itemIDV7) << " converted to " << std::hex << static_cast<int>(itemIDV8) << std::endl;
			}
			numItemsV8++;
			sd.destSave.setByte(itemIDV8);
			sd.destSave.next();
			// copy quantity
			sd.destSave.setByte(sd.sourceSave.getByte());
			sd.sourceSave.next();
			sd.destSave.next();
		} else {
			js_error << "Item " << std::hex << static_cast<int>(itemIDV7) << " not found in version 8 item list." << std::endl;
			// skip quantity
			sd.sourceSave.next();
			sd.destSave.next();
		}
	}
	// Update number of items in v8
	sd.destSave.setByte(numItemsAddr8, numItemsV8);
}

// Helper to map a map group/number pair
void mapAndWriteMapGroupNumber(SourceDest &sd, uint32_t mapGroupAddr7, uint32_t mapGroupAddr8, uint32_t mapNumberAddr7, uint32_t mapNumberAddr8, const std::string &mapName) {
	uint8_t groupV7 = sd.sourceSave.getByte(mapGroupAddr7);
	uint8_t numberV7 = sd.sourceSave.getByte(mapNumberAddr7);
	js_info << "Patching " << mapName << "..." << std::endl;
	js_info << "V7 Group " << std::hex << static_cast<int>(groupV7) << " V7 Number " << std::hex << static_cast<int>(numberV7) << std::endl;
	auto v8Map = mapv7toV8(groupV7, numberV7);
	if (groupV7 != std::get<0>(v8Map) || numberV7 != std::get<1>(v8Map)) {
		js_info << mapName << " Group " << std::hex << static_cast<int>(groupV7)
				<< " Number " << std::hex << static_cast<int>(numberV7)
				<< " converted to Group " << std::hex << (int)std::get<0>(v8Map)
				<< " Number " << std::hex << (int)std::get<1>(v8Map) << std::endl;
	}
	sd.destSave.setByte(mapGroupAddr8, std::get<0>(v8Map));
	sd.destSave.setByte(mapNumberAddr8, std::get<1>(v8Map));
}

namespace {
/// Translate the common fields of breed_struct and savemon_struct. Starting from the
/// original record preserves each format's distinct PP, stat, name and extra bytes.
template <typename Mon>
Mon convertStoredMon(const Mon& old, std::vector<uint16_t>& seen, std::vector<uint16_t>& caught) {
	const auto species = mapV7PkmnToV8(old.species);
	if (species == INVALID_SPECIES) {
		js_error << "Unmapped v7 species " << std::hex << static_cast<int>(old.species) << std::endl;
		return old;
	}
	Mon result = old;
	auto& form = result.personality.form;
	form.setSpeciesId(result.species, species);
	if (form.id() == 0) form.setForm(pokemon_record::PLAIN_FORM);

	// Surf and Fly are distinguished by the first matching move in party order.
	uint16_t dexIndex = INVALID_SPECIES;
	if (species == PIKACHU_V8) {
		for (const auto move : old.moves) {
			if (move != SURF_V7 && move != FLY_V7) continue;
			form.setForm(move == SURF_V7 ? PIKACHU_SURF_FORM_V7 : PIKACHU_FLY_FORM_V7);
			dexIndex = mapV7SpeciesFormToV8Extspecies(old.species, form.id());
			break;
		}
	} else {
		dexIndex = mapV7SpeciesFormToV8Extspecies(old.species, old.personality.form.id());
	}
	// The original box migration also supplied base species as evidence.
	if constexpr (std::is_same_v<Mon, savemon_struct_v8>) {
		if (dexIndex == INVALID_SPECIES) dexIndex = species;
	}
	if (dexIndex != INVALID_SPECIES) {
		seen.push_back(dexIndex);
		caught.push_back(dexIndex);
	}
	if (species == MAGIKARP_V8) {
		const auto mapped = mapV7MagikarpFormToV8(old.personality.form.id());
		if (mapped == 0xff) {
			js_warning << "Unmapped v7 Magikarp form " << std::hex << static_cast<int>(old.personality.form.id()) << std::endl;
		} else {
			form.setForm(mapped);
		}
	} else if (species == GYARADOS_V8 && old.personality.form.id() == GYARADOS_RED_FORM_V7) {
		form.setForm(GYARADOS_RED_FORM_V8);
	}

	const auto item = mapV7ItemToV8(old.item);
	const auto ball = mapV7ItemToV8(old.caughtdata & CAUGHT_BALL_MASK);
	const auto location = mapV7LandmarkToV8(old.caughtlocation);
	if (item == 0xff) js_error << "Unmapped held item " << std::hex << static_cast<int>(old.item) << std::endl;
	if (ball == 0xff) js_error << "Unmapped caught ball " << std::hex << (old.caughtdata & CAUGHT_BALL_MASK) << std::endl;
	if (location == 0xff) js_error << "Unmapped caught location " << std::hex << static_cast<int>(old.caughtlocation) << std::endl;
	result.item = item == 0xff ? 0 : item;
	result.caughtdata = (old.caughtdata & CAUGHT_TIME_MASK) | (ball == 0xff ? 0 : ball & CAUGHT_BALL_MASK);
	result.caughtlocation = location == 0xff ? 0 : location;
	return result;
}
} // namespace

savemon_struct_v8 convertSavemonV7toV8(const savemon_struct_v8& mon, std::vector<uint16_t>& seen, std::vector<uint16_t>& caught) {
	return convertStoredMon(mon, seen, caught);
}

breedmon_struct_v8 convertBreedmonV7toV8(const breedmon_struct_v8& mon, std::vector<uint16_t>& seen, std::vector<uint16_t>& caught) {
	return convertStoredMon(mon, seen, caught);
}

party_struct_v8 convertPartyV7toV8(const party_struct_v8& party, std::vector<uint16_t>& seen_mons, std::vector<uint16_t>& caught_mons) {
	party_struct_v8 new_party = {};
	new_party.breedmon = convertBreedmonV7toV8(party.breedmon, seen_mons, caught_mons);
	new_party.status = party.status;
	new_party.unused = party.unused;
	new_party.hp = party.hp;
	new_party.maxhp = party.maxhp;
	memcpy(new_party.stats, party.stats, sizeof(party.stats));
	return new_party;
}

hofmon_struct_v8 convertHofmonV7toV8(const hofmon_struct_v8& hofmon, std::vector<uint16_t>& seen_mons, std::vector<uint16_t>& caught_mons) {
	hofmon_struct_v8 new_hofmon = {};
	uint16_t species_v8 = mapV7PkmnToV8(hofmon.species);
	if (species_v8 == INVALID_SPECIES) {
		js_error << "Hofmon species " << std::hex << static_cast<int>(hofmon.species) << " not found in version 8 mon list." << std::endl;
		return hofmon;
	}
	if (hofmon.species != species_v8) {
		js_info << "Hofmon species " << std::hex << static_cast<int>(hofmon.species) << " converted to " << std::hex << static_cast<int>(species_v8) << std::endl;
	}
	new_hofmon.personality = hofmon.personality;
	new_hofmon.personality.form.setSpeciesId(new_hofmon.species, species_v8);
	new_hofmon.id = hofmon.id;
	new_hofmon.personality.form.setForm(hofmon.personality.form.id());
	// Can't do pikachu surf/fly here because we don't have the moves
	uint16_t extspecies_v8 = mapV7SpeciesFormToV8Extspecies(hofmon.species, hofmon.personality.form.id());
	if (extspecies_v8 != INVALID_SPECIES) {
		seen_mons.push_back(extspecies_v8);
		caught_mons.push_back(extspecies_v8);
	}
	if (species_v8 == MAGIKARP_V8) {
		uint8_t form = mapV7MagikarpFormToV8(hofmon.personality.form.id());
		if (form == 0xFF) {
			js_warning << "Magikarp form " << std::hex << static_cast<int>(hofmon.personality.form.id()) << " not found in version 8 form list." << std::endl;
		}
		else {
			new_hofmon.personality.form.setForm(form);
		}
	}
	if (species_v8 == GYARADOS_V8) {
		if (hofmon.personality.form.id() == GYARADOS_RED_FORM_V7) {
			new_hofmon.personality.form.setForm(GYARADOS_RED_FORM_V8);
		}
	}


	new_hofmon.level = hofmon.level;
	memcpy(new_hofmon.nickname, hofmon.nickname, sizeof(hofmon.nickname));
	return new_hofmon;
}

roam_struct_v8 convertRoamV7toV8(const roam_struct_v8& roam) {
	roam_struct_v8 new_roam = {};
	uint16_t species_v8 = mapV7PkmnToV8(roam.species);
	if (species_v8 == INVALID_SPECIES) {
		js_error << "Roam species " << std::hex << static_cast<int>(roam.species) << " not found in version 8 mon list." << std::endl;
		return roam;
	}
	if (roam.species != species_v8) {
		js_info << "Roam species " << std::hex << static_cast<int>(roam.species) << " converted to " << std::hex << static_cast<int>(species_v8) << std::endl;
	}
	new_roam.personality = roam.personality;
	new_roam.personality.form.setSpeciesId(new_roam.species, species_v8);
	new_roam.level = roam.level;
	std::tuple <uint8_t, uint8_t> map_v8 = mapv7toV8(roam.map_group, roam.map_number);
	if (std::get<0>(map_v8) == 0 && std::get<1>(map_v8) == 0) {
		new_roam.setMap(std::tuple <uint8_t, uint8_t>(-1, -1));
		// print that the map was not found so we set map group/number to -1
		js_info << "Roam map group " << std::hex << static_cast<int>(roam.map_group) << " number " << std::hex << static_cast<int>(roam.map_number) << " not found in version 8 map list. Setting to -1." << std::endl;
	} else {
		new_roam.setMap(map_v8);
	}
	new_roam.hp = roam.hp;
	memcpy(new_roam.dvs, roam.dvs, sizeof(roam.dvs));
	new_roam.personality.form.setForm(roam.personality.form.id());
	if (roam.personality.form.id() == 0x00) {
		new_roam.personality.form.setForm(0x01);
	} else {
		new_roam.personality.form.setForm(roam.personality.form.id());
	}

	return new_roam;
}

mailmsg_struct_v8 convertMailmsgV7toV8(const mailmsg_struct_v8& mailmsg) {
	mailmsg_struct_v8 new_mailmsg = {};
	for (int i = 0; i < sizeof(mailmsg.message); i++) {
		new_mailmsg.message[i] = mapV7CharToV8(mailmsg.message[i]);
	}
	new_mailmsg.message_end = mailmsg.message_end;
	memcpy(new_mailmsg.author, mailmsg.author, sizeof(mailmsg.author));
	new_mailmsg.nationality = mailmsg.nationality;
	new_mailmsg.author_id = mailmsg.author_id;
	new_mailmsg.species = mailmsg.species;
	new_mailmsg.type = mailmsg.type;

	return new_mailmsg;
}

}
