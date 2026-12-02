#include "OutpostUI.h"
#include "OutpostPlayerCharacter.h"

#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/MaterialParameterCollection.h"
#include "OutpostBlueprintInterop.h"
#include "OutpostScoreLibrary.h"

namespace
{
using namespace OutpostBlueprint;

UClass* WidgetClass(UObject* Owner, FName Field)
{
    const auto* Property = FindFProperty<FObjectPropertyBase>(Owner->GetClass(), Field);
    return Property ? Property->PropertyClass.Get() : nullptr;
}

int32 UIInteger(const UObject* Owner, FName Field)
{
    return Read<FIntProperty>(Owner, Field, 0);
}
}

void AOutpostPlayerController::InitializeNativeGameplayUI()
{
    if (!IsLocalPlayerController()) return;
    if (auto* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()); Subsystem && GameplayMapping)
        Subsystem->AddMappingContext(GameplayMapping, 0);

    if (auto* HUD = CreateWidget<UUserWidget>(this, WidgetClass(this, TEXT("WBP UI"))))
    {
        SetObject(this, TEXT("WBP UI"), HUD);
        HUD->AddToViewport();
    }
    SetInputMode(FInputModeGameOnly());
    bShowMouseCursor = false;

    if (UsesNativeTouchControls())
        if (auto* Touch = CreateWidget<UUserWidget>(this, Object<UClass>(this, TEXT("Touch Controls Widget Class"))))
            Touch->AddToViewport();
}

bool AOutpostPlayerController::UsesNativeTouchControls() const
{
    const FString Platform = UGameplayStatics::GetPlatformName();
    return Platform == TEXT("Android") || Platform == TEXT("iOS") || Flag(this, TEXT("Force Touch Controls"));
}

void AOutpostLevelScript::ShowNativeMenu(TSubclassOf<UUserWidget> MenuClass)
{
    auto* Controller = UGameplayStatics::GetPlayerController(this, 0);
    if (!IsValid(Controller) || !MenuClass) return;
    auto* Menu = CreateWidget<UUserWidget>(Controller, MenuClass);
    if (!Menu) return;
    Menu->AddToViewport(1);
    FInputModeUIOnly Mode;
    Mode.SetWidgetToFocus(Menu->TakeWidget());
    Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    Controller->SetInputMode(Mode);
    Controller->bShowMouseCursor = true;
}

void AOutpostLevelScript::InitializeNativeArena(UMaterialParameterCollection* Collection)
{
    if (!Collection) return;
    UKismetMaterialLibrary::SetScalarParameterValue(this, Collection, TEXT("Autumn"), 0);
    UKismetMaterialLibrary::SetScalarParameterValue(this, Collection, TEXT("Winter"), 0);
    UKismetMaterialLibrary::SetScalarParameterValue(this, Collection, TEXT("Wind Intensity"), 2);
    Write<FIntProperty>(this, TEXT("Seasons"), 0);
}

void UOutpostMenu::InitializeNativeHelp()
{
    auto* Owner = GetOwningPlayer();
    auto* Class = WidgetClass(this, TEXT("HowTo"));
    if (!Owner || !Class) return;
    if (auto* Help = CreateWidget<UUserWidget>(Owner, Class))
    {
        SetObject(this, TEXT("HowTo"), Help);
        Help->AddToViewport(2);
        Help->SetVisibility(ESlateVisibility::Collapsed);
    }
}

void UOutpostMenu::ShowNativeHelp()
{
    if (auto* Help = Object<UUserWidget>(this, TEXT("HowTo"))) Help->SetVisibility(ESlateVisibility::Visible);
}

void UOutpostMenu::HideNativeHelp()
{
    SetVisibility(ESlateVisibility::Collapsed);
}

void UOutpostMenu::OpenNativeGame()
{
    UGameplayStatics::OpenLevel(this, TEXT("GameMap"));
}

