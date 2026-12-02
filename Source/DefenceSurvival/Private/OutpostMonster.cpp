#include "OutpostMonster.h"

#include "AIController.h"
#include "Animation/AnimMontage.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BrainComponent.h"
#include "Blueprint/UserWidget.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "OutpostBlueprintInterop.h"
#include "Sound/SoundBase.h"

namespace
{
using namespace OutpostBlueprint;

FName RandomSection(int32 Count)
{
    return FName(*FString::FromInt(FMath::RandHelper(Count)));
}

void PlayMonsterSound(AOutpostMonster& Monster, FName Property)
{
    if (auto* Sound = Object<USoundBase>(&Monster, Property))
        UGameplayStatics::PlaySoundAtLocation(&Monster, Sound, Monster.GetActorLocation());
}

void SetMonsterBarVisible(AOutpostMonster& Monster, bool bVisible)
{
    if (auto* Bar = Object<UWidgetComponent>(&Monster, TEXT("WidgetHPBar"))) Bar->SetVisibility(bVisible);
}
}

void AOutpostMonster::ResetVitals()
{
    GetWorldTimerManager().ClearTimer(AttackTimer);
    Write<FDoubleProperty>(this, TEXT("CurrentHP"), Number(this, TEXT("MaxHP")));
    Write<FBoolProperty>(this, TEXT("bIsDead"), false);
    Write<FBoolProperty>(this, TEXT("bCanAttack"), true);
    SetActorHiddenInGame(false);
    SetActorEnableCollision(true);
    SetActorTickEnabled(true);
    SetObject(this, TEXT("TargetActor"), UGameplayStatics::GetPlayerCharacter(this, 0));
}

void AOutpostMonster::InitializeNativeMonster()
{
    ResetVitals();
    GetCharacterMovement()->MaxWalkSpeed = Number(this, TEXT("MoveSpeed"));
    if (auto* Component = Object<UWidgetComponent>(this, TEXT("WidgetHPBar")))
    {
        auto* Bar = Component->GetWidget();
        if (SetObject(this, TEXT("HPBar"), Bar) && Bar)
        {
            Write<FDoubleProperty>(Bar, TEXT("FullHealth"), Number(this, TEXT("MaxHP")));
            Write<FDoubleProperty>(Bar, TEXT("CurrentHealth"), Number(this, TEXT("CurrentHP")));
            if (auto* Function = Bar->FindFunction(TEXT("Setparent")))
            {
                FStructOnScope Params(Function);
                if (const auto* Input = FindFProperty<FObjectPropertyBase>(Function, TEXT("InParent"));
                    Input && IsA(Input->PropertyClass))
                {
                    Input->SetObjectPropertyValue_InContainer(Params.GetStructMemory(), this);
                    Bar->ProcessEvent(Function, Params.GetStructMemory());
                }
            }
            UpdateHealthBar();
        }
        Component->SetVisibility(true);
    }
}

void AOutpostMonster::UpdateHealthBar()
{
    auto* Bar = Object<UObject>(this, TEXT("HPBar"));
    auto* Function = Bar ? Bar->FindFunction(TEXT("SetHPBar")) : nullptr;
    const auto* Input = Function ? FindFProperty<FDoubleProperty>(Function, TEXT("InCurrentHP")) : nullptr;
    if (!Input) return;
    FStructOnScope Params(Function);
    Input->SetPropertyValue_InContainer(Params.GetStructMemory(), Number(this, TEXT("CurrentHP")));
    Bar->ProcessEvent(Function, Params.GetStructMemory());
}

void AOutpostMonster::EnableNativeMonster(FVector SpawnLocation, FRotator SpawnRotation)
{
    ResetVitals();
    GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    GetMesh()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    SpawnDefaultController();
    if (auto* AI = Cast<AAIController>(GetController()))
        if (auto* Tree = Object<UBehaviorTree>(this, TEXT("BehaviorTree"))) AI->RunBehaviorTree(Tree);
    SetMonsterBarVisible(*this, true);
    UpdateHealthBar();
    SpawnLocation.Z += GetCapsuleComponent()->GetScaledCapsuleHalfHeight() / 2.0;
    SetActorLocationAndRotation(SpawnLocation, SpawnRotation, false, nullptr, ETeleportType::TeleportPhysics);
}

void AOutpostMonster::DisableNativeMonster()
{
    GetWorldTimerManager().ClearTimer(AttackTimer);
    SetActorHiddenInGame(true);
    SetActorEnableCollision(false);
    SetActorTickEnabled(false);
    GetCharacterMovement()->DisableMovement();
    GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetMonsterBarVisible(*this, false);
    SetObject(this, TEXT("TargetActor"), nullptr);
    Write<FBoolProperty>(this, TEXT("bIsDead"), true);
    if (auto* AI = Cast<AAIController>(GetController()); AI && AI->GetBrainComponent())
        AI->GetBrainComponent()->StopLogic(TEXT("Return to pool"));
}

