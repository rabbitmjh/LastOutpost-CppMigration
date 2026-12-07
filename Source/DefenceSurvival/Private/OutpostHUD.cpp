#include "OutpostUI.h"

#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "OutpostBlueprintInterop.h"

namespace
{
using namespace OutpostBlueprint;

int32 Integer(const UObject* Owner, FName Field)
{
    return Read<FIntProperty>(Owner, Field, 0);
}

void SetText(UObject& Widget, FName Field, FText Value)
{
    if (auto* Label = Object<UTextBlock>(&Widget, Field))
        if (!Label->GetText().EqualTo(Value)) Label->SetText(MoveTemp(Value));
}

FText CountText(int32 Count, int32 Digits = 1)
{
    FNumberFormattingOptions Format;
    Format.MinimumIntegralDigits = Digits;
    return FText::AsNumber(Count, &Format);
}
}

void UOutpostHealthBar::NativeConstruct()
{
    Super::NativeConstruct();
    InitializeNativeHealth();
}

void UOutpostHealthBar::InitializeNativeHealth()
{
    if (auto* Bar = Object<UProgressBar>(this, TEXT("HPBar")))
        Bar->SetPercent(Number(this, TEXT("CurrentHealth")));
}

void UOutpostHealthBar::UpdateNativeHealth(double InCurrentHP)
{
    const double FullHealth = Number(this, TEXT("FullHealth"));
    if (auto* Bar = Object<UProgressBar>(this, TEXT("HPBar")))
        Bar->SetPercent(FullHealth > 0 ? InCurrentHP / FullHealth : 0);
}

void UOutpostHealthBar::SetNativeHealthOwner(AActor* InParent)
{
    SetObject(this, TEXT("ParentActor"), InParent);
}

void UOutpostHUD::NativeConstruct()
{
    Super::NativeConstruct();
    InitializeNativeHUD();
}

void UOutpostHUD::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
    Super::NativeTick(Geometry, DeltaSeconds);
    RefreshNativeHUD(DeltaSeconds);
}

void UOutpostHUD::InitializeNativeHUD()
{
    const auto* Player = UGameplayStatics::GetPlayerPawn(this, 0);
    if (auto* Bar = Object<UOutpostHealthBar>(this, TEXT("WBP_HPBar")); Bar && IsValid(Player))
    {
        Write<FDoubleProperty>(Bar, TEXT("CurrentHealth"), Number(Player, TEXT("curentHealth")));
        Write<FDoubleProperty>(Bar, TEXT("FullHealth"), Number(Player, TEXT("maxHealth")));
    }
    LastWeaponIcon = INDEX_NONE;
}

void UOutpostHUD::RefreshNativeHUD(float DeltaSeconds)
{
    UpdateNativePopupColor(DeltaSeconds);
    const auto* Player = UGameplayStatics::GetPlayerPawn(this, 0);
    if (!IsValid(Player)) return;
    if (const auto* Weapon = Object<AActor>(Player, TEXT("ActiveWeapon")); IsValid(Weapon))
    {
        Write<FIntProperty>(this, TEXT("CurrentAmmo"), Integer(Weapon, TEXT("CurrentClip")));
        Write<FIntProperty>(this, TEXT("MaxAmmo"), Integer(Weapon, TEXT("MaxClip")));
    }
    Write<FIntProperty>(this, TEXT("CurrentGrenade"), Integer(Player, TEXT("GrenadeCount")));
    Write<FIntProperty>(this, TEXT("MaxGrenade"), Integer(Player, TEXT("MaxGrenadeCount")));
    Write<FIntProperty>(this, TEXT("CurrnetAirStrike"), Integer(Player, TEXT("AirStrikeCount")));
    Write<FIntProperty>(this, TEXT("MaxAirStrike"), Integer(Player, TEXT("MaxAirStrikeCount")));
    SetEnumValue(this, TEXT("CurrentWeapon"), EnumValue(Player, TEXT("WeaponType")));
    const double HP = Number(Player, TEXT("curentHealth"));
    const double MaxHP = Number(Player, TEXT("maxHealth"));
    Write<FDoubleProperty>(this, TEXT("CurrentHP"), HP);
    Write<FDoubleProperty>(this, TEXT("MaxHP"), MaxHP);
    if (auto* Bar = Object<UOutpostHealthBar>(this, TEXT("WBP_HPBar")))
    {
        Write<FDoubleProperty>(Bar, TEXT("FullHealth"), MaxHP);
        Bar->UpdateNativeHealth(HP);
    }
    UpdateNativeAmmoText();
    UpdateNativeWeaponIcon();
    UpdateNativeAirStrikeText();
    UpdateNativeWaveNumber();
    UpdateNativeMonsterCount();
    UpdateNativeHPText();
}

