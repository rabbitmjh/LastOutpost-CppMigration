#include "OutpostPlayerCharacter.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Kismet/KismetSystemLibrary.h"
#include "OutpostBlueprintInterop.h"
#include "OutpostWeapon.h"
#include "PlayMontageCallbackProxy.h"
#include "TimerManager.h"

namespace
{
using namespace OutpostBlueprint;

const FName WeaponSlots[] = {TEXT("Rifle"), TEXT("Pistol"), TEXT("Shotgun")};
const FName Selection = TEXT("IsSelectingWeapon");
const FName Holstering = TEXT("isHolstering?");
const FName ActiveWeaponField = TEXT("ActiveWeapon");
const FName TargetWeaponField = TEXT("TargetWeapon");
constexpr uint8 UnarmedSlot = UE_ARRAY_COUNT(WeaponSlots);

FName SlotFor(const AOutpostWeapon* Weapon)
{
    const int64 Index = EnumValue(Weapon, TEXT("weaponType"), INDEX_NONE);
    return Index >= 0 && Index < UE_ARRAY_COUNT(WeaponSlots) ? WeaponSlots[Index] : FName(NAME_None);
}

void AddToInventory(AOutpostPlayerCharacter& Player, AOutpostWeapon& Weapon)
{
    const auto* Field = FindFProperty<FArrayProperty>(Player.GetClass(), TEXT("Weapons"));
    const auto* Item = Field ? CastField<FObjectPropertyBase>(Field->Inner) : nullptr;
    if (!Item) return;
    FScriptArrayHelper List(Field, Field->ContainerPtrToValuePtr<void>(&Player));
    for (int32 Index = 0; Index < List.Num(); ++Index)
        if (Item->GetObjectPropertyValue(List.GetRawPtr(Index)) == &Weapon) return;
    Item->SetObjectPropertyValue(List.GetRawPtr(List.AddValue()), &Weapon);
}

void RemoveFromInventory(AOutpostPlayerCharacter& Player, const AOutpostWeapon& Weapon)
{
    const auto* Field = FindFProperty<FArrayProperty>(Player.GetClass(), TEXT("Weapons"));
    const auto* Item = Field ? CastField<FObjectPropertyBase>(Field->Inner) : nullptr;
    if (!Item) return;
    FScriptArrayHelper List(Field, Field->ContainerPtrToValuePtr<void>(&Player));
    for (int32 Index = List.Num() - 1; Index >= 0; --Index)
        if (Item->GetObjectPropertyValue(List.GetRawPtr(Index)) == &Weapon) List.RemoveValues(Index);
}
}

bool AOutpostPlayerCharacter::CanChangeNativeWeapon() const
{
    return !Flag(this, TEXT("isDead")) && !Flag(this, TEXT("isShooting")) &&
        !Flag(this, TEXT("isReloading")) && !Flag(this, TEXT("bThrowingGrenade")) &&
        !Flag(this, Selection) && !Flag(this, Holstering);
}

void AOutpostPlayerCharacter::InitializeNativeWeapons()
{
    for (const FName Slot : WeaponSlots)
    {
        if (IsValid(Object<AOutpostWeapon>(this, Slot))) continue;
        const auto* Field = FindFProperty<FObjectPropertyBase>(GetClass(), Slot);
        if (!Field || !Field->PropertyClass->IsChildOf(AOutpostWeapon::StaticClass())) continue;
        FActorSpawnParameters Params;
        Params.Owner = this;
        Params.Instigator = this;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
        Params.TransformScaleMethod = ESpawnActorScaleMethod::OverrideRootScale;
        auto* Weapon = GetWorld()->SpawnActor<AOutpostWeapon>(Field->PropertyClass, GetActorTransform(), Params);
        if (!Weapon) continue;
        Weapon->SetActorHiddenInGame(true);
        Weapon->SetNativeCarriedPhysics(true);
        SetObject(this, Slot, Weapon);
        AddToInventory(*this, *Weapon);
    }
    auto* Rifle = Object<AOutpostWeapon>(this, WeaponSlots[0]);
    if (IsValid(Rifle) && !Object<AOutpostWeapon>(this, ActiveWeaponField)) BeginNativeWeaponChange(Rifle);
    CancelNativeGrenade();
}

