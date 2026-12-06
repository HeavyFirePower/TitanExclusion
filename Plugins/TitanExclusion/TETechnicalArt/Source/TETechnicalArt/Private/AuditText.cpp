#include "AuditText.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/PolyglotTextData.h"
#include "Internationalization/TextLocalizationManager.h"

namespace AuditText
{
void RegisterTranslations()
{
    const FString ActiveCulture=FInternationalization::Get().GetCurrentCulture()->GetName();
    TArray<FString> ChineseCultures={TEXT("zh"),TEXT("zh-Hans"),TEXT("zh-Hant")};
    if (ActiveCulture.StartsWith(TEXT("zh"))) ChineseCultures.AddUnique(ActiveCulture);

    TArray<FPolyglotTextData> Entries;
    auto Add=[&](const TCHAR* Key,const TCHAR* English,const TCHAR* Chinese)
    {
        auto& Entry=Entries.Emplace_GetRef(ELocalizedTextSourceCategory::Editor,TEXT("TitanAssetAudit"),Key,English,TEXT("en"));
        for (const FString& Culture : ChineseCultures) Entry.AddLocalizedString(Culture,Chinese);
    };
#define AUDIT_ENTRY(Key, English, Chinese) Add(TEXT(#Key),TEXT(English),TEXT(Chinese));
#include "AuditTextEntries.inl"
#undef AUDIT_ENTRY
    FTextLocalizationManager::Get().RegisterPolyglotTextData(Entries);
}

#define AUDIT_ENTRY(Key, English, Chinese) FText Key() { return NSLOCTEXT("TitanAssetAudit",#Key,English); }
#include "AuditTextEntries.inl"
#undef AUDIT_ENTRY
}
