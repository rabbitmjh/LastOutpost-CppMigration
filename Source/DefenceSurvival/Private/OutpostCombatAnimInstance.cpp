#include "OutpostCombatAnimInstance.h"

#include "OutpostDrone.h"
#include "OutpostMonster.h"
#include "OutpostPlayerCharacter.h"

void UOutpostCombatAnimInstance::AnimNotify_ThrowGrenade()
{
    if (auto* Player = Cast<AOutpostPlayerCharacter>(TryGetPawnOwner())) Player->SpawnNativeGrenade();
}

void UOutpostCombatAnimInstance::AnimNotify_PlayerDeath()
{
    if (auto* Player = Cast<AOutpostPlayerCharacter>(TryGetPawnOwner())) Player->DisableNativeCharacter();
}

void UOutpostCombatAnimInstance::AnimNotify_DroneFire()
{
    if (auto* Drone = Cast<AOutpostDrone>(TryGetPawnOwner())) Drone->FireNativeDrone();
}

void UOutpostCombatAnimInstance::AnimNotify_SkeletonAttackEnd()
{
    if (auto* Monster = Cast<AOutpostMonster>(TryGetPawnOwner())) Monster->ApplyNativeAttackDamage();
}

void UOutpostCombatAnimInstance::AnimNotify_SkeletonDeathEnd()
{
    if (auto* Monster = Cast<AOutpostMonster>(TryGetPawnOwner())) Monster->DisableNativeMonster();
}

void UOutpostCombatAnimInstance::AnimNotify_DragonideAttackEnd()
{
    AnimNotify_SkeletonAttackEnd();
}

void UOutpostCombatAnimInstance::AnimNotify_DragonideDeathEnd()
{
    AnimNotify_SkeletonDeathEnd();
}
