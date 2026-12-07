#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "OutpostPlayerCharacter.generated.h"

class UInputAction;
class AOutpostWeapon;
class UPlayMontageCallbackProxy;
class UAnimInstance;
struct FInputActionValue;

UCLASS()
class DEFENCESURVIVAL_API AOutpostPlayerCharacter : public ACharacter
{
    GENERATED_BODY()

public:
    AOutpostPlayerCharacter();

    UPROPERTY(EditDefaultsOnly, Category = "Player Input")
    TMap<FName, TObjectPtr<UInputAction>> NativeActions;

    UPROPERTY(EditDefaultsOnly, Category = "Weapon")
    TSubclassOf<UAnimInstance> ArmedAnimationClass;

    UPROPERTY(EditDefaultsOnly, Category = "Weapon")
    TSubclassOf<UAnimInstance> UnarmedAnimationClass;

    UPROPERTY(EditDefaultsOnly, Category = "Player")
    TObjectPtr<class UMaterialInterface> RadialBlurMaterial;

    void ApplyTouchMove(FVector2D Axis);
    void ApplyTouchLook(FVector2D Axis);

    UFUNCTION(BlueprintCallable, Category = "Weapon")
    void StartNativeWeaponFire();

    UFUNCTION(BlueprintCallable, Category = "Weapon")
    void HandleNativeAttackPressed();

    UFUNCTION(BlueprintCallable, Category = "Weapon")
    void StopNativeWeaponFire();

    UFUNCTION(BlueprintCallable, Category = "Weapon")
    void ReloadNativeActiveWeapon();

    UFUNCTION(BlueprintCallable, Category = "Weapon")
    void SelectNativeWeapon(uint8 Slot);

    UFUNCTION(BlueprintCallable, Category = "Weapon")
    void AttachNativeWeapon();

    UFUNCTION(BlueprintCallable, Category = "Weapon")
    void HolsterNativeWeapon();

    UFUNCTION(BlueprintCallable, Category = "Weapon")
    void InitializeNativeWeapons();

    UFUNCTION(BlueprintCallable, Category = "Weapon")
    void ScanNativePickup();

    UFUNCTION(BlueprintCallable, Category = "Weapon")
    void PickupNativeWeapon();

    UFUNCTION(BlueprintCallable, Category = "Weapon")
    void DropNativeWeapon(AOutpostWeapon* Weapon);

    UFUNCTION(BlueprintCallable, Category = "Support")
    void AimNativeGrenade();
    UFUNCTION(BlueprintCallable, Category = "Support")
    void UpdateNativeGrenadePreview();
    UFUNCTION(BlueprintCallable, Category = "Support")
    void ThrowNativeGrenade();
    UFUNCTION(BlueprintCallable, Category = "Support")
    void SpawnNativeGrenade();
    UFUNCTION(BlueprintCallable, Category = "Support")
    void CancelNativeGrenade();
    UFUNCTION(BlueprintCallable, Category = "Support")
    void AimNativeAirStrike();
    UFUNCTION(BlueprintCallable, Category = "Support")
    void UpdateNativeAirStrikePreview();
    UFUNCTION(BlueprintCallable, Category = "Support")
    void LaunchNativeAirStrike();
    UFUNCTION(BlueprintCallable, Category = "Support")
    void CancelNativeAirStrike();

    UPROPERTY(EditDefaultsOnly, Category = "Support")
    TObjectPtr<class UMaterialInterface> GrenadePreviewMaterial;

    UPROPERTY(EditDefaultsOnly, Category = "Support", meta = (ClampMin = "0.0", ClampMax = "45.0"))
    float GrenadeLaunchPitchOffset = 15.0f;

    UFUNCTION(BlueprintCallable, Category = "Outpost UI")
    void InitializeNativeHelpPopup();

    UFUNCTION(BlueprintCallable, Category = "Outpost UI")
    void ShowNativeHelpPopup();

    UFUNCTION(BlueprintCallable, Category = "Outpost UI")
    void HideNativeHelpPopup();

    virtual float TakeDamage(float Damage, const FDamageEvent& Event,
        AController* InstigatorController, AActor* DamageCauser) override;

    UFUNCTION(BlueprintCallable, Category = "Player")
    void UpdateNativeAimOffsets();

    UFUNCTION(BlueprintCallable, Category = "Player")
    void UpdateNativeFirstPersonCamera();

    UFUNCTION(BlueprintCallable, Category = "Player")
    void DisableNativeCharacter();

    UFUNCTION(BlueprintCallable, Category = "Player")
    void ApplyNativeCrouchHeight(float Height);

    UPROPERTY(EditDefaultsOnly, Category = "Crouch")
    TObjectPtr<class UCurveFloat> CrouchHeightCurve;

    UPROPERTY(EditDefaultsOnly, Category = "Crouch")
    TObjectPtr<class UCurveFloat> StandHeightCurve;

    UPROPERTY(EditDefaultsOnly, Category = "Crouch", meta = (ClampMin = "0.0"))
    float CrouchHeightDuration = 0.0f;

    UPROPERTY(EditDefaultsOnly, Category = "Crouch", meta = (ClampMin = "0.0"))
    float StandHeightDuration = 0.0f;

protected:
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;

private:
    void UpdateNativeFootsteps();
    void PlayNativeFootstep();
    TWeakObjectPtr<AOutpostWeapon> SightAlignedWeapon;
    FDelegateHandle SightPoseHandle;
    void RefreshNativeSightAfterPose();

    UPROPERTY(EditDefaultsOnly, Category = "Player")
    TObjectPtr<class USoundBase> FootstepSound;
    FTimerHandle FootstepTimer;

    bool CanChangeNativeWeapon() const;
    void BeginNativeWeaponChange(AOutpostWeapon* Next);
    void FollowNativeHolster(FName Notify);
    void FinishNativeWeaponChange(FName Notify);
    UFUNCTION()
    void OnNativeHolster(FName Notify);
    UFUNCTION()
    void OnNativeWeaponChangeFinished(FName Notify);
    void ClearNativeWeaponMontage();

    UPROPERTY()
    TObjectPtr<UPlayMontageCallbackProxy> WeaponMontageProxy;
    TWeakObjectPtr<AOutpostWeapon> PendingWeapon;
    void FinishNativeGrenadeMontage(class UAnimMontage* Montage, bool bInterrupted);
    void DestroyNativeGrenadePreview();
    UPROPERTY(Transient)
    TObjectPtr<class ULineBatchComponent> GrenadeTrajectory;
    void GetNativeGrenadeLaunch(const class UCameraComponent& Camera, FVector& Origin, FVector& Velocity) const;
    FVector GrenadeLaunchOffset = FVector::ZeroVector;
    FVector GrenadeLaunchVelocity = FVector::ZeroVector;
    bool bNativeGrenadeReleased = false;

    void Move(const FInputActionValue& Value);
    void ClearMove();
    void Look(const FInputActionValue& Value);
    void JumpFromInput();
    void StartBoost();
    void StopBoost();
    void ToggleCrouch();
    UPROPERTY()
    TObjectPtr<class UTimelineComponent> NativeCrouchTrack;

    UPROPERTY()
    TObjectPtr<class UTimelineComponent> NativeStandTrack;
    void SelectFirstWeapon();
    void SelectSecondWeapon();
    void SelectThirdWeapon();
    void SelectGrenade();
    void FinishNativeGrenadeSelection();
    void ToggleCamera();
    void ToggleAim();
    void LeanLeft();
    void LeanRight();
    void ClearLean();
    void DieNatively();
};
