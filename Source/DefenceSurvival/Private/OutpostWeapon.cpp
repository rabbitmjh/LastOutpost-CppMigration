#include "OutpostWeapon.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Camera/CameraComponent.h"
#include "Camera/CameraShakeBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "OutpostBlueprintInterop.h"

namespace
{
    using namespace OutpostBlueprint;

    constexpr int64 AutomaticFire = 2;
    constexpr int64 Shotgun = 2;
    constexpr int32 ShotgunPellets = 9;

    int32 Ammo(const UObject* Weapon, FName Name)
    {
        return Read<FIntProperty>(Weapon, Name, 0);
    }

    void InvokeHit(AActor& Weapon, FName Event, FName Parameter, const FHitResult& Hit)
    {
        UFunction* Function = Weapon.FindFunction(Event);
        if (!Function || Function->NumParms != 1) return;
        FStructOnScope Data(Function);
        if (SetInput(Function, Data, Parameter, Hit))
            Weapon.ProcessEvent(Function, Data.GetStructMemory());
    }
}

void AOutpostWeapon::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    GetWorldTimerManager().ClearTimer(FireTimer);
    GetWorldTimerManager().ClearTimer(GroundSettleTimer);
    Super::EndPlay(EndPlayReason);
}

void AOutpostWeapon::SetNativeTrigger(bool bPressed, AController* FiringController, UCameraComponent* Camera, AActor* ShooterActor)
{
    auto* Shooter = Cast<ACharacter>(ShooterActor);
    if (!IsValid(Shooter) || !SetObject(this, TEXT("character"), Shooter)) return;
    SetObject(this, TEXT("theInstigator"), FiringController);
    SetObject(this, TEXT("cameraActive"), Camera);
    Write<FBoolProperty>(this, TEXT("isFiring?"), bPressed);
    if (!bPressed) GetWorldTimerManager().ClearTimer(FireTimer);
    FireNativeRound();
}

void AOutpostWeapon::FireNativeRound()
{
    auto* Shooter = Object<ACharacter>(this, TEXT("character"));
    if (!IsValid(Shooter)) return;
    const int32 Magazine = Ammo(this, TEXT("CurrentClip"));
    if (!Flag(this, TEXT("isFiring?")) || Magazine <= 0 || Flag(Shooter, TEXT("isReloading")) ||
        Flag(Shooter, TEXT("isHolstering?")) || Flag(Shooter, TEXT("isDead")))
    {
        Write<FBoolProperty>(this, TEXT("isFiring?"), false);
        Write<FBoolProperty>(Shooter, TEXT("isShooting"), false);
        return;
    }

    Write<FIntProperty>(this, TEXT("CurrentClip"), Magazine - 1);
    TraceNativeRound(*Shooter);
    if (EnumValue(this, TEXT("Firemode")) == AutomaticFire)
    {
        const float Interval = Number(this, TEXT("shootSpeed"));
        if (Interval > 0.0f)
            GetWorldTimerManager().SetTimer(FireTimer, this, &AOutpostWeapon::FireNativeRound, Interval);
    }
    PlayNativeShootingMontages();
}