void AOutpostPlayerCharacter::ScanNativePickup()
{
    if (!CanChangeNativeWeapon()) return;
    auto* Camera = Object<UCameraComponent>(this, TEXT("CameraActive"));
    FHitResult Hit;
    if (Camera)
    {
        const FVector Start = Camera->GetComponentLocation();
        UKismetSystemLibrary::BoxTraceSingleForObjects(this, Start, Start + Camera->GetForwardVector() * 400,
            FVector(10), FRotator::ZeroRotator, {ObjectTypeQuery2}, false, {}, EDrawDebugTrace::None, Hit, true);
    }
    auto* Weapon = Cast<AOutpostWeapon>(Hit.GetActor());
    if (!IsValid(Weapon) || Weapon->GetOwner() || SlotFor(Weapon).IsNone()) Weapon = nullptr;
    SetObject(this, TargetWeaponField, Weapon);
    const FString Prompt = Weapon ? TEXT("press \"F\"  ") + Read<FStrProperty>(Weapon, TEXT("WeaponName"), FString()) : FString();
    Write<FStrProperty>(this, TEXT("WeaponName"), Prompt);
}

void AOutpostPlayerCharacter::SelectNativeWeapon(uint8 Slot)
{
    if (!CanChangeNativeWeapon() || Slot >= UE_ARRAY_COUNT(WeaponSlots) || EnumValue(this, TEXT("WeaponType")) == Slot) return;
    if (auto* Weapon = Object<AOutpostWeapon>(this, WeaponSlots[Slot]); IsValid(Weapon))
        BeginNativeWeaponChange(Weapon);
}

void AOutpostPlayerCharacter::SelectGrenade()
{
    if (!CanChangeNativeWeapon() || OutpostBlueprint::EnumValue(this, TEXT("WeaponType")) == UnarmedSlot ||
        OutpostBlueprint::Read<FIntProperty>(this, TEXT("GrenadeCount"), 0) <= 0 || !GrenadePreviewMaterial ||
        !UnarmedAnimationClass)
        return;

    OutpostBlueprint::SetEnumValue(this, TEXT("WeaponType"), UnarmedSlot);
    BeginNativeWeaponChange(nullptr);
}

void AOutpostPlayerCharacter::PickupNativeWeapon()
{
    if (!CanChangeNativeWeapon()) return;
    ScanNativePickup();
    auto* Weapon = Object<AOutpostWeapon>(this, TargetWeaponField);
    if (IsValid(Weapon) && !Weapon->GetOwner() && !SlotFor(Weapon).IsNone())
        BeginNativeWeaponChange(Weapon);
}

void AOutpostPlayerCharacter::BeginNativeWeaponChange(AOutpostWeapon* Next)
{
    auto* Previous = Object<AOutpostWeapon>(this, ActiveWeaponField);
    if (Next == Previous && Next) return;
    PendingWeapon = Next;
    SetObject(this, TargetWeaponField, Next);
    Write<FBoolProperty>(this, Selection, true);
    Write<FBoolProperty>(this, Holstering, true);
    Write<FBoolProperty>(this, TEXT("isAiming"), false);
    Write<FStrProperty>(this, TEXT("WeaponName"), FString());

    if (Next)
    {
        CancelNativeGrenade();
        if (ArmedAnimationClass && GetMesh()->GetAnimClass() != ArmedAnimationClass)
            GetMesh()->SetAnimInstanceClass(ArmedAnimationClass);
    }

    auto* Montage = Object<UAnimMontage>(Previous, TEXT("AnimHolsterMontage"));
    if (Montage)
    {
        WeaponMontageProxy = UPlayMontageCallbackProxy::CreateProxyObjectForPlayMontage(GetMesh(), Montage,
            Next ? 1.0f : -1.0f, Next ? 0.0f : 1.0f, Next ? FName(TEXT("Default")) : FName(NAME_None));
        if (auto* Anim = GetMesh()->GetAnimInstance(); Anim && Anim->Montage_IsActive(Montage))
        {
            if (Next) WeaponMontageProxy->OnNotifyBegin.AddDynamic(this, &AOutpostPlayerCharacter::OnNativeHolster);
            WeaponMontageProxy->OnCompleted.AddDynamic(this, &AOutpostPlayerCharacter::OnNativeHolster);
            WeaponMontageProxy->OnInterrupted.AddDynamic(this, &AOutpostPlayerCharacter::OnNativeHolster);
            return;
        }
    }
    FollowNativeHolster(NAME_None);
}

void AOutpostPlayerCharacter::ClearNativeWeaponMontage()
{
    if (!WeaponMontageProxy) return;
    WeaponMontageProxy->OnNotifyBegin.RemoveAll(this);
    WeaponMontageProxy->OnCompleted.RemoveAll(this);
    WeaponMontageProxy->OnInterrupted.RemoveAll(this);
    WeaponMontageProxy = nullptr;
}