void UOutpostMenu::OpenNativeStart()
{
    UGameplayStatics::OpenLevel(this, TEXT("StartMap"));
}

void UOutpostMenu::ExitNativeGame()
{
    UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

void UOutpostMenu::SetNativeScoreLine(const FString& Name, const FString& Suffix, int32 Score, int32 Count, int32 ScoreValue, UTextBlock* Label)
{
    if (Label) Label->SetText(FText::FromString(FString::Printf(TEXT("남은 %s %d%s X %d = %d점"),
        *Name, Count, *Suffix, ScoreValue, Score)));
}

void UOutpostMenu::ShowNativeScore()
{
    auto* Game = GetGameInstance();
    if (!Game) return;
    const int32 Counts[] = {UIInteger(Game, TEXT("ResultAssaultAmmo")), UIInteger(Game, TEXT("ResultPistolAmmo")),
        UIInteger(Game, TEXT("ResultShotgunAmmo")), UIInteger(Game, TEXT("ResultGrenadeCount")), UIInteger(Game, TEXT("ResultAirStrikeCount"))};
    int32 Scores[5] = {};
    int32 Total = 0;
    UOutpostScoreLibrary::CalculateVictoryScore(Counts[0], Counts[1], Counts[2], Counts[3], Counts[4],
        Scores[0], Scores[1], Scores[2], Scores[3], Scores[4], Total);
    const FName Values[] = {TEXT("ScoreAssult"), TEXT("ScorePistol"), TEXT("ScoreShotgun"), TEXT("ScoreGrenade"), TEXT("ScoreAirStrike")};
    const FName Labels[] = {TEXT("ScoreText_Assult"), TEXT("ScoreText_Pistol"), TEXT("ScoreText_Shotgun"), TEXT("ScoreText_Grenade"), TEXT("ScoreText_AirStrike")};
    const FName Weights[] = {TEXT("AssultValue"), TEXT("PistolValue"), TEXT("ShotgunValue"), TEXT("GrenadeValue"), TEXT("AirStrikeValue")};
    const TCHAR* Names[] = {TEXT("소총 탄약"), TEXT("권총 탄약"), TEXT("샷건 탄약"), TEXT("수류탄"), TEXT("항공폭격")};
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Values); ++Index)
    {
        Write<FIntProperty>(this, Values[Index], Scores[Index]);
        SetNativeScoreLine(Names[Index], Index == 4 ? TEXT("회") : TEXT("개"), Scores[Index], Counts[Index],
            UIInteger(this, Weights[Index]), Object<UTextBlock>(this, Labels[Index]));
    }
    Write<FIntProperty>(this, TEXT("ScoreSum"), Total);
    if (auto* Label = Object<UTextBlock>(this, TEXT("ScoreSumText")))
        Label->SetText(FText::FromString(FString::Printf(TEXT("%d점"), Total)));
}

void AOutpostPlayerCharacter::InitializeNativeHelpPopup()
{
    auto* PopupController = UGameplayStatics::GetPlayerController(this, 0);
    auto* Class = WidgetClass(this, TEXT("WBPPopup"));
    if (!PopupController || !Class || Object<UUserWidget>(this, TEXT("WBPPopup"))) return;
    if (auto* Popup = CreateWidget<UUserWidget>(PopupController, Class))
    {
        SetObject(this, TEXT("WBPPopup"), Popup);
        Popup->AddToViewport(1);
        Popup->SetVisibility(ESlateVisibility::Collapsed);
    }
}

void AOutpostPlayerCharacter::ShowNativeHelpPopup()
{
    if (auto* Popup = Object<UUserWidget>(this, TEXT("WBPPopup"))) Popup->SetVisibility(ESlateVisibility::Visible);
}

void AOutpostPlayerCharacter::HideNativeHelpPopup()
{
    if (auto* Popup = Object<UUserWidget>(this, TEXT("WBPPopup"))) Popup->SetVisibility(ESlateVisibility::Collapsed);
}
