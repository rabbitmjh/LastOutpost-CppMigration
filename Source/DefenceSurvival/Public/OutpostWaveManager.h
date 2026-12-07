#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OutpostMonsterPool.h"
#include "TimerManager.h"
#include "OutpostWaveManager.generated.h"

USTRUCT(BlueprintType)
struct FOutpostWave
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Wave")
    TArray<FOutpostMonsterCount> Monsters;
};

UCLASS()
class DEFENCESURVIVAL_API AOutpostWaveManager : public AActor
{
    GENERATED_BODY()

public:
    UPROPERTY(EditDefaultsOnly, Category = "Waves")
    TArray<FOutpostWave> Waves;

    UPROPERTY(EditDefaultsOnly, Category = "Waves")
    TSubclassOf<AActor> SpawnPointClass;

    UFUNCTION(BlueprintCallable, Category = "Waves")
    void SaveNativeWaveResult();

    UFUNCTION(BlueprintCallable, Category = "Waves")
    void UpdateNativeSpawnLocation(FVector InOrigin);

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    void StartFirstWave();
    void StartWave();
    void SpawnOneMonster();
    bool FindNativeSpawnLocation(const FVector& Origin, FVector& Location);
    void CheckWaveComplete();

    UFUNCTION()
    void HandleMonsterDeath();

    UPROPERTY()
    TObjectPtr<AOutpostMonsterPool> NativePool;

    UPROPERTY()
    TObjectPtr<UObject> WaveWidget;

    UPROPERTY()
    TArray<TObjectPtr<AActor>> NativeSpawnPoints;

    UPROPERTY(VisibleInstanceOnly, Category = "Waves")
    int32 WaveNumber = 0;

    UPROPERTY(VisibleInstanceOnly, Category = "Waves")
    int32 NativeSpawnedCount = 0;

    UPROPERTY(VisibleInstanceOnly, Category = "Waves")
    int32 ActiveMonsterCount = 0;

    UPROPERTY(VisibleInstanceOnly, Category = "Waves")
    TArray<TSubclassOf<AActor>> NativeSpawnQueue;

    FTimerHandle WaveTimer;
    FTimerHandle SpawnTimer;
    double WaveCooldown = 10.0;
    bool bWaveActive = false;
};
