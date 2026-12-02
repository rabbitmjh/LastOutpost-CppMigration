#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "OutpostPlayerCharacter.generated.h"

class UInputAction;
struct FInputActionValue;

UCLASS()
class DEFENCESURVIVAL_API AOutpostPlayerCharacter : public ACharacter
{
    GENERATED_BODY()

public:
    UPROPERTY(EditDefaultsOnly, Category = "Player Input")
    TMap<FName, TObjectPtr<UInputAction>> NativeActions;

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
