#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TimerManager.h"
#include "OutpostSupportActors.generated.h"

UCLASS()
class DEFENCESURVIVAL_API AOutpostGrenade : public AActor
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Grenade")
    void PrimeNativeGrenade();

    UFUNCTION(BlueprintCallable, Category = "Grenade")
    void SpinNativeGrenade(float DeltaSeconds);

    UFUNCTION(BlueprintCallable, Category = "Grenade")
    void ExplodeNativeGrenade();

private:
    FTimerHandle Fuse;
};

UCLASS()
class DEFENCESURVIVAL_API AOutpostAirStrike : public AActor
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Air Strike")
    void ScheduleNativeAirStrike();

    UFUNCTION(BlueprintCallable, Category = "Air Strike")
    void StartNativeBombing();

    UFUNCTION(BlueprintCallable, Category = "Air Strike")
    void SpawnNativeBomb();

private:
    FVector BombLocation(int32 Index);
    FTimerHandle BombTimer;
};
