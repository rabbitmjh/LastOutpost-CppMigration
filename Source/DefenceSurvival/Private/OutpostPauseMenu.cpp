#include "OutpostUI.h"
#include "OutpostPlayerCharacter.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/InputComponent.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"

#define LOCTEXT_NAMESPACE "OutpostPauseMenu"

void AOutpostPlayerController::SetupInputComponent()
{
    Super::SetupInputComponent();
    InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &AOutpostPlayerController::OpenPauseMenu);
}

void AOutpostPlayerController::OpenPauseMenu()
{
    if (PauseMenu || !IsLocalPlayerController() || !GetPawn() || IsPaused() ||
        UGameplayStatics::GetCurrentLevelName(this) != TEXT("GameMap")) return;

    auto* Menu = CreateWidget<UOutpostPauseMenu>(this, UOutpostPauseMenu::StaticClass());
    if (!Menu || !SetPause(true)) return;

    if (auto* OutpostPawn = GetPawn<AOutpostPlayerCharacter>())
    {
        OutpostPawn->StopNativeWeaponFire();
        OutpostPawn->HideNativeHelpPopup();
    }
    bCursorBeforePause = bShowMouseCursor;
    PauseMenu = Menu;
    Menu->AddToViewport(100);
    FInputModeUIOnly Mode;
    Mode.SetWidgetToFocus(Menu->TakeWidget());
    Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    SetInputMode(Mode);
    bShowMouseCursor = true;
    FlushPressedKeys();
}

void AOutpostPlayerController::ResumeFromPauseMenu()
{
    if (!PauseMenu || !SetPause(false)) return;

    PauseMenu->RemoveFromParent();
    PauseMenu = nullptr;
    if (UsesNativeTouchControls())
    {
        FInputModeGameAndUI Mode;
        Mode.SetHideCursorDuringCapture(false);
        SetInputMode(Mode);
    }
    else
        SetInputMode(FInputModeGameOnly());
    bShowMouseCursor = bCursorBeforePause;
    FlushPressedKeys();
}

void AOutpostPlayerController::ReturnToMainMenu()
{
    if (PauseMenu)
        UGameplayStatics::OpenLevel(this, TEXT("StartMap"));
}

TSharedRef<SWidget> UOutpostPauseMenu::RebuildWidget()
{
    if (!WidgetTree->RootWidget)
    {
        SetIsFocusable(true);
        auto* Backdrop = WidgetTree->ConstructWidget<UBorder>();
        Backdrop->SetBrushColor(FLinearColor(0.01f, 0.02f, 0.03f, 0.78f));
        Backdrop->SetHorizontalAlignment(HAlign_Center);
        Backdrop->SetVerticalAlignment(VAlign_Center);
        WidgetTree->RootWidget = Backdrop;

        auto* Panel = WidgetTree->ConstructWidget<UVerticalBox>();
        Backdrop->SetContent(Panel);
        auto* Title = WidgetTree->ConstructWidget<UTextBlock>();
        Title->SetText(LOCTEXT("Title", "Game Paused"));
        Title->SetJustification(ETextJustify::Center);
        FSlateFontInfo TitleFont = Title->GetFont();
        TitleFont.Size = 30;
        Title->SetFont(TitleFont);
        Panel->AddChildToVerticalBox(Title)->SetPadding(FMargin(42.0f, 0.0f, 42.0f, 16.0f));

        auto AddButton = [this, Panel](FName Name, const FText& Label)
        {
            auto* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
            auto* Text = WidgetTree->ConstructWidget<UTextBlock>();
            Text->SetText(Label);
            Button->AddChild(Text);
            Panel->AddChildToVerticalBox(Button)->SetPadding(FMargin(0.0f, 4.0f));
            return Button;
        };
        AddButton(TEXT("ResumeButton"), LOCTEXT("Resume", "Resume"))->OnClicked.AddDynamic(this, &UOutpostPauseMenu::Resume);
        AddButton(TEXT("MainMenuButton"), LOCTEXT("MainMenu", "Main Menu"))->OnClicked.AddDynamic(this, &UOutpostPauseMenu::MainMenu);
    }
    return Super::RebuildWidget();
}

FReply UOutpostPauseMenu::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& KeyEvent)
{
    if (KeyEvent.GetKey() == EKeys::Escape)
    {
        if (!KeyEvent.IsRepeat()) Resume();
        return FReply::Handled();
    }
    return Super::NativeOnPreviewKeyDown(Geometry, KeyEvent);
}

void UOutpostPauseMenu::Resume()
{
    if (auto* Controller = GetOwningPlayer<AOutpostPlayerController>()) Controller->ResumeFromPauseMenu();
}

void UOutpostPauseMenu::MainMenu()
{
    if (auto* Controller = GetOwningPlayer<AOutpostPlayerController>()) Controller->ReturnToMainMenu();
}

#undef LOCTEXT_NAMESPACE
