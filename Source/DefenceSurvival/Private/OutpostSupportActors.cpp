#include "OutpostSupportActors.h"

#include "Components/StaticMeshComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "OutpostBlueprintInterop.h"
#include "Sound/SoundBase.h"

namespace
{
using namespace OutpostBlueprint;

void ApplyExplosion(AActor& Actor, const FVector& Origin, float EffectScale, float Falloff)
{
    if (auto* Effect = Object<UNiagaraSystem>(&Actor, TEXT("ExplosionEffect")))
        UNiagaraFunctionLibrary::SpawnSystemAtLocation(&Actor, Effect, Origin, FRotator::ZeroRotator, FVector(EffectScale));
    if (auto* Sound = Object<USoundBase>(&Actor, TEXT("ExplosionSound")))
        UGameplayStatics::PlaySoundAtLocation(&Actor, Sound, Origin);
    UGameplayStatics::ApplyRadialDamageWithFalloff(&Actor, Number(&Actor, TEXT("ExplosionDamage")),
        Number(&Actor, TEXT("MinimumDamage")), Origin, Number(&Actor, TEXT("InnerRadius")),
        Number(&Actor, TEXT("OuterRadius")), Falloff, nullptr, {}, &Actor, Actor.GetInstigatorController());
}
}

AOutpostGrenade::AOutpostGrenade()
{
    PrimaryActorTick.bCanEverTick = true;
}

void AOutpostGrenade::BeginPlay()
{
    Super::BeginPlay();
    if (!GetWorldTimerManager().TimerExists(Fuse)) PrimeNativeGrenade();
}

void AOutpostGrenade::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    SpinNativeGrenade(DeltaSeconds);
}

void AOutpostGrenade::PrimeNativeGrenade()
{
    WriteStructure(this, TEXT("GrenadeSpinSpeed"), FRotator(FMath::FRandRange(-200.0, 200.0),
        FMath::FRandRange(-500.0, 500.0), FMath::FRandRange(400.0, 800.0)));
    GetWorldTimerManager().SetTimer(Fuse, this, &AOutpostGrenade::ExplodeNativeGrenade, Number(this, TEXT("FuseTime")));
}

void AOutpostGrenade::SpinNativeGrenade(float DeltaSeconds)
{
    auto* Mesh = Object<UStaticMeshComponent>(this, TEXT("StaticMesh"));
    auto* Move = Object<UProjectileMovementComponent>(this, TEXT("ProjectileMovement"));
    const auto* Spin = Structure<FRotator>(this, TEXT("GrenadeSpinSpeed"));
    if (Mesh && Move && Spin)
        Mesh->AddLocalRotation(*Spin * (DeltaSeconds * FMath::Clamp(Move->Velocity.Length() / 1200.0, 0.0, 1.0)));
}

void AOutpostGrenade::ExplodeNativeGrenade()
{
    if (Flag(this, TEXT("bExploded"))) return;
    Write<FBoolProperty>(this, TEXT("bExploded"), true);
    ApplyExplosion(*this, GetActorLocation(), 2, Number(this, TEXT("DamageFalloff")));
    Destroy();
}

FVector AOutpostAirStrike::BombLocation(int32 Index)
{
    const auto* Direction = Structure<FVector>(this, TEXT("StrikeDirection"));
    const double Jitter = Number(this, TEXT("RandomOffset"));
    return GetActorLocation() + (Direction ? *Direction : FVector::ForwardVector) *
        (Index * Number(this, TEXT("ExplosionSpacing"))) + FVector(FMath::FRandRange(-Jitter, Jitter),
        FMath::FRandRange(-Jitter, Jitter), 0);
}

void AOutpostAirStrike::BeginPlay()
{
    Super::BeginPlay();
    if (!GetWorldTimerManager().TimerExists(BombTimer)) ScheduleNativeAirStrike();
}

void AOutpostAirStrike::ScheduleNativeAirStrike()
{
    if (auto* Sound = Object<USoundBase>(this, TEXT("IncomingSound")))
        UGameplayStatics::PlaySoundAtLocation(this, Sound, BombLocation(Read<FIntProperty>(this, TEXT("CurrentExplosionIndex"), 0)));
    GetWorldTimerManager().SetTimer(BombTimer, this, &AOutpostAirStrike::StartNativeBombing, Number(this, TEXT("WarningTime")));
}

void AOutpostAirStrike::StartNativeBombing()
{
    Write<FIntProperty>(this, TEXT("CurrentExplosionIndex"), 0);
    SpawnNativeBomb();
}

void AOutpostAirStrike::SpawnNativeBomb()
{
    const int32 Index = Read<FIntProperty>(this, TEXT("CurrentExplosionIndex"), 0);
    if (Index >= Read<FIntProperty>(this, TEXT("ExplosionCount"), 0))
    {
        SetLifeSpan(2);
        return;
    }
    ApplyExplosion(*this, BombLocation(Index), 1, 1);
    Write<FIntProperty>(this, TEXT("CurrentExplosionIndex"), Index + 1);
    GetWorldTimerManager().SetTimer(BombTimer, this, &AOutpostAirStrike::SpawnNativeBomb, Number(this, TEXT("ExplosionInterval")));
}
