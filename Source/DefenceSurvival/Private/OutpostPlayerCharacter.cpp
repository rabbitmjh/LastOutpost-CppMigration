#include "OutpostPlayerCharacter.h"

#include "Animation/AnimMontage.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/TimelineComponent.h"
#include "EnhancedInputComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "OutpostBlueprintInterop.h"

namespace
{
    // The remaining weapon and animation Blueprint graphs still consume these fields.
    template<typename Property, typename Value>
    Value Read(const UObject* Target, FName Name, Value Fallback)
    {
        if (IsValid(Target))
        {
            if (const auto* Field = FindFProperty<Property>(Target->GetClass(), Name))
                return Field->GetPropertyValue_InContainer(Target);
        }
        return Fallback;
    }

    double Number(const UObject* Target, FName Name, double Fallback = 0.0)
    {
        return Read<FDoubleProperty>(Target, Name, Fallback);
    }

    bool Flag(const UObject* Target, FName Name)
    {
        return Read<FBoolProperty>(Target, Name, false);
    }

    template<typename T>
    T* Object(const UObject* Target, FName Name)
    {
        if (IsValid(Target))
        {
            if (const auto* Field = FindFProperty<FObjectPropertyBase>(Target->GetClass(), Name))
                return Cast<T>(Field->GetObjectPropertyValue_InContainer(Target));
        }
        return nullptr;
    }

    template<typename T>
    T* Structure(UObject* Target, FName Name)
    {
        if (IsValid(Target))
        {
            if (const auto* Field = FindFProperty<FStructProperty>(Target->GetClass(), Name);
                Field && Field->Struct == TBaseStructure<T>::Get())
                return Field->ContainerPtrToValuePtr<T>(Target);
        }
        return nullptr;
    }

    using OutpostBlueprint::Write;
}

void AOutpostPlayerCharacter::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    auto* Enhanced = Cast<UEnhancedInputComponent>(Input);
    if (!Enhanced) return;

    const auto Bind = [this, Enhanced](FName Name, ETriggerEvent Trigger, auto Method)
    {
        if (const auto* Action = NativeActions.Find(Name); Action && *Action)
            Enhanced->BindAction(Action->Get(), Trigger, this, Method);
    };

    Bind(TEXT("IA_Move"), ETriggerEvent::Triggered, &AOutpostPlayerCharacter::Move);
    Bind(TEXT("IA_Move"), ETriggerEvent::Completed, &AOutpostPlayerCharacter::ClearMove);
    Bind(TEXT("IA_MouseLook"), ETriggerEvent::Triggered, &AOutpostPlayerCharacter::Look);
    Bind(TEXT("IA_Jump"), ETriggerEvent::Triggered, &AOutpostPlayerCharacter::JumpFromInput);
    Bind(TEXT("IA_Boost"), ETriggerEvent::Started, &AOutpostPlayerCharacter::StartBoost);
    Bind(TEXT("IA_Boost"), ETriggerEvent::Completed, &AOutpostPlayerCharacter::StopBoost);
    Bind(TEXT("IA_Crouching"), ETriggerEvent::Started, &AOutpostPlayerCharacter::ToggleCrouch);
    Bind(TEXT("IA_SwitchCamera"), ETriggerEvent::Started, &AOutpostPlayerCharacter::ToggleCamera);
    Bind(TEXT("IA_Aiming"), ETriggerEvent::Started, &AOutpostPlayerCharacter::ToggleAim);
    Bind(TEXT("IA_Leaning_Left"), ETriggerEvent::Started, &AOutpostPlayerCharacter::LeanLeft);
    Bind(TEXT("IA_Leaning_Left"), ETriggerEvent::Completed, &AOutpostPlayerCharacter::ClearLean);
    Bind(TEXT("IA_Leaning_Right"), ETriggerEvent::Started, &AOutpostPlayerCharacter::LeanRight);
    Bind(TEXT("IA_Leaning_Right"), ETriggerEvent::Completed, &AOutpostPlayerCharacter::ClearLean);
}

