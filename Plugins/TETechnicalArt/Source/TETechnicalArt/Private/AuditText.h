#pragma once
#include "Internationalization/Text.h"

namespace AuditText
{
    void RegisterTranslations();
#define AUDIT_ENTRY(Key, English, Chinese) FText Key();
#include "AuditTextEntries.inl"
#undef AUDIT_ENTRY
}
