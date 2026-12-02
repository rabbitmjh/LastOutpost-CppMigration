#pragma once

#include "CoreMinimal.h"
#include "Engine/HitResult.h"
#include "GameFramework/Actor.h"
#include "TimerManager.h"
#include "OutpostWeapon.generated.h"

class ACharacter;
class UAnimMontage;
class UCameraComponent;
class UCameraShakeBase;

UCLASS()
class DEFENCESURVIVAL_API AOutpostWeapon : public AActor
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Weapon")
    void SetNativeTrigger(bool bPressed, AController* FiringController, UCameraComponent* Camera, AActor* ShooterActor);

    UFUNCTION(BlueprintCallable, Category = "Weapon")
    void FireNativeRound();

    UFUNCTION(BlueprintCallable, Category = "Weapon")
    void ReloadNativeWeapon();

    UFUNCTION(BlueprintCallable, Category = "Weapon")
    void ApplyNativeHit(const FHitResult& Hit);

    UFUNCTION(BlueprintCallable, Category = "Weapon")
    void InitializeNativeWeaponPhysics();

    void SetNativeCarriedPhysics(bool bCarried);

    UFUNCTION(BlueprintCallable, Category = "Weapon")
    void PlayNativeShootingMontages();

    UFUNCTION(BlueprintCallable, Category = "Weapon")
    void ApplyNativeRecoil();

    UPROPERTY(EditDefaultsOnly, Category = "Weapon")
    TSubclassOf<UCameraShakeBase> RecoilShake;

protected:
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    void TraceNativeRound(ACharacter& Shooter);
    void FinishNativeReload(UAnimMontage* Montage, bool bInterrupted);

    void FinishNativeGroundSettle();

    FTimerHandle GroundSettleTimer;
    FTimerHandle FireTimer;
    TWeakObjectPtr<ACharacter> ReloadingCharacter;
};