void AOutpostPlayerCharacter::Move(const FInputActionValue& Value)
{
    if (Flag(this, TEXT("isDead"))) return;
    const FVector2D Axis = Value.Get<FVector2D>();
    const FRotator Heading(0.0, GetControlRotation().Yaw, 0.0);
    const bool bRunningForward = Flag(this, TEXT("isRunning")) && Axis.Y > 0.0;
    GetCharacterMovement()->MaxWalkSpeed = bRunningForward ?
        Number(this, TEXT("run_speed"), 600.0) : Number(this, TEXT("walk_speed"), 300.0);
    AddMovementInput(Heading.Vector(), Axis.Y);
    AddMovementInput(FRotationMatrix(Heading).GetUnitAxis(EAxis::Y), Axis.X);
    const double Speed = GetVelocity().Size2D();
    Write<FDoubleProperty>(this, TEXT("forwardSpeed_Rep"), Axis.Y * Speed);
    Write<FDoubleProperty>(this, TEXT("rightSpeed_Rep"), Axis.X * Speed);
}

void AOutpostPlayerCharacter::ClearMove()
{
    Write<FDoubleProperty>(this, TEXT("forwardSpeed_Rep"), 0.0);
    Write<FDoubleProperty>(this, TEXT("rightSpeed_Rep"), 0.0);
}

void AOutpostPlayerCharacter::Look(const FInputActionValue& Value)
{
    const FVector2D Axis = Value.Get<FVector2D>();
    if (const auto* PC = Cast<APlayerController>(GetController()); PC && PC->PlayerCameraManager)
    {
        PC->PlayerCameraManager->ViewPitchMin = -79.0f;
        PC->PlayerCameraManager->ViewPitchMax = 79.0f;
    }
    AddControllerPitchInput(Axis.Y);
    AddControllerYawInput(Axis.X);
    if (auto* Hair = Object<USkeletalMeshComponent>(this, TEXT("Hair")))
        Hair->SetVisibility(!(Number(this, TEXT("deltaPitch_rep")) < -10.0 && Flag(this, TEXT("isAiming"))));
}

void AOutpostPlayerCharacter::JumpFromInput()
{
    Jump();
}

void AOutpostPlayerCharacter::StartBoost()
{
    Write<FBoolProperty>(this, TEXT("isRunning"), true);
    Write<FBoolProperty>(this, TEXT("isCrouching"), false);
    GetCharacterMovement()->MaxWalkSpeed = Number(this, TEXT("run_speed"), 600.0);
    Write<FBoolProperty>(this, TEXT("isAiming"), false);
}

void AOutpostPlayerCharacter::StopBoost()
{
    Write<FBoolProperty>(this, TEXT("isRunning"), false);
    GetCharacterMovement()->MaxWalkSpeed = Number(this, TEXT("walk_speed"), 300.0);
}

void AOutpostPlayerCharacter::ToggleCrouch()
{
    const bool bCrouching = !Flag(this, TEXT("isCrouching"));
    Write<FBoolProperty>(this, TEXT("isCrouching"), bCrouching);
    if (bCrouching) Write<FBoolProperty>(this, TEXT("isRunning"), false);
    if (auto* Track = Object<UTimelineComponent>(this, bCrouching ? TEXT("crouch") : TEXT("stand")))
        Track->PlayFromStart();
}

void AOutpostPlayerCharacter::ToggleCamera()
{
    auto* First = Object<UCameraComponent>(this, TEXT("FPS_Camera"));
    auto* Third = Object<UCameraComponent>(this, TEXT("TPS_camera"));
    if (!First || !Third) return;

    const bool bThirdPerson = !Flag(this, TEXT("isTPS_Mode"));
    auto* Active = bThirdPerson ? Third : First;
    auto* Inactive = bThirdPerson ? First : Third;
    Active->Activate();
    Inactive->Deactivate();
    Write<FBoolProperty>(this, TEXT("isTPS_Mode"), bThirdPerson);
    if (bThirdPerson) Write<FBoolProperty>(this, TEXT("isAiming"), false);
    if (const auto* Field = FindFProperty<FObjectPropertyBase>(GetClass(), TEXT("CameraActive")))
        Field->SetObjectPropertyValue_InContainer(this, Active);
}