void UOutpostHUD::UpdateNativeAmmoText()
{
    const bool bGrenade = EnumValue(this, TEXT("CurrentWeapon")) == 3;
    SetText(*this, TEXT("CurrentAmmoText"),
        CountText(Integer(this, bGrenade ? TEXT("CurrentGrenade") : TEXT("CurrentAmmo")), bGrenade ? 1 : 3));
    SetText(*this, TEXT("MaxAmmoText"),
        CountText(Integer(this, bGrenade ? TEXT("MaxGrenade") : TEXT("MaxAmmo")), bGrenade ? 1 : 3));
}

void UOutpostHUD::UpdateNativeWeaponIcon()
{
    const int32 Index = EnumValue(this, TEXT("CurrentWeapon"));
    if (Index == LastWeaponIcon || !WeaponIcons.IsValidIndex(Index)) return;
    if (auto* Image = Object<UImage>(this, TEXT("WeaponImage")))
    {
        Image->SetBrushFromTexture(WeaponIcons[Index], false);
        LastWeaponIcon = Index;
    }
}

void UOutpostHUD::UpdateNativeAirStrikeText()
{
    SetText(*this, TEXT("AirStrikeCountText"), CountText(Integer(this, TEXT("CurrnetAirStrike"))));
}

void UOutpostHUD::UpdateNativeWaveNumber()
{
    SetText(*this, TEXT("CurrentWaveText"), CountText(Integer(this, TEXT("CurrentWave"))));
}

void UOutpostHUD::UpdateNativeMonsterCount()
{
    SetText(*this, TEXT("CurrentMonsterText"), CountText(Integer(this, TEXT("CurrentAlive"))));
}

void UOutpostHUD::UpdateNativeHPText()
{
    FNumberFormattingOptions Format;
    Format.MaximumFractionalDigits = 3;
    SetText(*this, TEXT("CurrentHPText"), FText::AsNumber(Number(this, TEXT("CurrentHP")), &Format));
    SetText(*this, TEXT("MaxHPText"), FText::AsNumber(Number(this, TEXT("MaxHP")), &Format));
}

void UOutpostHUD::UpdateNativePopupColor(double InTime)
{
    const double Phase = PopupTime + InTime;
    PopupTime = FMath::Fmod(Phase, 6.0);
    const double ColorOffset = 2 * UE_PI / 3;
    if (auto* Popup = Object<UTextBlock>(this, TEXT("PopupText")))
        Popup->SetColorAndOpacity(FSlateColor(FLinearColor(FMath::Max(0.0, FMath::Sin(Phase)),
            FMath::Max(0.0, FMath::Sin(Phase - ColorOffset)), FMath::Max(0.0, FMath::Sin(Phase + ColorOffset)))));
}

void UOutpostHUD::ShowNativeWave()
{
    if (auto* Box = Object<UWidget>(this, TEXT("WaveTextBox"))) Box->SetVisibility(ESlateVisibility::HitTestInvisible);
    SetText(*this, TEXT("WaveNumber"), CountText(Integer(this, TEXT("CurrentWave"))));
    SetText(*this, TEXT("CurrentAliveMonster"), CountText(Integer(this, TEXT("CurrentAlive"))));
    if (auto* World = GetWorld())
    {
        auto& Timer = World->GetTimerManager();
        const float Delay = Number(this, TEXT("WaveTextDelayTime"));
        if (Delay > 0) Timer.SetTimer(WaveBannerTimer, this, &UOutpostHUD::HideNativeWave, Delay);
        else WaveBannerTimer = Timer.SetTimerForNextTick(this, &UOutpostHUD::HideNativeWave);
    }
}

void UOutpostHUD::HideNativeWave()
{
    if (auto* Box = Object<UWidget>(this, TEXT("WaveTextBox"))) Box->SetVisibility(ESlateVisibility::Collapsed);
}

void UOutpostHUD::NativeDestruct()
{
    if (auto* World = GetWorld()) World->GetTimerManager().ClearTimer(WaveBannerTimer);
    Super::NativeDestruct();
}
