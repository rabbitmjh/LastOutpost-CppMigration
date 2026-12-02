#pragma once

#include "GameFramework/Character.h"
#include "TimerManager.h"
#include "OutpostMonster.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOutpostMonsterDied);

UCLASS()
class DEFENCESURVIVAL_API AOutpostMonster : public ACharacter
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Monster")
    void InitializeNativeMonster();

    UFUNCTION(BlueprintCallable, Category = "Monster")
    void EnableNativeMonster(FVector SpawnLocation, FRotator SpawnRotation);

    UFUNCTION(BlueprintCallable, Category = "Monster")
    void DisableNativeMonster();

    UFUNCTION(BlueprintCallable, Category = "Monster")
    void StartNativeAttack(FName SectionName);

    UFUNCTION(BlueprintCallable, Category = "Monster")
    void ApplyNativeAttackDamage();

    UFUNCTION(BlueprintCallable, Category = "Monster")
    void ReactToNativeDamage(double InDamage, FName SectionName);

    UFUNCTION(BlueprintCallable, Category = "Monster")
    void DieNatively(FName SectionName);

    UFUNCTION(BlueprintCallable, Category = "Monster")
    void ResetNativeAttack();

    UFUNCTION(BlueprintCallable, Category = "Monster")
    void ConfigureNativeDragonide();

    UFUNCTION(BlueprintPure, Category = "Monster")
    AActor* FindNativeMonsterTarget() const;

    FOutpostMonsterDied NativeDied;

private:
    void ResetVitals();
    void UpdateHealthBar();
    FTimerHandle AttackTimer;
};