void AOutpostPlayerCharacter::ToggleAim()
{
    if (Flag(this, TEXT("IsAirStrikeTargeting")))
    {
        OutpostBlueprint::InvokeNoArgs(this, TEXT("DestroyAirStrike"));
        return;
    }
    if (Flag(this, TEXT("isReloading")) || Flag(this, TEXT("isShooting")) ||
        Flag(this, TEXT("isHolstering?")) || Flag(this, TEXT("IsSelectingWeapon")) ||
        Flag(this, TEXT("isTPS_Mode"))) return;

    const bool bAiming = !Flag(this, TEXT("isAiming"));
    Write<FBoolProperty>(this, TEXT("isAiming"), bAiming);
    if (bAiming) StopBoost();
}

void AOutpostPlayerCharacter::LeanLeft() { Write<FDoubleProperty>(this, TEXT("lean"), -60.0); }
void AOutpostPlayerCharacter::LeanRight() { Write<FDoubleProperty>(this, TEXT("lean"), 60.0); }
void AOutpostPlayerCharacter::ClearLean() { Write<FDoubleProperty>(this, TEXT("lean"), 0.0); }

void AOutpostPlayerCharacter::UpdateNativeAimOffsets()
{
    const double PreviousYaw = Number(this, TEXT("deltaYaw_rep"));
    const double Delta = Number(this, TEXT("deltaTime"));
    const FRotator Actor = GetActorRotation();
    const FRotator Control = GetControlRotation();
    const FRotator Offset = FMath::RInterpTo(FRotator(Number(this, TEXT("deltaPitch_rep")), PreviousYaw, 0.0),
        (Control - Actor).GetNormalized(), Delta, 8.0);
    const double Yaw = GetVelocity().Size() > 5.0 ? FMath::FInterpTo(PreviousYaw, 0.0, Delta, 2.0)
        : FMath::Clamp(FRotator::NormalizeAxis(Offset.Yaw), -91.0, 91.0);
    Write<FDoubleProperty>(this, TEXT("deltaPitch_rep"), Offset.Pitch);
    Write<FDoubleProperty>(this, TEXT("deltaYaw_rep"), Yaw);
    if (auto* Field = Structure<FRotator>(this, TEXT("actorRot"))) *Field = Actor;
    if (auto* Field = Structure<FRotator>(this, TEXT("ControlRot"))) *Field = Control;

    const double AbsYaw = FMath::Abs(Yaw);
    const bool bMoving = FVector2D(Number(this, TEXT("forwardSpeed_Rep")), Number(this, TEXT("rightSpeed_Rep"))).Size() > 5.0;
    const bool bTurning = !bMoving && AbsYaw > (Flag(this, TEXT("isTurning")) ? 1.0 : 90.0);
    Write<FBoolProperty>(this, TEXT("isTurning"), bTurning);
    if (bMoving || bTurning)
    {
        const double Speed = 5.0 - 2.0 * AbsYaw / 91.0;
        SetActorRotation(FRotator(0.0, FMath::RInterpTo(Actor, Control, Delta, Speed).Yaw, 0.0));
    }
}