void AOutpostWeapon::TraceNativeRound(ACharacter& Shooter)
{
    const auto* Gun = Object<USkeletalMeshComponent>(this, TEXT("FP_Gun"));
    const auto* Camera = Object<UCameraComponent>(this, TEXT("cameraActive"));
    if (!Gun || !Camera) return;

    const bool bShotgun = EnumValue(this, TEXT("weaponType")) == Shotgun;
    const FVector Muzzle = Gun->GetSocketLocation(TEXT("Muzzle"));
    FVector ViewOrigin = Camera->GetComponentLocation();
    FRotator ViewRotation = Camera->GetComponentRotation();
    if (const auto* Controller = Cast<APlayerController>(Shooter.GetController()))
        Controller->GetPlayerViewPoint(ViewOrigin, ViewRotation);

    const FVector Forward = ViewRotation.Vector();
    const double Range = bShotgun ? 1000.0 : 1000000.0;
    const float SpreadYaw = Number(this, TEXT("Spread_Right"));
    const float SpreadPitch = Number(this, TEXT("Spread_Up"));
    const TArray<AActor*> IgnoredActors{&Shooter};

    Write<FBoolProperty>(&Shooter, TEXT("isShooting"), true);
    for (int32 Pellet = 0; Pellet < (bShotgun ? ShotgunPellets : 1); ++Pellet)
    {
        const FVector Direction = bShotgun
            ? UKismetMathLibrary::RandomUnitVectorInEllipticalConeInDegrees(Forward, SpreadYaw, SpreadPitch)
            : Forward;
        const FVector ViewEnd = ViewOrigin + Direction * Range;
        FHitResult ViewHit;
        UKismetSystemLibrary::LineTraceSingle(this, ViewOrigin, ViewEnd, TraceTypeQuery2, false,
            IgnoredActors, EDrawDebugTrace::None, ViewHit, true);

        // Aim at the surface under the reticle, then check for cover in front of the muzzle.
        const FVector AimPoint = ViewHit.bBlockingHit ? ViewHit.ImpactPoint : ViewEnd;
        const FVector MuzzleToAim = AimPoint - Muzzle;
        FHitResult Hit = ViewHit;
        if (FVector::DotProduct(MuzzleToAim, Direction) > 0.0)
        {
            FHitResult MuzzleHit;
            const FVector MuzzleEnd = AimPoint + MuzzleToAim.GetSafeNormal();
            if (UKismetSystemLibrary::LineTraceSingle(this, Muzzle, MuzzleEnd, TraceTypeQuery2, false,
                IgnoredActors, EDrawDebugTrace::None, MuzzleHit, true))
                Hit = MuzzleHit;
        }
        InvokeHit(*this, TEXT("SetDamageShoot"), TEXT("HitResult"), Hit);
        InvokeHit(*this, TEXT("MonsterHitNiagara"), TEXT("InHit"), Hit);
    }
    ApplyNativeRecoil();
}

void AOutpostWeapon::ApplyNativeHit(const FHitResult& Hit)
{
    auto* Victim = Hit.GetActor();
    auto* Shooter = Object<ACharacter>(this, TEXT("character"));
    if (!IsValid(Victim) || Victim == Shooter) return;

    const double Base = Number(this, TEXT("DamageMin"));
    const float Damage = Hit.BoneName == TEXT("Head") ? Base * 2.0 : Base;
    UGameplayStatics::ApplyPointDamage(Victim, Damage, Hit.Location, Hit,
        Object<AController>(this, TEXT("theInstigator")), Shooter, nullptr);
}

void AOutpostWeapon::ReloadNativeWeapon()
{
    if (Flag(this, TEXT("isReloading?")) || Ammo(this, TEXT("MaxClip")) <= 0 ||
        Ammo(this, TEXT("CurrentClip")) >= Ammo(this, TEXT("ClipSize"))) return;

    auto* Shooter = Object<ACharacter>(this, TEXT("character"));
    if (!Shooter) Shooter = Cast<ACharacter>(GetOwner());
    if (!IsValid(Shooter)) return;

    auto* CharacterAnim = Shooter->GetMesh()->GetAnimInstance();
    auto* CharacterMontage = Object<UAnimMontage>(this, TEXT("reloadAnimMontage"));
    if (!CharacterAnim || !CharacterMontage) return;

    if (auto* Gun = Object<USkeletalMeshComponent>(this, TEXT("FP_Gun")))
    {
        if (auto* GunAnim = Gun->GetAnimInstance())
        {
            if (auto* GunMontage = Object<UAnimMontage>(this, TEXT("ReloadAnimMontage_Weapon")))
                GunAnim->Montage_Play(GunMontage);
        }
    }
    if (CharacterAnim->Montage_Play(CharacterMontage) <= 0.0f) return;

    ReloadingCharacter = Shooter;
    Write<FBoolProperty>(this, TEXT("isReloading?"), true);
    Write<FBoolProperty>(Shooter, TEXT("isReloading"), true);
    FOnMontageEnded Finish;
    Finish.BindUObject(this, &AOutpostWeapon::FinishNativeReload);
    CharacterAnim->Montage_SetEndDelegate(Finish, CharacterMontage);
}

