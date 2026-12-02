#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "OutpostPlayerCharacter.generated.h"

class UInputAction;
class UAnimInstance;
struct FInputActionValue;

UCLASS()
class DEFENCESURVIVAL_API AOutpostPlayerCharacter : public ACharacter
{
    GENERATED_BODY()

public:
    UPROPERTY(EditDefaultsOnly, Category = "Player Input")
    TMap<FName, TObjectPtr<UInputAction>> NativeActions;

    UPROPERTY(EditDefaultsOnly, Category = "Weapon")
    TSubclassOf<UAnimInstance> ArmedAnimationClass;

    UFUNCTION(BlueprintCallable, Category = "Weapon")
    void StartNativeWeaponFire();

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

protected:
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;

private:
    void FinishNativeGrenadeMontage(class UAnimMontage* Montage, bool bInterrupted);
    void DestroyNativeGrenadePreview();
    bool bNativeGrenadeReleased = false;

    void Move(const FInputActionValue& Value);
    void ClearMove();
    void Look(const FInputActionValue& Value);
    void JumpFromInput();
    void StartBoost();
    void StopBoost();
    void ToggleCrouch();
    void ToggleCamera();
    void ToggleAim();
    void LeanLeft();
    void LeanRight();
    void ClearLean();
    void DieNatively();
};
