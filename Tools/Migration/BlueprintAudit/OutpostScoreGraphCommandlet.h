#pragma once
#include "Commandlets/Commandlet.h"
#include "OutpostScoreGraphCommandlet.generated.h"

UCLASS()
class UOutpostScoreGraphCommandlet : public UCommandlet
{
    GENERATED_BODY()
public:
    virtual int32 Main(const FString& Params) override;
};
