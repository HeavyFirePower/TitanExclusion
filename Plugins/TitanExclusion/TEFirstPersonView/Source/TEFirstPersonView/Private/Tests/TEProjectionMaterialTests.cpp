#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Materials/Material.h"
#include "Materials/MaterialFunction.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Materials/MaterialExpressionFunctionOutput.h"
#include "Materials/MaterialExpressionNamedReroute.h"
#include "Materials/MaterialExpressionMaterialFunctionCall.h"
#include "Materials/MaterialExpressionQualitySwitch.h"

namespace
{
void InspectReachability(FAutomationTestBase& Test,TConstArrayView<TObjectPtr<UMaterialExpression>> Nodes,TArray<UMaterialExpression*> Roots)
{
    TSet<UMaterialExpression*> Visited;
    while(!Roots.IsEmpty()){
        auto* Node=Roots.Pop(EAllowShrinking::No);
        if(!Node||Visited.Contains(Node))continue;
        Visited.Add(Node);
        if(auto* Named=Cast<UMaterialExpressionNamedRerouteUsage>(Node);Named && Named->Declaration)
            Roots.Add(Named->Declaration);
        for(FExpressionInputIterator Input(Node);Input;++Input)
            if(Input->Expression)Roots.Add(Input->Expression);
    }
    for(UMaterialExpression* Node:Nodes)
        if(Node && !Visited.Contains(Node))Test.AddError(TEXT("Unreachable material expression: ")+Node->GetPathName());
}
TMap<FString,FString> Panel(UMaterialInterface& M)
{
    TMap<FString,FString> Result;
    for(int32 T=0;T<NumMaterialParameterTypes;++T){
        // MPC values are world uniforms; the material instance editor does not expose overrides for them.
        if (static_cast<EMaterialParameterType>(T)==EMaterialParameterType::ParameterCollection) continue;
        TArray<FMaterialParameterInfo> Infos;TArray<FGuid> Ids;
        M.GetAllParameterInfoOfType(static_cast<EMaterialParameterType>(T),Infos,Ids);
        for(const auto& Info:Infos){
            FName Group;int32 Priority=0;M.GetGroupName(Info,Group);M.GetParameterSortPriority(Info,Priority);
            Result.Add(FString::Printf(TEXT("%d.%s"),T,*Info.Name.ToString()),FString::Printf(TEXT("%s:%d"),*Group.ToString(),Priority));
        }
    }
    return Result;
}
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTEProjectionMaterialTest,"TitanExclusion.FirstPersonView.AssetContract",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTEProjectionMaterialTest::RunTest(const FString&)
{
    auto* Function=LoadObject<UMaterialFunction>(nullptr,TEXT("/TEFirstPersonView/Functions/MF_FirstPerson_Projection_01.MF_FirstPerson_Projection_01"));
    if(!TestNotNull(TEXT("Projection material function"),Function))return false;
    TArray<UMaterialExpression*> Outputs;
    for(UMaterialExpression* Node:Function->GetExpressions())if(Node && Node->IsA<UMaterialExpressionFunctionOutput>())Outputs.Add(Node);
    TestEqual(TEXT("Single WPO function output"),Outputs.Num(),1);
    InspectReachability(*this,Function->GetExpressions(),Outputs);
    for(const FString Kind:{FString("Weapon"),FString("Skin"),FString("Cloth")}){
        const FString ParentName="M_Master_Substrate_"+Kind;
        auto* Source=LoadObject<UMaterial>(nullptr,*("/TEShaderLibrary/PBR/Masters/"+ParentName+"."+ParentName));
        const FString InstanceName="MI_"+Kind+"1P_Standard_01";
        auto* Preset=LoadObject<UMaterialInstanceConstant>(nullptr,*("/TEFirstPersonView/Materials/"+InstanceName+"."+InstanceName));
        if(!TestNotNull(TEXT("Sealed reference material"),Source) || !TestNotNull(TEXT("First person preset"),Preset))continue;
        auto* Master=Cast<UMaterial>(Preset->Parent);
        if(!TestNotNull(TEXT("Direct native master parent"),Master))continue;
        auto* Front=Master->GetExpressionInputForProperty(MP_FrontMaterial);
        TestTrue(TEXT("Native Substrate front quality switch"),!Master->bUseMaterialAttributes && Front && Front->Expression && Front->Expression->IsA<UMaterialExpressionQualitySwitch>());
        auto* WPO=Master->GetExpressionInputForProperty(MP_WorldPositionOffset);
        auto* Call=WPO?Cast<UMaterialExpressionMaterialFunctionCall>(WPO->Expression):nullptr;
        TestTrue(TEXT("WPO uses the audited projection function"),Call && Call->MaterialFunction==Function);
        TestTrue(TEXT("Original material WPO is disconnected"),!Source->GetExpressionInputForProperty(MP_WorldPositionOffset)->Expression);
        const auto OriginalPanel=Panel(*Source),NewPanel=Panel(*Master);
        for (const auto& Pair : NewPanel) if (!OriginalPanel.Contains(Pair.Key) || OriginalPanel[Pair.Key]!=Pair.Value) AddInfo(Pair.Key+TEXT(" source=")+OriginalPanel.FindRef(Pair.Key)+TEXT(" new=")+Pair.Value);
        for (const auto& Pair : OriginalPanel) if (!NewPanel.Contains(Pair.Key)) AddInfo(TEXT("Missing ")+Pair.Key);
        TestTrue(TEXT("Original parameter names, group names and priorities match"),!NewPanel.IsEmpty() && NewPanel.OrderIndependentCompareEqual(OriginalPanel));
        TArray<UMaterialExpression*> Roots;
        for(int32 P=0;P<MP_MAX;++P){
            auto* Input=Master->GetExpressionInputForProperty(static_cast<EMaterialProperty>(P));
            if(Input && Input->Expression)Roots.Add(Input->Expression);
        }
        InspectReachability(*this,Master->GetExpressions(),Roots);
        AddInfo(FString::Printf(TEXT("%s: %d matched parameter entries, %d expressions"),*Kind,NewPanel.Num(),Master->GetExpressions().Num()));
    }
    return true;
}
#endif
