#pragma once

class SaveBinary;
class SymbolDatabase;

/// Translate wVariableSprites in the destination after relocating player data.
void migrateVariableSprites(SaveBinary& save, const SymbolDatabase& symbols, unsigned sourceVersion);
