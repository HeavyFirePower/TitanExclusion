#pragma once
#include "Commandlets/Commandlet.h"
#include "TitanAssetAuditCommandlet.generated.h"

UCLASS()
class UTitanAssetAuditCommandlet : public UCommandlet
{
    GENERATED_BODY()
public:
    UTitanAssetAuditCommandlet();
    virtual int32 Main(const FString& Params) override;
};
