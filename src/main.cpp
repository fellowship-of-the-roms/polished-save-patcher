#include "core/SaveBinary.h"
#include "patching/PatchVersion7to8.h"
#include "patching/PatchVersion8to9.h"
#include "patching/PatchVersion9to10.h"
#include "patching/PatchVersion10to11.h"
#include "patching/FixVersion8NoForm.h"
#include "patching/FixVersion9RegisteredKeyItems.h"
#include "patching/FixVersion9PCWarpID.h"
#include "patching/FixVersion9PGOBattleEvent.h"
#include "patching/FixVersion9RoamMap.h"
#include "patching/FixVersion9MagikarpPlainForm.h"
#include "core/PatcherConstants.h"
#include "core/Logging.h"
#include <iostream>
#include <iterator>
#ifdef CLI_VERSION
#include <charconv>
#include <filesystem>
#include <string_view>
#else
#include <emscripten/bind.h>
#endif

namespace {
using PatchFunction = bool (*)(SaveBinary&, SaveBinary&);

// Each function consumes the preceding function's destination format.
constexpr int FIRST_SAVE_VERSION = 7;
constexpr PatchFunction migrations[] = {
	patchVersion7to8Namespace::patchVersion7to8,
	patchVersion8to9Namespace::patchVersion8to9,
	patchVersion9to10Namespace::patchVersion9to10,
	patchVersion10to11Namespace::patchVersion10to11,
};
constexpr int LATEST_SAVE_VERSION = FIRST_SAVE_VERSION + std::size(migrations);

struct Repair {
	const char* name;
	PatchFunction apply;
};

// The browser's dev_type starts at 1 and is part of its public interface.
constexpr Repair repairs[] = {
	{"fixVersion8NoForm", fixVersion8NoFormNamespace::fixVersion8NoForm},
	{"fixVersion9RegisteredKeyItems", fixVersion9RegisteredKeyItemsNamespace::fixVersion9RegisteredKeyItems},
	{"fixVersion9PCWarpID", fixVersion9PCWarpIDNamespace::fixVersion9PCWarpID},
	{"fixVersion9PGOBattleEvent", fixVersion9PGOBattleEventNamespace::fixVersion9PGOBattleEvent},
	{"fixVersion9RoamMap", fixVersion9RoamMapNamespace::fixVersion9RoamMap},
	{"fixVersion9MagikarpPlainForm", fixVersion9MagikarpPlainFormNamespace::fixVersion9MagikarpPlainForm},
};

/// Run each release migration in order. A failed step ends the chain before the file is written.
bool migrate(SaveBinary& source, SaveBinary& destination, int target) {
	const auto version = source.getWordBE(SAVE_VERSION_ABS_ADDRESS);
	if (target <= FIRST_SAVE_VERSION || target > LATEST_SAVE_VERSION || target <= version) {
		js_error << "Choose a newer target save version between 8 and 11. Downgrades and repeated migrations are not supported." << std::endl;
		return false;
	}
	if (version < FIRST_SAVE_VERSION || version >= LATEST_SAVE_VERSION) {
		js_error << "Unsupported save version: " << std::hex << version << std::endl;
		return false;
	}
	for (int from = version; from < target; ++from) {
		if (!migrations[from - FIRST_SAVE_VERSION](source, destination)) {
			js_error << "Failed to patch save file from version " << std::dec << from << " to " << from + 1 << "." << std::endl;
			return false;
		}
		js_info << "Patched save file from version " << std::dec << from << " to " << from + 1 << "." << std::endl;
		if (from + 1 < target) source = destination;
	}
	return true;
}

/// Run one browser-selected repair directly against its original save version.
bool repair(SaveBinary& source, SaveBinary& destination, int type) {
	js_info << "Running a special one-off patch (dev_type=" << type << ")..." << std::endl;
	if (type < 1 || type > static_cast<int>(std::size(repairs))) {
		js_error << "Unknown dev_type: " << type << std::endl;
		return false;
	}
	const auto& selected = repairs[type - 1];
	if (selected.apply(source, destination)) return true;
	js_error << selected.name << " failed." << std::endl;
	return false;
}
} // namespace

