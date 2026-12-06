#include "TitanAuditChecks.h"
#include "AuditText.h"
#include "Materials/Material.h"
#include "Materials/MaterialFunction.h"
#include "Materials/MaterialExpressionNamedReroute.h"
#include "Materials/MaterialExpressionFunctionOutput.h"
#include "Materials/MaterialExpressionCustomOutput.h"

void FTitanAssetChecks::Graph(UObject& Object)
{
    TArray<UMaterialExpression*> Stack;
    TConstArrayView<TObjectPtr<UMaterialExpression>> Nodes;
    if (UMaterial* Material=Cast<UMaterial>(&Object))
    {
        Nodes=Material->GetExpressions();
        for (int32 P=0;P<MP_MAX;++P)
        {
            FExpressionInput* Input=Material->GetExpressionInputForProperty(static_cast<EMaterialProperty>(P));
            if (Input && Input->Expression) Stack.Add(Input->Expression);
        }
    }
    else if (UMaterialFunction* Function=Cast<UMaterialFunction>(&Object)) Nodes=Function->GetExpressions();
    else return;
    for (auto& Node : Nodes)
    {
        if (Node && (Node->IsA<UMaterialExpressionFunctionOutput>() || Node->IsA<UMaterialExpressionCustomOutput>())) Stack.Add(Node);
    }
    TSet<UMaterialExpression*> Reachable;
    while (!Stack.IsEmpty())
    {
        UMaterialExpression* Node=Stack.Pop(EAllowShrinking::No);
        if (Reachable.Contains(Node)) continue;
        Reachable.Add(Node);
        if (auto* Usage=Cast<UMaterialExpressionNamedRerouteUsage>(Node); Usage && Usage->Declaration)
            Stack.Add(Usage->Declaration);
        for (FExpressionInputIterator It(Node);It;++It)
            if (It->Expression) Stack.Add(It->Expression);
    }
    TArray<FString> Dead;
    for (auto& Node : Nodes)
        if (Node && !Reachable.Contains(Node)) Dead.Add(Node->GetName());
    Check(12,Dead.IsEmpty(),AuditText::ReachableGraph(),FText::Format(AuditText::DeadExpressions(),FText::AsCultureInvariant(FString::Join(Dead,TEXT(", ")))));
}
