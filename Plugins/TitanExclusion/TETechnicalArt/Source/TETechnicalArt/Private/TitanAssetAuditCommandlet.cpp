#include "TitanAssetAuditCommandlet.h"
#include "TitanAudit.h"
UTitanAssetAuditCommandlet::UTitanAssetAuditCommandlet()
{
    IsClient = false;
    IsServer = false;
    IsEditor = true;
    LogToConsole = true;
}
int32 UTitanAssetAuditCommandlet::Main(const FString& Params)
{
    FString Paths;
    FText Message;
    if (!FParse::Value(*Params,TEXT("AuditPaths="),Paths,false))
        Paths = TEXT("/Game,/TEShaderLibrary,/TEWeatherSystem");
    TArray<FString> Folders;
    Paths.ParseIntoArray(Folders,TEXT(","));
    FTitanAudit Audit;
    if (!Audit.Begin(Folders,{},Message,FParse::Param(*Params,TEXT("IncludeLegacy"))))
    {
        UE_LOG(LogTemp, Error, TEXT("Titan audit: %s"), *Message.ToString());
        return 2;
    }
    while (Audit.Pending()) Audit.Step();
    if (!Audit.Export(Message))
    {
        UE_LOG(LogTemp, Error, TEXT("Titan audit export: %s"), *Message.ToString());
        return 2;
    }
    UE_LOG(LogTemp,Display,TEXT("TitanAssetAudit scanned=%d (business) PASS=%d WARN=%d FAIL=%d inspected=%d allFails=%d reports=%s"),
        Audit.Business[0]+Audit.Business[1]+Audit.Business[2],Audit.Business[0],Audit.Business[1],Audit.Business[2],Audit.Scanned,Audit.Counts[2],*Message.ToString());
    return Audit.Counts[2] ? 1 : 0;
}
