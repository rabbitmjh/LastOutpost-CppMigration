#pragma once

#include "Animation/AnimInstance.h"
#include "OutpostCombatAnimInstance.generated.h"

UCLASS()
class DEFENCESURVIVAL_API UOutpostCombatAnimInstance : public UAnimInstance
{
    GENERATED_BODY()

protected:
    virtual void NativeInitializeAnimation() override;
    virtual void NativeUpdateAnimation(float DeltaSeconds) override;

private:
    void UpdatePlayerPose(class AOutpostPlayerCharacter& Player, float DeltaSeconds);

    UFUNCTION()
    void AnimNotify_ThrowGrenade();

    UFUNCTION()
    void AnimNotify_PlayerDeath();

    UFUNCTION()
    void AnimNotify_DroneFire();

    UFUNCTION()
    void AnimNotify_SkeletonAttackEnd();

    UFUNCTION()
    void AnimNotify_SkeletonDeathEnd();

    UFUNCTION()
    void AnimNotify_DragonideAttackEnd();

    UFUNCTION()
    void AnimNotify_DragonideDeathEnd();
};
