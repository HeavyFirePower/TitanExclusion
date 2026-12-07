#pragma once
#include "TitanAudit.h"

struct FTitanAssetChecks
{
    const FAssetData& Asset;
    TArray<FAuditRowPtr>& Rows;
    EAuditStatus Worst = EAuditStatus::Pass;
    void Add(int32 Rule, EAuditStatus Status, FText Message,
        EAuditFix Fix = EAuditFix::None, FSoftObjectPath Target = {});
    void Check(int32 Rule, bool Good, const FText& Pass, const FText& Fail);
    void Albedo(class UTexture2D& Texture);
    void Texture(class UTexture2D& Texture);
    static FString ApprovedMasterKind(const class UMaterial* Master);
    void Material(class UMaterialInterface& Material, bool Library);
    void Graph(UObject& Object);
    void Mesh(class UStaticMesh& Mesh);
};
