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
    AOutpostWeapon();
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
    void AlignNativeSight(const FRotator& ViewRotation, const UCameraComponent& Scope);
    void RestoreNativeSight();

    UFUNCTION(BlueprintCallable, Category = "Weapon")
    void PlayNativeShootingMontages();

    UFUNCTION(BlueprintCallable, Category = "Weapon")
    void ApplyNativeRecoil();

    UPROPERTY(EditDefaultsOnly, Category = "Weapon")
    TSubclassOf<UCameraShakeBase> RecoilShake;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    void TraceNativeRound(ACharacter& Shooter);
    void PlayNativeImpact(const FHitResult& Hit, const UCameraComponent& Camera);

    UPROPERTY(EditDefaultsOnly, Category = "Weapon Effects")
    TObjectPtr<class UParticleSystem> MuzzleEffect;
    UPROPERTY(EditDefaultsOnly, Category = "Weapon Effects")
    TObjectPtr<class UParticleSystem> ImpactEffect;
    UPROPERTY(EditDefaultsOnly, Category = "Weapon Effects")
    TObjectPtr<class UMaterialInterface> ImpactDecal;
    UPROPERTY(EditDefaultsOnly, Category = "Weapon Effects")
    TObjectPtr<class UNiagaraSystem> SkeletonImpactEffect;
    UPROPERTY(EditDefaultsOnly, Category = "Weapon Effects")
    TObjectPtr<class UNiagaraSystem> DragonideImpactEffect;
    void FinishNativeReload(UAnimMontage* Montage, bool bInterrupted);

    void FinishNativeGroundSettle();

    FTimerHandle GroundSettleTimer;
    FTimerHandle FireTimer;
    bool bInitializedNativePhysics = false;
    TOptional<FRotator> UnaimedRelativeRotation;
    TWeakObjectPtr<ACharacter> ReloadingCharacter;
};