void AOutpostWeapon::FinishNativeReload(UAnimMontage*, bool bInterrupted)
{
    Write<FBoolProperty>(this, TEXT("isReloading?"), false);
    if (auto* Shooter = ReloadingCharacter.Get())
        Write<FBoolProperty>(Shooter, TEXT("isReloading"), false);
    ReloadingCharacter.Reset();

    if (bInterrupted) return;
    const int32 Magazine = Ammo(this, TEXT("CurrentClip"));
    const int32 Reserve = Ammo(this, TEXT("MaxClip"));
    const int32 Transfer = FMath::Max(0, FMath::Min(Ammo(this, TEXT("ClipSize")) - Magazine, Reserve));
    Write<FIntProperty>(this, TEXT("CurrentClip"), Magazine + Transfer);
    Write<FIntProperty>(this, TEXT("MaxClip"), Reserve - Transfer);
}

void AOutpostWeapon::InitializeNativeWeaponPhysics()
{
    if (const auto* Scope = Object<UCameraComponent>(this, TEXT("ScopeCamera")))
        Write<FDoubleProperty>(this, TEXT("fieldOfView"), Scope->FieldOfView);

    if (GetOwner())
    {
        SetNativeCarriedPhysics(true);
        return;
    }

    constexpr float GroundSettleSeconds = 10;
    GetWorldTimerManager().SetTimer(GroundSettleTimer, this, &AOutpostWeapon::FinishNativeGroundSettle, GroundSettleSeconds);
}

void AOutpostWeapon::SetNativeCarriedPhysics(bool bCarried)
{
    GetWorldTimerManager().ClearTimer(GroundSettleTimer);
    if (auto* Gun = Object<USkeletalMeshComponent>(this, TEXT("FP_Gun")))
    {
        Gun->SetSimulatePhysics(false);
        Gun->SetCollisionEnabled(bCarried ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
    }
    SetActorEnableCollision(!bCarried);
}

void AOutpostWeapon::FinishNativeGroundSettle()
{
    if (!GetOwner())
        if (auto* Gun = Object<USkeletalMeshComponent>(this, TEXT("FP_Gun"))) Gun->SetSimulatePhysics(false);
}

void AOutpostWeapon::PlayNativeShootingMontages()
{
    if (auto* Shooter = Object<ACharacter>(this, TEXT("character")))
        if (auto* Montage = Object<UAnimMontage>(this, TEXT("animShootingMontage"))) Shooter->PlayAnimMontage(Montage);

    if (auto* Gun = Object<USkeletalMeshComponent>(this, TEXT("FP_Gun")))
        if (auto* Anim = Gun->GetAnimInstance())
            if (auto* Montage = Object<UAnimMontage>(this, TEXT("AnimWeaponShootMontage"))) Anim->Montage_Play(Montage);
}

void AOutpostWeapon::ApplyNativeRecoil()
{
    auto* Shooter = Object<ACharacter>(this, TEXT("character"));
    if (!IsValid(Shooter)) return;
    Shooter->AddControllerYawInput(FMath::FRandRange(-1.0f, 1.0f));
    Shooter->AddControllerPitchInput(FMath::FRandRange(0.2f, -1.0f));

    if (Shooter->IsLocallyControlled() && RecoilShake)
        if (auto* Controller = Cast<APlayerController>(Shooter->GetController())) Controller->ClientStartCameraShake(RecoilShake);
}
