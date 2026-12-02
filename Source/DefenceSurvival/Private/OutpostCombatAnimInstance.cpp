#include "OutpostCombatAnimInstance.h"

#include "OutpostDrone.h"
#include "OutpostMonster.h"
#include "OutpostPlayerCharacter.h"
#include "OutpostBlueprintInterop.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "KismetAnimationLibrary.h"

using namespace OutpostBlueprint;

void UOutpostCombatAnimInstance::NativeInitializeAnimation()
{
    Super::NativeInitializeAnimation();
    if (auto* Player = Cast<AOutpostPlayerCharacter>(GetOwningActor()))
    {
        SetObject(this, TEXT("Character"), Player);
        SetObject(this, TEXT("MovementComponent"), Player->GetCharacterMovement());
    }
}

void UOutpostCombatAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
    Super::NativeUpdateAnimation(DeltaSeconds);
    if (auto* Player = Cast<AOutpostPlayerCharacter>(TryGetPawnOwner()))
    {
        UpdatePlayerPose(*Player, DeltaSeconds);
    }
    else if (auto* Drone = Cast<AOutpostDrone>(TryGetPawnOwner()))
    {
        const FRotator Current = Drone->GetActorRotation();
        const auto* Previous = Structure<FRotator>(this, TEXT("PreviousRotation"));
        const double TurnRate = Previous && DeltaSeconds > UE_SMALL_NUMBER
            ? FRotator::NormalizeAxis(Current.Yaw - Previous->Yaw) / DeltaSeconds : 0.0;
        Write<FDoubleProperty>(this, TEXT("TurnRate"), FMath::Clamp(TurnRate, -180.0, 180.0));
        Write<FDoubleProperty>(this, TEXT("Speed"), FVector::DotProduct(Drone->GetVelocity(), Drone->GetActorForwardVector()));
        WriteStructure(this, TEXT("PreviousRotation"), Current);
        Write<FBoolProperty>(this, TEXT("bFollowMode"), Flag(Drone, TEXT("bFollowMode")));
    }
    else if (auto* Monster = Cast<AOutpostMonster>(TryGetPawnOwner()))
    {
        const auto* Movement = Monster->GetCharacterMovement();
        Write<FDoubleProperty>(this, TEXT("Speed"), Movement->Velocity.Size2D() * Movement->GetMaxSpeed());
        Write<FBoolProperty>(this, TEXT("bHaveWeapon"), Flag(Monster, TEXT("bHaveWeapon")));
    }
}

void UOutpostCombatAnimInstance::UpdatePlayerPose(AOutpostPlayerCharacter& Player, float DeltaSeconds)
{
    auto* Movement = Player.GetCharacterMovement();
    SetObject(this, TEXT("Character"), &Player);
    Write<FDoubleProperty>(this, TEXT("Time"), static_cast<double>(DeltaSeconds));
    Write<FDoubleProperty>(this, TEXT("pitch"), FMath::Clamp(-1.4 * Number(&Player, TEXT("deltaPitch_rep")), -109.0, 109.0));
    Write<FDoubleProperty>(this, TEXT("yaw"), Number(&Player, TEXT("deltaYaw_rep")));
    Write<FDoubleProperty>(this, TEXT("lean"), FMath::FInterpTo(Number(this, TEXT("lean")),
        Number(&Player, TEXT("lean")), DeltaSeconds, 5.0));

    if (FindFProperty<FDoubleProperty>(GetClass(), TEXT("GroundSpeed")))
    {
        SetObject(this, TEXT("MovementComponent"), Movement);
        SetObject(this, TEXT("character_0"), &Player);
        const FVector Velocity = Movement->Velocity;
        const double Speed = Velocity.Size2D();
        const float Direction = UKismetAnimationLibrary::CalculateDirection(Velocity, Player.GetActorRotation());
        WriteStructure(this, TEXT("Velocity"), Velocity);
        Write<FDoubleProperty>(this, TEXT("GroundSpeed"), Speed);
        Write<FDoubleProperty>(this, TEXT("Direction"), Movement->bOrientRotationToMovement
            ? FMath::Clamp(Direction, -45.0f, 45.0f) : Direction);
        Write<FBoolProperty>(this, TEXT("ShouldMove"), Speed > 0.01 && !Movement->GetCurrentAcceleration().IsNearlyZero());
        Write<FBoolProperty>(this, TEXT("IsFalling"), Movement->IsFalling());
        return;
    }

    Write<FDoubleProperty>(this, TEXT("Speed"), Number(&Player, TEXT("forwardSpeed_Rep")));
    Write<FDoubleProperty>(this, TEXT("Direction"), Number(&Player, TEXT("rightSpeed_Rep")));
    Write<FBoolProperty>(this, TEXT("Crouching"), Flag(&Player, TEXT("isCrouching")));
    Write<FBoolProperty>(this, TEXT("realoading"), Flag(&Player, TEXT("isReloading")));
    Write<FBoolProperty>(this, TEXT("isAiming"), Flag(&Player, TEXT("isAiming")));
    Write<FBoolProperty>(this, TEXT("isFiring"), Flag(&Player, TEXT("shootOrder")));
    Write<FBoolProperty>(this, TEXT("isTurning"), Flag(&Player, TEXT("isTurning")));
    Write<FBoolProperty>(this, TEXT("isDead"), Flag(&Player, TEXT("isDead")));
    for (const auto Field : {FName(TEXT("RightHand_IK")), FName(TEXT("LeftHand_IK"))})
        if (const auto* Transform = Structure<FTransform>(&Player, Field)) WriteStructure(this, Field, *Transform);
    const auto Weapon = Object<AActor>(&Player, TEXT("ActiveWeapon"));
    SetObject(this, TEXT("Weapon"), Weapon);
    if (IsValid(Weapon))
    {
        SetObject(this, TEXT("HandPosition"), Object<UObject>(Weapon, TEXT("HandPosition")));
        Write<FBoolProperty>(this, TEXT("defaultActive"), false);
        Write<FBoolProperty>(this, TEXT("bAir"), Movement->IsFalling());
    }
    SetEnumValue(this, TEXT("WeaponType"), EnumValue(&Player, TEXT("WeaponType")));
}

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