/// Load the input, apply a release chain or one-off repair, and write only on success.
bool patch_save(const std::string& old_save_path, const std::string& new_save_path, int target_version, int dev_type = 0) {
#ifdef CLI_VERSION
	std::error_code error;
	if (!std::filesystem::is_regular_file(old_save_path, error)) {
		js_error << "Cannot read save file: " << old_save_path << std::endl;
		return false;
	}
	if (std::filesystem::equivalent(old_save_path, new_save_path, error)) {
		js_error << "Choose a separate output file to keep the original save." << std::endl;
		return false;
	}
#endif
	SaveBinary source(old_save_path);
	if (!source.loaded()) return false;
	SaveBinary destination = source;
	const bool success = dev_type == 0 ? migrate(source, destination, target_version)
	                                   : repair(source, destination, dev_type);
	if (!success) return false;
	js_info << "Saving file..." << std::endl;
	if (!destination.save(new_save_path)) return false;
	js_info << "File saved successfully!" << std::endl;
	return true;
}

#ifndef CLI_VERSION
/// Expose the patch outcome as the success property consumed by the browser.
emscripten::val patch_save_js(const std::string &old_save_path, const std::string &new_save_path, int target_version, int dev_type = 0) {
	// Result object to return to JavaScript
	emscripten::val result = emscripten::val::object();
	bool success = patch_save(old_save_path, new_save_path, target_version, dev_type);
	result.set("success", success);
	return result;
}
#endif

/// Read the big-endian save version for the browser target selector.
uint16_t get_save_version(const std::string &old_save_path) {
	SaveBinary oldSave(old_save_path);
	return oldSave.loaded() ? oldSave.getWordBE(SAVE_VERSION_ABS_ADDRESS) : 0;
}

#ifndef CLI_VERSION
EMSCRIPTEN_BINDINGS(patch_save_module) {
	emscripten::function("patch_save_js",
		(emscripten::val(*)(const std::string&, const std::string&, int, int)) & patch_save_js,
		emscripten::allow_raw_pointers()
	);
	emscripten::function("get_save_version", &get_save_version);
}
#endif

#ifdef CLI_VERSION
static int usage(const char* program) {
	js_info << "usage: " << std::filesystem::path(program).filename().string()
		<< " oldsave.sav newsave.sav [target_version]" << std::endl;
	js_info << "Choose a separate output file. The default target is save version " << LATEST_SAVE_VERSION << "." << std::endl;
	return 1;
}
#endif

int main(int argc, char* argv[]) {
	js_info << "PolishedCrystal Save Patcher Version: " << EMSCRIPTEN_PATCHER_VERSION << std::endl;
#ifndef CLI_VERSION
	js_error << "This program is intended to be run in a browser using Emscripten." << std::endl;
	return 1;
#else
	if (argc != 3 && argc != 4) return usage(argv[0]);
	int targetVersion = LATEST_SAVE_VERSION;
	if (argc == 4) {
		const std::string_view arg(argv[3]);
		const auto end = arg.data() + arg.size();
		const auto parsed = std::from_chars(arg.data(), end, targetVersion);
		if (parsed.ec != std::errc{} || parsed.ptr != end) {
			js_error << "Invalid target version: " << argv[3] << std::endl;
			return usage(argv[0]);
		}
	}
	if (targetVersion <= FIRST_SAVE_VERSION || targetVersion > LATEST_SAVE_VERSION) {
		js_error << "Unsupported target version: " << targetVersion << std::endl;
		return usage(argv[0]);
	}
	return !patch_save(argv[1], argv[2], targetVersion, 0);
#endif
}
