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
    AOutpostGrenade();

    UFUNCTION(BlueprintCallable, Category = "Grenade")
    void PrimeNativeGrenade();

    UFUNCTION(BlueprintCallable, Category = "Grenade")
    void SpinNativeGrenade(float DeltaSeconds);

    UFUNCTION(BlueprintCallable, Category = "Grenade")
    void ExplodeNativeGrenade();

protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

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

protected:
    virtual void BeginPlay() override;

private:
    FVector BombLocation(int32 Index);
    FTimerHandle BombTimer;
};
