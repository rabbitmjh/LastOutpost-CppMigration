#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "OutpostScoreLibrary.generated.h"

UCLASS()
class DEFENCESURVIVAL_API UOutpostScoreLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Last Outpost|Score")
    static void CalculateVictoryScore(
        int32 AssaultAmmo, int32 PistolAmmo, int32 ShotgunAmmo, int32 GrenadeCount, int32 AirStrikeCount,
        int32& AssaultScore, int32& PistolScore, int32& ShotgunScore, int32& GrenadeScore, int32& AirStrikeScore,
        int32& TotalScore);
};
