#include "OutpostTouchControls.h"

#include "Blueprint/SlateBlueprintLibrary.h"
#include "Components/Button.h"
#include "Components/SizeBox.h"
#include "GameFramework/PlayerController.h"
#include "OutpostBlueprintInterop.h"
#include "OutpostPlayerCharacter.h"

namespace
{
FVector2D StickSize(UOutpostThumbstick& Widget)
{
    if (const auto* Size = OutpostBlueprint::Structure<FVector2D>(&Widget, TEXT("Thumbstick Size")))
        return *Size;
    return Widget.GetCachedGeometry().GetLocalSize();
}
}

void UOutpostThumbstick::NativePreConstruct()
{
    Super::NativePreConstruct();
    if (auto* Container = Cast<USizeBox>(GetWidgetFromName(TEXT("Container"))))
    {
        const FVector2D Size = StickSize(*this);
        if (Size.X > 0) Container->SetWidthOverride(Size.X);
        if (Size.Y > 0) Container->SetHeightOverride(Size.Y);
    }
}

FVector2D UOutpostThumbstick::ReadTouch(APlayerController& Controller, int32 OtherFinger)
{
    auto* Stick = GetWidgetFromName(TEXT("Stick"));
    const auto& Geometry = GetCachedGeometry();
    const FVector2D Size = StickSize(*this);
    if (!Stick || Size.X <= 0 || Size.Y <= 0 || Geometry.GetLocalSize().IsNearlyZero())
        return FVector2D::ZeroVector;

    FVector2D Center, ViewportPosition;
    USlateBlueprintLibrary::LocalToViewport(this, Geometry, Size * 0.5, Center, ViewportPosition);
    float X = 0, Y = 0;
    bool bPressed = false;
    if (Finger != INDEX_NONE)
    {
        Controller.GetInputTouchState(static_cast<ETouchIndex::Type>(Finger), X, Y, bPressed);
        if (!bPressed) Finger = INDEX_NONE;
    }
    if (Finger == INDEX_NONE)
    {
        for (int32 Candidate = ETouchIndex::Touch1; Candidate <= ETouchIndex::Touch2; ++Candidate)
        {
            if (Candidate == OtherFinger) continue;
            Controller.GetInputTouchState(static_cast<ETouchIndex::Type>(Candidate), X, Y, bPressed);
            if (bPressed && FVector2D::Distance(FVector2D(X, Y), Center) <= Size.GetMax())
            {
                Finger = Candidate;
                TouchOrigin = FVector2D(X, Y);
                break;
            }
        }
    }
    if (Finger == INDEX_NONE)
    {
        Stick->SetRenderTranslation(FVector2D::ZeroVector);
        return FVector2D::ZeroVector;
    }

    const FVector2D Radius = Size * 0.5;
    const FVector2D Offset = FVector2D(X, Y) - TouchOrigin;
    const FVector2D Axis(FMath::Clamp(Offset.X / Radius.X, -1.0, 1.0),
        FMath::Clamp(Offset.Y / Radius.Y, -1.0, 1.0));
    Stick->SetRenderTranslation(Axis * Radius);
    const double OutputScale = OutpostBlueprint::Number(this, TEXT("Scale Output"), 1.0);
    return FVector2D(OutpostBlueprint::Flag(this, TEXT("Invert X")) ? -Axis.X : Axis.X,
        OutpostBlueprint::Flag(this, TEXT("Invert Y")) ? -Axis.Y : Axis.Y) * OutputScale;
}

void UOutpostTouchControls::NativeConstruct()
{
    Super::NativeConstruct();
    if (auto* Controller = GetOwningPlayer())
    {
        FInputModeGameAndUI Mode;
        Mode.SetHideCursorDuringCapture(false);
        Controller->SetInputMode(Mode);
        Controller->bShowMouseCursor = true;
    }
    if (auto* JumpButton = Cast<UButton>(GetWidgetFromName(TEXT("Btn_Jump"))))
    {
        JumpButton->OnPressed.AddUniqueDynamic(this, &UOutpostTouchControls::JumpPressed);
        JumpButton->OnReleased.AddUniqueDynamic(this, &UOutpostTouchControls::JumpReleased);
    }
}

void UOutpostTouchControls::NativeDestruct()
{
    if (auto* JumpButton = Cast<UButton>(GetWidgetFromName(TEXT("Btn_Jump"))))
    {
        JumpButton->OnPressed.RemoveDynamic(this, &UOutpostTouchControls::JumpPressed);
        JumpButton->OnReleased.RemoveDynamic(this, &UOutpostTouchControls::JumpReleased);
    }
    JumpReleased();
    Super::NativeDestruct();
}

void UOutpostTouchControls::NativeTick(const FGeometry& MyGeometry, float DeltaSeconds)
{
    Super::NativeTick(MyGeometry, DeltaSeconds);
    auto* Controller = GetOwningPlayer();
    auto* Player = Cast<AOutpostPlayerCharacter>(GetOwningPlayerPawn());
    if (!Controller || !Player) return;
    auto* Move = Cast<UOutpostThumbstick>(GetWidgetFromName(TEXT("Thumbstick_Move")));
    auto* Aim = Cast<UOutpostThumbstick>(GetWidgetFromName(TEXT("Thumbstick_Aim")));
    const int32 PreviousMoveFinger = Move ? Move->GetFinger() : INDEX_NONE;
    if (Move)
    {
        const FVector2D Value = Move->ReadTouch(*Controller, Aim ? Aim->GetFinger() : INDEX_NONE);
        if (PreviousMoveFinger != INDEX_NONE || Move->GetFinger() != INDEX_NONE) Player->ApplyTouchMove(Value);
    }
    if (Aim)
    {
        const FVector2D Value = Aim->ReadTouch(*Controller, Move ? Move->GetFinger() : INDEX_NONE);
        if (Aim->GetFinger() != INDEX_NONE) Player->ApplyTouchLook(Value);
    }
}

void UOutpostTouchControls::JumpPressed()
{
    if (auto* Player = Cast<AOutpostPlayerCharacter>(GetOwningPlayerPawn());
        Player && !OutpostBlueprint::Flag(Player, TEXT("isDead")))
        Player->Jump();
}

void UOutpostTouchControls::JumpReleased()
{
    if (auto* Player = Cast<AOutpostPlayerCharacter>(GetOwningPlayerPawn())) Player->StopJumping();
}