void AOutpostPlayerCharacter::UpdateNativeFirstPersonCamera()
{
    auto* Weapon = Object<AActor>(this, TEXT("ActiveWeapon"));
    auto* Camera = Object<UCameraComponent>(this, TEXT("FPS_Camera"));
    if (!Weapon || !Camera) return;

    const double Delta = Number(this, TEXT("deltaTime"));
    const bool bAiming = Flag(this, TEXT("isAiming"));
    if (bAiming)
    {
        if (auto* Scope = Object<UCameraComponent>(Weapon, TEXT("ScopeCamera")))
        {
            const FVector Location = FMath::VInterpTo(Camera->GetComponentLocation(), Scope->GetComponentLocation(), Delta, 5.0);
            Camera->SetWorldTransform(FTransform(Scope->GetComponentQuat(), Location));
            Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, Scope->FieldOfView, Delta, 5.0));
        }
    }
    else if (const auto* Home = Structure<FTransform>(this, TEXT("FPS_cameraLocation")))
    {
        const FVector Location = FMath::VInterpTo(Camera->GetRelativeLocation(), Home->GetLocation(), Delta, 5.0);
        Camera->SetRelativeTransform(FTransform(Home->GetRotation(), Location));
        Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, 90.0, Delta, 8.0));
    }

    if (const auto* Settings = Structure<FPostProcessSettings>(this, bAiming ? TEXT("PostProsess_FPS_zoom") : TEXT("PostProsess_FPS")))
        Camera->PostProcessSettings = *Settings;
    if (auto* IK = Structure<FTransform>(this, TEXT("RightHand_IK")))
    {
        if (const auto* Target = bAiming ? Structure<FTransform>(Weapon, TEXT("RightHand_IK_zoom"))
                                        : Structure<FTransform>(this, TEXT("RightHand_IK_normal")))
            *IK = FTransform(FMath::VInterpTo(IK->GetLocation(), Target->GetLocation(), Delta, 5.0));
    }

    const bool bFast = GetCharacterMovement()->MaxWalkSpeed > Number(this, TEXT("walk_speed"), 300.0);
    const double BlurTarget = bAiming ? (bFast ? 0.05 : 0.02) : (bFast ? 0.1 : 0.0);
    Write<FDoubleProperty>(this, TEXT("cameraBlurTarget"), BlurTarget);
    if (auto* Blur = Object<UMaterialInstanceDynamic>(this, TEXT("M_RadialBlur")))
    {
        const double Value = FMath::FInterpTo(Number(this, TEXT("cameraBlur")), BlurTarget, Delta, 2.0);
        Write<FDoubleProperty>(this, TEXT("cameraBlur"), Value);
        Blur->SetScalarParameterValue(TEXT("BlurDist"), Value);
        FPostProcessSettings Settings;
        Settings.WeightedBlendables.Array.Emplace(1.0f, Blur);
        Camera->PostProcessSettings = Settings;
        if (auto* Third = Object<UCameraComponent>(this, TEXT("TPS_camera"))) Third->PostProcessSettings = Settings;
    }
}

float AOutpostPlayerCharacter::TakeDamage(float Damage, const FDamageEvent& Event,
    AController* InstigatorController, AActor* DamageCauser)
{
    const float Applied = Super::TakeDamage(Damage, Event, InstigatorController, DamageCauser);
    if (Applied == 0.0f || Flag(this, TEXT("isDead"))) return Applied;
    const double Health = FMath::Clamp(Number(this, TEXT("curentHealth")) - Applied,
        0.0, Number(this, TEXT("maxHealth"), 120.0));
    Write<FDoubleProperty>(this, TEXT("curentHealth"), Health);
    if (Health <= 0.0) DieNatively();
    return Applied;
}

void AOutpostPlayerCharacter::DieNatively()
{
    Write<FBoolProperty>(this, TEXT("isDead"), true);
    DisableInput(Cast<APlayerController>(GetController()));
    GetCharacterMovement()->DisableMovement();
    GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    PlayAnimMontage(Object<UAnimMontage>(this, TEXT("DeathMontage")), 1.0f, TEXT("Default"));
    UGameplayStatics::OpenLevel(this, TEXT("LostEndMap"));
}

void AOutpostPlayerCharacter::DisableNativeCharacter()
{
    SetActorHiddenInGame(true);
    SetActorTickEnabled(false);
}

void AOutpostPlayerCharacter::ApplyNativeCrouchHeight(float Height)
{
    if (auto* Arm = Object<USpringArmComponent>(this, TEXT("SpringArm")))
        Arm->SetRelativeLocation(FVector(0.0, 0.0, Height));
}
