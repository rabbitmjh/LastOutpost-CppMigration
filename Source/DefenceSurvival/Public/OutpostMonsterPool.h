#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OutpostMonsterPool.generated.h"

class AOutpostMonster;

USTRUCT(BlueprintType)
struct FOutpostMonsterCount
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Monsters")
    TSubclassOf<AActor> MonsterClass;

    UPROPERTY(EditAnywhere, Category = "Monsters", meta = (ClampMin = "0"))
    int32 Count = 0;
};

UCLASS()
class DEFENCESURVIVAL_API AOutpostMonsterPool : public AActor
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Monster Pool", meta = (DeterminesOutputType = "MonsterClass"))
    AOutpostMonster* AcquireMonster(TSubclassOf<AActor> MonsterClass, const FVector& Location, FRotator Rotation = FRotator::ZeroRotator);

    UPROPERTY(EditDefaultsOnly, Category = "Monster Pool")
    TArray<FOutpostMonsterCount> PoolEntries;

protected:
    virtual void BeginPlay() override;

private:
    UPROPERTY()
    TArray<TObjectPtr<AOutpostMonster>> Monsters;
};