void AOutpostPlayerCharacter::OnNativeHolster(FName Notify)
{
    FollowNativeHolster(Notify);
}

void AOutpostPlayerCharacter::FollowNativeHolster(FName)
{
    ClearNativeWeaponMontage();
    auto* Next = PendingWeapon.Get();
    if (Flag(this, TEXT("isDead")) || (Next && Next->GetOwner() && Next->GetOwner() != this))
    {
        FinishNativeWeaponChange(NAME_None);
        return;
    }
    if (IsValid(Next))
    {
        const FName Slot = SlotFor(Next);
        if (Slot.IsNone())
        {
            FinishNativeWeaponChange(NAME_None);
            return;
        }
        if (auto* Replaced = Object<AOutpostWeapon>(this, Slot); IsValid(Replaced) && Replaced != Next)
            DropNativeWeapon(Replaced);

        HolsterNativeWeapon();
        SetObject(this, Slot, Next);
        Next->SetOwner(this);
        Next->SetInstigator(this);
        SetEnumValue(this, TEXT("WeaponType"), EnumValue(Next, TEXT("weaponType")));
        AttachNativeWeapon();

        if (auto* Montage = Object<UAnimMontage>(Next, TEXT("AnimHolsterOutMontage")))
        {
            WeaponMontageProxy = UPlayMontageCallbackProxy::CreateProxyObjectForPlayMontage(GetMesh(), Montage,
                -1.0f, 1.0f);
            if (auto* Anim = GetMesh()->GetAnimInstance(); Anim && Anim->Montage_IsActive(Montage))
            {
                WeaponMontageProxy->OnCompleted.AddDynamic(this, &AOutpostPlayerCharacter::OnNativeWeaponChangeFinished);
                WeaponMontageProxy->OnInterrupted.AddDynamic(this, &AOutpostPlayerCharacter::OnNativeWeaponChangeFinished);
                return;
            }
        }
    }
    else if (EnumValue(this, TEXT("WeaponType")) == UnarmedSlot)
    {
        HolsterNativeWeapon();
        SetObject(this, ActiveWeaponField, nullptr);
        // A montage callback can run during mesh evaluation, when animation class changes are rejected.
        GetWorldTimerManager().SetTimerForNextTick(this, &AOutpostPlayerCharacter::FinishNativeGrenadeSelection);
        return;
    }
    FinishNativeWeaponChange(NAME_None);
}

void AOutpostPlayerCharacter::FinishNativeGrenadeSelection()
{
    if (!Flag(this, TEXT("isDead")) && UnarmedAnimationClass)
    {
        GetMesh()->SetAnimInstanceClass(UnarmedAnimationClass);
        AimNativeGrenade();
    }
    FinishNativeWeaponChange(NAME_None);
}

void AOutpostPlayerCharacter::OnNativeWeaponChangeFinished(FName Notify)
{
    FinishNativeWeaponChange(Notify);
}

void AOutpostPlayerCharacter::FinishNativeWeaponChange(FName)
{
    ClearNativeWeaponMontage();
    PendingWeapon.Reset();
    SetObject(this, TargetWeaponField, nullptr);
    Write<FBoolProperty>(this, Holstering, false);
    Write<FBoolProperty>(this, Selection, false);
}

void AOutpostPlayerCharacter::DropNativeWeapon(AOutpostWeapon* Weapon)
{
    if (!IsValid(Weapon) || Weapon->GetOwner() != this) return;
    const FName Slot = SlotFor(Weapon);
    if (!Slot.IsNone() && Object<AOutpostWeapon>(this, Slot) == Weapon) SetObject(this, Slot, nullptr);
    if (Object<AOutpostWeapon>(this, ActiveWeaponField) == Weapon) SetObject(this, ActiveWeaponField, nullptr);
    RemoveFromInventory(*this, *Weapon);

    Weapon->RestoreNativeSight();
    Weapon->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
    const FName Socket = Read<FNameProperty, FName>(Weapon, TEXT("socket_weapon"), NAME_None);
    Weapon->SetActorTransform(GetMesh()->GetSocketTransform(Socket), false, nullptr, ETeleportType::TeleportPhysics);
    Weapon->SetOwner(nullptr);
    Weapon->SetInstigator(nullptr);
    Weapon->SetActorHiddenInGame(false);
    Weapon->SetNativeCarriedPhysics(false);
}
