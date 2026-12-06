#pragma once
#include "CoreMinimal.h"
#include "AssetRegistry/AssetData.h"

enum class EAuditStatus : uint8 { Pass, Warn, Fail, Info };
enum class EAuditFix : uint8 { None, EnableSRGB, DisableSRGB, AllowStreaming };

struct FAuditRow
{
    FAssetData Asset;
    int32 Rule;
    EAuditStatus Status;
    FText Message;
    EAuditFix Fix;
    FSoftObjectPath FixTarget;
};

using FAuditRowPtr = TSharedPtr<FAuditRow>;

class FTitanAudit
{
public:
    static FString StatusName(EAuditStatus Status);
    static FText DisplayStatus(EAuditStatus Status);
    static int32 CategoryIndex(int32 Rule);
    static FText Category(int32 Rule);
    static bool InScope(const FString& Path, bool IncludeLegacy = false);
    bool Begin(const TArray<FString>& Folders, const TArray<FAssetData>& Selected, FText& Error, bool IncludeLegacy = false);
    void Step();
    bool Pending() const { return Scanned < Assets.Num(); }
    int32 Total() const { return Assets.Num(); }
    bool Export(FText& Destination) const;
    static bool ApplyFix(const FAuditRow& Row, FText& Error);
    int32 Scanned = 0;
    int32 Counts[3] = {};
    int32 Business[3] = {}, LibraryCounts[3] = {}, LegacyCounts[3] = {};
    bool IncludesLegacy = false;
    TArray<FAuditRowPtr> Rows;
    TArray<FString> Scope;
private:
    TArray<FAssetData> Assets;
    TMap<FName,TArray<FName>> DependencyCache;
    FString FindLegacy(FName Root);
};
