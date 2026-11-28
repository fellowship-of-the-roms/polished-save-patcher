#pragma once

class SaveBinary;
class SymbolDatabase;

namespace saved_text {
void repairV7Stars(SaveBinary& save, const SymbolDatabase& symbols);
void repairV7TrendyPhrase(SaveBinary& save, const SymbolDatabase& symbols);
void repairDefaultNames(SaveBinary& save, const SymbolDatabase& symbols);
}