void AOutpostMonster::StartNativeAttack(FName SectionName)
{
    if (Flag(this, TEXT("bIsDead")) || !Flag(this, TEXT("bCanAttack")) ||
        !IsValid(Object<AActor>(this, TEXT("TargetActor")))) return;

    if (const auto* Max = FindFProperty<FIntProperty>(GetClass(), TEXT("MaxMontageAttackIndex")))
        SectionName = RandomSection(Max->GetPropertyValue_InContainer(this) + 1);
    else if (FindFProperty<FBoolProperty>(GetClass(), TEXT("bHaveWeapon")))
    {
        const FName Field = Flag(this, TEXT("bHaveWeapon")) ? TEXT("MaxMontageAttackWeaponIndex") : TEXT("MaxMontageAttackUnarmedIndex");
        SectionName = RandomSection(Read<FIntProperty>(this, Field, 0) + 1);
    }

    Write<FBoolProperty>(this, TEXT("bCanAttack"), false);
    if (auto* AI = Cast<AAIController>(GetController())) AI->StopMovement();
    PlayAnimMontage(Object<UAnimMontage>(this, TEXT("AttackMontage")), 1.0f, SectionName);
    PlayMonsterSound(*this, TEXT("AttackSound"));
    GetWorldTimerManager().SetTimer(AttackTimer, this, &AOutpostMonster::ResetNativeAttack, Number(this, TEXT("AttackCooldown")));
}

void AOutpostMonster::ResetNativeAttack()
{
    if (!Flag(this, TEXT("bIsDead"))) Write<FBoolProperty>(this, TEXT("bCanAttack"), true);
}

void AOutpostMonster::ApplyNativeAttackDamage()
{
    auto* Target = Object<AActor>(this, TEXT("TargetActor"));
    if (!Flag(this, TEXT("bIsDead")) && IsValid(Target) && GetDistanceTo(Target) <= Number(this, TEXT("AttackRange")))
        UGameplayStatics::ApplyDamage(Target, Number(this, TEXT("AttackDamage")), GetController(), this, nullptr);
}

void AOutpostMonster::ReactToNativeDamage(double InDamage, FName SectionName)
{
    if (Flag(this, TEXT("bIsDead"))) return;
    const double Health = FMath::Clamp(Number(this, TEXT("CurrentHP")) - InDamage, 0.0, Number(this, TEXT("MaxHP")));
    Write<FDoubleProperty>(this, TEXT("CurrentHP"), Health);
    UpdateHealthBar();
    if (Health <= 0)
    {
        DieNatively(NAME_None);
        return;
    }
    if (const auto* Count = FindFProperty<FIntProperty>(GetClass(), TEXT("MaxMontageHitIndex")))
        SectionName = RandomSection(Count->GetPropertyValue_InContainer(this));
    else if (FindFProperty<FBoolProperty>(GetClass(), TEXT("bHaveWeapon")))
        SectionName = Read<FNameProperty, FName>(this, TEXT("MontageSectionName"), NAME_None);
    PlayAnimMontage(Object<UAnimMontage>(this, TEXT("HitMontage")), 1.0f, SectionName);
}

void AOutpostMonster::DieNatively(FName SectionName)
{
    if (Flag(this, TEXT("bIsDead"))) return;
    if (const auto* Count = FindFProperty<FIntProperty>(GetClass(), TEXT("MaxMontageDieIndex")))
        SectionName = RandomSection(Count->GetPropertyValue_InContainer(this));
    else if (FindFProperty<FBoolProperty>(GetClass(), TEXT("bHaveWeapon")))
        SectionName = Read<FNameProperty, FName>(this, TEXT("MontageSectionName"), NAME_None);

    GetWorldTimerManager().ClearTimer(AttackTimer);
    Write<FBoolProperty>(this, TEXT("bCanAttack"), false);
    Write<FBoolProperty>(this, TEXT("bIsDead"), true);
    if (auto* AI = Cast<AAIController>(GetController()); AI && AI->GetBrainComponent())
        AI->GetBrainComponent()->StopLogic(TEXT("Die"));
    GetCharacterMovement()->DisableMovement();
    SetActorEnableCollision(false);
    const float MontageLength = PlayAnimMontage(Object<UAnimMontage>(this, TEXT("DeathMotage")), 1.0f, SectionName);
    PlayMonsterSound(*this, TEXT("DeathSound"));
    SetMonsterBarVisible(*this, false);
    if (const auto* Died = FindFProperty<FMulticastDelegateProperty>(GetClass(), TEXT("OnMonsterDied")))
        if (auto* Delegate = Died->GetMulticastDelegate(Died->ContainerPtrToValuePtr<void>(this)))
            Delegate->ProcessDelegate<UObject>(nullptr);
    NativeDied.Broadcast();
    if (MontageLength <= 0) DisableNativeMonster();
}

void AOutpostMonster::ConfigureNativeDragonide()
{
    const bool bArmed = Flag(this, TEXT("bHaveWeapon"));
    const FName Section = Read<FNameProperty, FName>(this, bArmed ? TEXT("NameWeapon") : TEXT("NameUnarmed"), NAME_None);
    Write<FNameProperty>(this, TEXT("MontageSectionName"), Section);
    SetObject(this, TEXT("AttackMontage"), Object<UAnimMontage>(this, bArmed ? TEXT("AttackWeapon") : TEXT("AttackUnarmed")));
}
AActor* AOutpostMonster::FindNativeMonsterTarget() const
{
    auto* Player = UGameplayStatics::GetPlayerCharacter(this, 0);
    return IsValid(Player) && !Flag(Player, TEXT("isDead")) ? Player : nullptr;
}
