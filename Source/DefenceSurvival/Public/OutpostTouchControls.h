#pragma once

#include "Blueprint/UserWidget.h"
#include "OutpostTouchControls.generated.h"

UCLASS()
class DEFENCESURVIVAL_API UOutpostThumbstick : public UUserWidget
{
    GENERATED_BODY()

public:
    FVector2D ReadTouch(APlayerController& Controller, int32 OtherFinger);
    int32 GetFinger() const { return Finger; }

protected:
    virtual void NativePreConstruct() override;

private:
    int32 Finger = INDEX_NONE;
    FVector2D TouchOrigin = FVector2D::ZeroVector;
};

UCLASS()
class DEFENCESURVIVAL_API UOutpostTouchControls : public UUserWidget
{
    GENERATED_BODY()

protected:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float DeltaSeconds) override;

private:
    UFUNCTION()
    void JumpPressed();
    UFUNCTION()
    void JumpReleased();
};
