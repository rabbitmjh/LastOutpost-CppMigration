#include "OutpostPlayerCharacter.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Camera/CameraComponent.h"
#include "Components/DecalComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/MaterialInterface.h"
#include "OutpostBlueprintInterop.h"

namespace
{
using namespace OutpostBlueprint;

int32 Stock(const UObject* Actor, FName Name)
{
    return Read<FIntProperty>(Actor, Name, 0);
}

FVector GrenadeStart(const UCameraComponent& Camera)
{
    return Camera.GetComponentLocation() + Camera.GetForwardVector() * 100.0 - FVector(0, 0, 10);
}
}

void AOutpostPlayerCharacter::AimNativeGrenade()
{
    if (Flag(this, TEXT("bGrenadeAiming")) || Flag(this, TEXT("bThrowingGrenade")) ||
        Stock(this, TEXT("GrenadeCount")) <= 0 || !GrenadePreviewMaterial) return;

    auto* Preview = UGameplayStatics::SpawnDecalAtLocation(this, GrenadePreviewMaterial, FVector(50, 450, 450),
        FVector::ZeroVector, FRotator(-90, 0, 0));
    if (!Preview) return;
    SetObject(this, TEXT("GrenadePreviewDecalRef"), Preview);
    Write<FBoolProperty>(this, TEXT("bGrenadeAiming"), true);
    if (auto* InHand = Object<USceneComponent>(this, TEXT("GrenadeInHand"))) InHand->SetVisibility(true);
}

void AOutpostPlayerCharacter::UpdateNativeGrenadePreview()
{
    if (!Flag(this, TEXT("bGrenadeAiming"))) return;
    auto* Camera = Object<UCameraComponent>(this, TEXT("FPS_Camera"));
    auto* Preview = Object<UDecalComponent>(this, TEXT("GrenadePreviewDecalRef"));
    if (!Camera || !IsValid(Preview)) return;

    const FVector Velocity = Camera->GetForwardVector() * Number(this, TEXT("GrenadeThrowSpeed"));
    WriteStructure(this, TEXT("PredictedGrenadeVelocity"), Velocity);
    FPredictProjectilePathParams Params(10, GrenadeStart(*Camera), Velocity, 2.5, ECC_Visibility, this);
    Params.SimFrequency = 20;
    FPredictProjectilePathResult Path;
    const bool bImpact = UGameplayStatics::PredictProjectilePath(this, Params, Path);
    if (bImpact)
    {
        const auto& Hit = Path.HitResult;
        Preview->SetWorldLocationAndRotation(Hit.ImpactPoint + Hit.ImpactNormal * 5, (-Hit.ImpactNormal).Rotation(),
            false, nullptr, ETeleportType::TeleportPhysics);
    }
    Preview->SetVisibility(bImpact);
    Write<FBoolProperty>(this, TEXT("HasGrenadeImpact"), bImpact);
}

void AOutpostPlayerCharacter::DestroyNativeGrenadePreview()
{
    if (auto* Preview = Object<UDecalComponent>(this, TEXT("GrenadePreviewDecalRef")); IsValid(Preview)) Preview->DestroyComponent();
    SetObject(this, TEXT("GrenadePreviewDecalRef"), nullptr);
}

void AOutpostPlayerCharacter::ThrowNativeGrenade()
{
    if (!Flag(this, TEXT("bGrenadeAiming"))) return;
    auto* Camera = Object<UCameraComponent>(this, TEXT("FPS_Camera"));
    auto* Anim = GetMesh()->GetAnimInstance();
    auto* Montage = Object<UAnimMontage>(this, TEXT("Grenade Montage"));
    if (!Camera || !Anim || !Montage || Anim->Montage_Play(Montage) <= 0) return;

    WriteStructure(this, TEXT("ConfirmedGrenadeRotation"), Camera->GetComponentRotation());
    bNativeGrenadeReleased = false;
    Write<FBoolProperty>(this, TEXT("bThrowingGrenade"), true);
    Write<FBoolProperty>(this, TEXT("bGrenadeAiming"), false);
    DestroyNativeGrenadePreview();
    FOnMontageEnded OnEnd;
    OnEnd.BindUObject(this, &AOutpostPlayerCharacter::FinishNativeGrenadeMontage);
    Anim->Montage_SetEndDelegate(OnEnd, Montage);
}

void AOutpostPlayerCharacter::FinishNativeGrenadeMontage(UAnimMontage*, bool bInterrupted)
{
    if (!Flag(this, TEXT("bThrowingGrenade"))) return;
    Write<FBoolProperty>(this, TEXT("bThrowingGrenade"), false);
    if (!bInterrupted && !Flag(this, TEXT("isDead"))) AimNativeGrenade();
    else CancelNativeGrenade();
}

