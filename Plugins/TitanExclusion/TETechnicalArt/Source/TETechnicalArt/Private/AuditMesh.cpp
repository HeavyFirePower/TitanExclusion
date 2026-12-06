#include "TitanAuditChecks.h"
#include "AuditText.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture.h"
#include "Materials/Material.h"
#include "StaticMeshResources.h"
#include "StaticMeshCompiler.h"

void FTitanAssetChecks::Mesh(UStaticMesh& Mesh)
{
    UStaticMesh* OneMesh[]={&Mesh};
    FStaticMeshCompilingManager::Get().FinishCompilation(OneMesh);
    const FStaticMeshRenderData* Data=Mesh.GetRenderData();
    if (!Data || Data->LODResources.IsEmpty())
    {
        Add(6,EAuditStatus::Warn,AuditText::NoLod());
        return;
    }
    for (int32 L=0; L<Data->LODResources.Num(); ++L)
    {
        const FStaticMeshLODResources& Lod=Data->LODResources[L];
        const auto& VB=Lod.VertexBuffers;
        const FIndexArrayView Indices=Lod.IndexBuffer.GetArrayView();
        if (!Indices.Num() || !VB.PositionVertexBuffer.GetNumVertices())
        {
            Add(6,EAuditStatus::Warn,FText::Format(AuditText::NoLodGeometry(),L));
            continue;
        }
        for (const FStaticMeshSection& S : Lod.Sections)
        {
            if (!S.NumTriangles) continue;
            UMaterialInterface* MI=Mesh.GetMaterial(S.MaterialIndex);
            if (!MI || !MI->GetMaterial()) { Add(3,EAuditStatus::Warn,AuditText::EmptyMaterialSlot()); continue; }
            FString Kind=MI->GetMaterial()->GetOutermost()->GetName();
            if (!Kind.RemoveFromStart(TEXT("/TEShaderLibrary/PBR/Masters/M_Master_Substrate_")))
            {
                Add(3,EAuditStatus::Fail,FText::Format(AuditText::InvalidMeshMaterial(),FText::AsCultureInvariant(MI->GetPathName())));
                continue;
            }
            auto SectionMessage=[&](const FText& Message)
            {
                return FText::Format(AuditText::MeshSection(),L,S.MaterialIndex,Message);
            };
            const uint32 UVs=VB.StaticMeshVertexBuffer.GetNumTexCoords();
            FGuid Id;
            bool Dirt=false;
            MI->GetStaticSwitchParameterValue(FMaterialParameterInfo("bUse_DirtMask"),Dirt,Id);
            Check(6,UVs>0 && !(Kind==TEXT("Env") && Dirt && UVs<2),SectionMessage(AuditText::ValidUV()),SectionMessage(AuditText::FixUV()));
            bool Wind=false;
            if (Kind==TEXT("Foliage") && MI->GetStaticSwitchParameterValue(FMaterialParameterInfo("bUse_Wind_Animation"),Wind,Id) && Wind)
            {
                const auto& Colors=VB.ColorVertexBuffer;
                uint8 Min=255,Max=0;
                bool Middle=false;
                if (Colors.GetNumVertices()==VB.PositionVertexBuffer.GetNumVertices())
                {
                    for (uint32 I=S.FirstIndex; I<S.FirstIndex+3*S.NumTriangles; ++I)
                    {
                        uint8 R=Colors.VertexColor(Indices[I]).R;
                        Min=FMath::Min(Min,R); Max=FMath::Max(Max,R);
                        Middle |= R>0 && R<255;
                    }
                }
                Check(22,Min==0 && Max==255,SectionMessage(AuditText::ValidWind()),
                    SectionMessage(AuditText::FixWind()));
                if (Min==0 && Max==255 && !Middle) Add(22,EAuditStatus::Warn,SectionMessage(AuditText::WindGradient()));
            }
            if (L!=0 || !UVs) continue;
            const int32 Rule=(Kind==TEXT("Env") || Kind==TEXT("Prop") || Kind==TEXT("Vehicle")) ? 7 : 8;
            UTexture* BC=nullptr;
            if ((Kind!=TEXT("Env") && Kind!=TEXT("Prop")) || !MI->GetTextureParameterValue(FMaterialParameterInfo("Base_BC"),BC) || !BC ||
                BC->GetOutermost()->GetName().StartsWith(TEXT("/TEShaderLibrary/_Core/")))
            {
                Add(Rule,EAuditStatus::Warn,SectionMessage(AuditText::ReviewDensity()));
                continue;
            }
            double WorldArea=0, TexelArea=0;
            const FVector2d Pixels(BC->Source.GetSizeX(),BC->Source.GetSizeY());
            if (Pixels.X<=0 || Pixels.Y<=0) { Add(Rule,EAuditStatus::Warn,SectionMessage(AuditText::UnreadableSize())); continue; }
            for (uint32 I=S.FirstIndex; I<S.FirstIndex+3*S.NumTriangles; I+=3)
            {
                const uint32 A=Indices[I], B=Indices[I+1], C=Indices[I+2];
                const auto& P=VB.PositionVertexBuffer;
                WorldArea+=FVector3d::CrossProduct(FVector3d(P.VertexPosition(B)-P.VertexPosition(A)),
                    FVector3d(P.VertexPosition(C)-P.VertexPosition(A))).Length();
                const auto& UV=VB.StaticMeshVertexBuffer;
                const FVector2d AB=FVector2d(UV.GetVertexUV(B,0)-UV.GetVertexUV(A,0))*Pixels;
                const FVector2d AC=FVector2d(UV.GetVertexUV(C,0)-UV.GetVertexUV(A,0))*Pixels;
                TexelArea+=FMath::Abs(AB.X*AC.Y-AB.Y*AC.X);
            }
            if (WorldArea<=0) { Add(Rule,EAuditStatus::Warn,SectionMessage(AuditText::DegenerateGeometry())); continue; }
            float Tiling, Scale;
            if (!MI->GetScalarParameterValue(FMaterialParameterInfo("Base_UV_Tiling"),Tiling)) Tiling=1.f;
            const bool HasScale=MI->GetScalarParameterValue(FMaterialParameterInfo("UV_Scale"),Scale);
            if (!HasScale) Scale=1.f;
            const double BaseDensity=FMath::Sqrt(TexelArea/WorldArea)*FMath::Abs(Tiling);
            const double Density=BaseDensity*FMath::Abs(Scale);
            const bool Env=Kind==TEXT("Env");
            const bool InRange=Env ? FMath::IsWithinInclusive(Density,8.0,16.0) : FMath::IsNearlyEqual(Density,10.24,0.005);
            Add(Rule,InRange ? EAuditStatus::Pass : EAuditStatus::Warn,
                SectionMessage(FText::Format(AuditText::MeasuredDensity(),
                    FText::AsCultureInvariant(FString::Printf(TEXT("%.2f"),BaseDensity)),Tiling,Scale,
                    HasScale ? FText::GetEmpty() : AuditText::DefaultScale(),
                    FText::AsCultureInvariant(FString::Printf(TEXT("%.2f"),Density)),
                    Env ? AuditText::ArchitectureRange() : AuditText::PropTarget())));
        }
    }
}
