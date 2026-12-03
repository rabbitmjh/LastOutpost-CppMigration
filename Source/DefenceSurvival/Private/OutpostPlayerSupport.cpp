#include "OutpostPlayerCharacter.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Camera/CameraComponent.h"
#include "CollisionQueryParams.h"
#include "Components/DecalComponent.h"
#include "Components/LineBatchComponent.h"
#include "Components/SphereComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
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

}

void AOutpostPlayerCharacter::GetNativeGrenadeLaunch(const UCameraComponent& Camera, FVector& Origin, FVector& Velocity) const
{
    const FRotator Aim = GetControlRotation().GetNormalized();
    const double Pitch = FMath::Clamp(Aim.Pitch + GrenadeLaunchPitchOffset, -89.0, 89.0);
    const FRotator Launch(Pitch, Aim.Yaw, 0.0);
    Origin = Camera.GetComponentLocation() + Aim.Vector() * 100.0 - FVector(0, 0, 10);
    Velocity = Launch.Vector() * Number(this, TEXT("GrenadeThrowSpeed"));
}

void AOutpostPlayerCharacter::AimNativeGrenade()
{
    if (Flag(this, TEXT("bGrenadeAiming")) || Flag(this, TEXT("bThrowingGrenade")) ||
        Stock(this, TEXT("GrenadeCount")) <= 0 || !GrenadePreviewMaterial) return;

    auto* Preview = UGameplayStatics::SpawnDecalAtLocation(this, GrenadePreviewMaterial, FVector(50, 450, 450),
        FVector::ZeroVector, FRotator(-90, 0, 0));
    if (!Preview) return;
    SetObject(this, TEXT("GrenadePreviewDecalRef"), Preview);
    if (!GrenadeTrajectory)
    {
        GrenadeTrajectory = NewObject<ULineBatchComponent>(this);
        GrenadeTrajectory->RegisterComponent();
    }
    Write<FBoolProperty>(this, TEXT("bGrenadeAiming"), true);
    if (auto* InHand = Object<USceneComponent>(this, TEXT("GrenadeInHand"))) InHand->SetVisibility(true);
}

void AOutpostPlayerCharacter::UpdateNativeGrenadePreview()
{
    if (!Flag(this, TEXT("bGrenadeAiming"))) return;
    auto* Camera = Object<UCameraComponent>(this, TEXT("FPS_Camera"));
    auto* Preview = Object<UDecalComponent>(this, TEXT("GrenadePreviewDecalRef"));
    if (!Camera || !IsValid(Preview)) return;

    FVector Origin, Velocity;
    GetNativeGrenadeLaunch(*Camera, Origin, Velocity);
    WriteStructure(this, TEXT("PredictedGrenadeVelocity"), Velocity);
    const TSubclassOf<AActor> GrenadeClass = Object<UClass>(this, TEXT("GrenadeClass"));
    const auto* Motion = AActor::GetActorClassDefaultComponent<UProjectileMovementComponent>(GrenadeClass);
    const auto* Sphere = AActor::GetActorClassDefaultComponent<USphereComponent>(GrenadeClass);
    const float Radius = Sphere ? Sphere->GetScaledSphereRadius() : 10.0f;
    const float Fuse = GrenadeClass ? Number(GrenadeClass->GetDefaultObject(), TEXT("FuseTime"), 2.5) : 2.5;
    FPredictProjectilePathParams Params(Radius, Origin, Velocity, Fuse, ECC_Visibility, this);
    Params.OverrideGravityZ = GetWorld()->GetGravityZ() * (Motion ? Motion->ProjectileGravityScale : 1.0f);
    Params.SimFrequency = 30;
    Params.bTraceWithCollision = !Sphere;
    FPredictProjectilePathResult Path;
    bool bImpact = UGameplayStatics::PredictProjectilePath(this, Params, Path);
    int32 VisiblePoints = Path.PathData.Num();
    if (Sphere)
    {
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(OutpostGrenadePreview), false, this);
        const FCollisionResponseParams Responses(Sphere->GetCollisionResponseToChannels());
        const FCollisionShape Shape = FCollisionShape::MakeSphere(Radius);
        for (int32 Index = 1; Index < Path.PathData.Num(); ++Index)
        {
            if (GetWorld()->SweepSingleByChannel(Path.HitResult, Path.PathData[Index - 1].Location,
                Path.PathData[Index].Location, FQuat::Identity, Sphere->GetCollisionObjectType(), Shape, Query, Responses))
            {
                bImpact = true;
                VisiblePoints = Index;
                break;
            }
        }
    }
    if (bImpact)
    {
        const auto& Hit = Path.HitResult;
        Preview->SetWorldLocationAndRotation(Hit.ImpactPoint + Hit.ImpactNormal * 5, (-Hit.ImpactNormal).Rotation(),
            false, nullptr, ETeleportType::TeleportPhysics);
    }
    Preview->SetVisibility(bImpact);
    Write<FBoolProperty>(this, TEXT("HasGrenadeImpact"), bImpact);
    if (GrenadeTrajectory)
    {
        GrenadeTrajectory->SetVisibility(true);
        GrenadeTrajectory->Flush();
        for (int32 Index = 3; Index < VisiblePoints; Index += 3)
            GrenadeTrajectory->DrawPoint(Path.PathData[Index].Location, FLinearColor(0.10f, 0.85f, 1.0f), 5.0f, SDPG_World);
        if (bImpact)
            GrenadeTrajectory->DrawPoint(Path.HitResult.ImpactPoint + Path.HitResult.ImpactNormal * 5.0,
                FLinearColor(1.0f, 0.55f, 0.06f), 11.0f, SDPG_World);
    }
}