void AOutpostPlayerCharacter::SpawnNativeGrenade()
{
    const int32 Count = Stock(this, TEXT("GrenadeCount"));
    if (!Flag(this, TEXT("bThrowingGrenade")) || bNativeGrenadeReleased || Count <= 0) return;
    auto* Camera = Object<UCameraComponent>(this, TEXT("FPS_Camera"));
    auto* Class = Object<UClass>(this, TEXT("GrenadeClass"));
    if (!Camera || !Class) return;
    FActorSpawnParameters Params;
    Params.Owner = this;
    Params.Instigator = this;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
    const auto* Rotation = Structure<FRotator>(this, TEXT("ConfirmedGrenadeRotation"));
    auto* Grenade = GetWorld()->SpawnActor<AActor>(Class, GrenadeStart(*Camera), Rotation ? *Rotation : Camera->GetComponentRotation(), Params);
    if (!Grenade) return;

    bNativeGrenadeReleased = true;
    if (auto* Move = Grenade->FindComponentByClass<UProjectileMovementComponent>())
        Move->SetVelocityInLocalSpace(FVector(Number(this, TEXT("GrenadeThrowSpeed")), 0, 0));
    if (auto* InHand = Object<USceneComponent>(this, TEXT("GrenadeInHand"))) InHand->SetVisibility(false);
    Write<FIntProperty>(this, TEXT("GrenadeCount"), Count - 1);
}

void AOutpostPlayerCharacter::CancelNativeGrenade()
{
    Write<FBoolProperty>(this, TEXT("bThrowingGrenade"), false);
    Write<FBoolProperty>(this, TEXT("bGrenadeAiming"), false);
    Write<FBoolProperty>(this, TEXT("HasGrenadeImpact"), false);
    DestroyNativeGrenadePreview();
    if (auto* InHand = Object<USceneComponent>(this, TEXT("GrenadeInHand"))) InHand->SetVisibility(false);
}

void AOutpostPlayerCharacter::AimNativeAirStrike()
{
    if (Flag(this, TEXT("IsAirStrikeTargeting")) || Stock(this, TEXT("AirStrikeCount")) <= 0) return;
    const auto* Camera = Object<UCameraComponent>(this, TEXT("CameraActive"));
    const auto* Field = FindFProperty<FObjectPropertyBase>(GetClass(), TEXT("AirStrikePreviewRef"));
    if (!Camera || !Field) return;
    auto* Preview = GetWorld()->SpawnActor<AActor>(Field->PropertyClass, Camera->GetComponentLocation(), FRotator::ZeroRotator);
    if (!Preview) return;
    SetObject(this, TEXT("AirStrikePreviewRef"), Preview);
    Write<FBoolProperty>(this, TEXT("IsAirStrikeTargeting"), true);
}

void AOutpostPlayerCharacter::UpdateNativeAirStrikePreview()
{
    if (!Flag(this, TEXT("IsAirStrikeTargeting"))) return;
    const auto* Camera = Object<UCameraComponent>(this, TEXT("CameraActive"));
    auto* Preview = Object<AActor>(this, TEXT("AirStrikePreviewRef"));
    if (!Camera || !IsValid(Preview)) return;
    const FVector Start = Camera->GetComponentLocation();
    FHitResult Hit;
    if (UKismetSystemLibrary::LineTraceSingle(this, Start,
        Start + Camera->GetForwardVector() * Number(this, TEXT("AirStrikeMaxDistance")),
        TraceTypeQuery1, false, {}, EDrawDebugTrace::None, Hit, true))
        Preview->SetActorLocationAndRotation(Hit.ImpactPoint + 5 * Hit.Normal, FRotator(0, GetControlRotation().Yaw, 0),
            false, nullptr, ETeleportType::TeleportPhysics);
}

void AOutpostPlayerCharacter::LaunchNativeAirStrike()
{
    auto* Preview = Object<AActor>(this, TEXT("AirStrikePreviewRef"));
    auto* Class = Object<UClass>(this, TEXT("AirStrikeClass"));
    const int32 Count = Stock(this, TEXT("AirStrikeCount"));
    if (!Flag(this, TEXT("IsAirStrikeTargeting")) || !IsValid(Preview) || !Class || Count <= 0) return;

    const FTransform Location(FRotator::ZeroRotator, Preview->GetActorLocation());
    auto* Strike = GetWorld()->SpawnActorDeferred<AActor>(Class, Location);
    if (!Strike) return;
    WriteStructure(Strike, TEXT("StrikeDirection"), Preview->GetActorForwardVector());
    Strike->FinishSpawning(Location);
    CancelNativeAirStrike();
    Write<FIntProperty>(this, TEXT("AirStrikeCount"), Count - 1);
}

void AOutpostPlayerCharacter::CancelNativeAirStrike()
{
    if (auto* Preview = Object<AActor>(this, TEXT("AirStrikePreviewRef")); IsValid(Preview)) Preview->Destroy();
    SetObject(this, TEXT("AirStrikePreviewRef"), nullptr);
    Write<FBoolProperty>(this, TEXT("IsAirStrikeTargeting"), false);
}
