#pragma once

class SaveBinary;
class SymbolDatabase;
struct MailMessage;

namespace saved_text {
/// Expand the fixed letter groups removed from the v10 charmap.
MailMessage expandV9Mail(const MailMessage& mail);
void repairV7Stars(SaveBinary& save, const SymbolDatabase& symbols);
void repairV7TrendyPhrase(SaveBinary& save, const SymbolDatabase& symbols);
void repairDefaultNames(SaveBinary& save, const SymbolDatabase& symbols);
}