void AOutpostPlayerCharacter::DestroyNativeGrenadePreview()
{
    if (GrenadeTrajectory)
    {
        GrenadeTrajectory->Flush();
        GrenadeTrajectory->SetVisibility(false);
    }
    if (auto* Preview = Object<UDecalComponent>(this, TEXT("GrenadePreviewDecalRef")); IsValid(Preview)) Preview->DestroyComponent();
    SetObject(this, TEXT("GrenadePreviewDecalRef"), nullptr);
}

void AOutpostPlayerCharacter::ThrowNativeGrenade()
{
    if (!Flag(this, TEXT("bGrenadeAiming"))) return;
    auto* Camera = Object<UCameraComponent>(this, TEXT("FPS_Camera"));
    auto* Anim = GetMesh()->GetAnimInstance();
    auto* Montage = Object<UAnimMontage>(this, TEXT("Grenade Montage"));
    if (!Camera || !Anim || !Montage) return;

    FVector Origin, Velocity;
    GetNativeGrenadeLaunch(*Camera, Origin, Velocity);
    if (Anim->Montage_Play(Montage) <= 0) return;
    GrenadeLaunchOffset = Origin - GetActorLocation();
    GrenadeLaunchVelocity = Velocity;
    WriteStructure(this, TEXT("ConfirmedGrenadeRotation"), Velocity.Rotation());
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
    auto* Class = Object<UClass>(this, TEXT("GrenadeClass"));
    if (!Class) return;
    FActorSpawnParameters Params;
    Params.Owner = this;
    Params.Instigator = this;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
    auto* Grenade = GetWorld()->SpawnActor<AActor>(
        Class, GetActorLocation() + GrenadeLaunchOffset, GrenadeLaunchVelocity.Rotation(), Params);
    if (!Grenade) return;

    bNativeGrenadeReleased = true;
    if (auto* Move = Grenade->FindComponentByClass<UProjectileMovementComponent>())
    {
        if (auto* Collision = Cast<UPrimitiveComponent>(Move->UpdatedComponent))
            Collision->IgnoreActorWhenMoving(this, true);
        Move->MaxSpeed = 0.0f;
        Move->Velocity = GrenadeLaunchVelocity;
        Move->UpdateComponentVelocity();
    }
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
