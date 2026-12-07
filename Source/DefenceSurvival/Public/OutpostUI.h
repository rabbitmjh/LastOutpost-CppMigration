#pragma once

#include "Blueprint/UserWidget.h"
#include "Engine/LevelScriptActor.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"
#include "OutpostUI.generated.h"

class UInputMappingContext;
class UMaterialParameterCollection;
class UTextBlock;
class UTexture2D;
class UOutpostPauseMenu;

UCLASS()
class DEFENCESURVIVAL_API AOutpostPlayerController : public APlayerController
{
    GENERATED_BODY()

public:
    AOutpostPlayerController();

    UPROPERTY(EditDefaultsOnly, Category = "Outpost UI")
    TObjectPtr<UInputMappingContext> GameplayMapping;

    UPROPERTY(EditDefaultsOnly, Category = "Outpost UI")
    TObjectPtr<UInputMappingContext> MouseLookMapping;

    UFUNCTION(BlueprintCallable, Category = "Outpost UI")
    void InitializeNativeGameplayUI();

    UFUNCTION(BlueprintPure, Category = "Outpost UI")
    bool UsesNativeTouchControls() const;

protected:
    virtual void BeginPlay() override;
    virtual void SetupInputComponent() override;

private:
    friend class UOutpostPauseMenu;
    void OpenPauseMenu();
    void ResumeFromPauseMenu();
    void ReturnToMainMenu();

    UPROPERTY(Transient)
    TObjectPtr<UOutpostPauseMenu> PauseMenu;
    bool bCursorBeforePause = false;
    bool bGameplayUIInitialized = false;
};

UCLASS()
class DEFENCESURVIVAL_API UOutpostPauseMenu : public UUserWidget
{
    GENERATED_BODY()

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& KeyEvent) override;

private:
    UFUNCTION()
    void Resume();

    UFUNCTION()
    void MainMenu();
};

UCLASS()
class DEFENCESURVIVAL_API AOutpostLevelScript : public ALevelScriptActor
{
    GENERATED_BODY()

public:
    AOutpostLevelScript();

    UFUNCTION(BlueprintCallable, Category = "Outpost UI")
    void ShowNativeMenu(TSubclassOf<UUserWidget> MenuClass);

    UFUNCTION(BlueprintCallable, Category = "Outpost UI")
    void InitializeNativeArena(UMaterialParameterCollection* Collection);

protected:
    virtual void BeginPlay() override;

private:
    UPROPERTY()
    TMap<FName, TSubclassOf<UUserWidget>> MenuClasses;
    UPROPERTY()
    TObjectPtr<UMaterialParameterCollection> ArenaCollection;
    bool bMenuShown = false;
};

UCLASS()
class DEFENCESURVIVAL_API UOutpostMenu : public UUserWidget
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Outpost UI")
    void InitializeNativeHelp();

    UFUNCTION(BlueprintCallable, Category = "Outpost UI")
    void ShowNativeHelp();

    UFUNCTION(BlueprintCallable, Category = "Outpost UI")
    void HideNativeHelp();

    UFUNCTION(BlueprintCallable, Category = "Outpost UI")
    void OpenNativeGame();

    UFUNCTION(BlueprintCallable, Category = "Outpost UI")
    void OpenNativeStart();

    UFUNCTION(BlueprintCallable, Category = "Outpost UI")
    void ExitNativeGame();

    UFUNCTION(BlueprintCallable, Category = "Outpost UI")
    void ShowNativeScore();

    UFUNCTION(BlueprintCallable, Category = "Outpost UI")
    void SetNativeScoreLine(const FString& Name, const FString& Suffix, int32 Score, int32 Count, int32 ScoreValue, UTextBlock* Label);

protected:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
};

UCLASS()
class DEFENCESURVIVAL_API UOutpostHealthBar : public UUserWidget
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Outpost UI")
    void InitializeNativeHealth();

    UFUNCTION(BlueprintCallable, Category = "Outpost UI")
    void UpdateNativeHealth(double InCurrentHP);

    UFUNCTION(BlueprintCallable, Category = "Outpost UI")
    void SetNativeHealthOwner(AActor* InParent);

protected:
    virtual void NativeConstruct() override;
};

UCLASS()
class DEFENCESURVIVAL_API UOutpostHUD : public UUserWidget
{
    GENERATED_BODY()

public:
    UPROPERTY(EditDefaultsOnly, Category = "Outpost UI")
    TArray<TObjectPtr<UTexture2D>> WeaponIcons;

    UFUNCTION(BlueprintCallable, Category = "Outpost UI")
    void InitializeNativeHUD();

    UFUNCTION(BlueprintCallable, Category = "Outpost UI")
    void RefreshNativeHUD(float DeltaSeconds);

    UFUNCTION(BlueprintCallable, Category = "Outpost UI")
    void ShowNativeWave();

    UFUNCTION(BlueprintCallable, Category = "Outpost UI")
    void UpdateNativeAmmoText();

    UFUNCTION(BlueprintCallable, Category = "Outpost UI")
    void UpdateNativeWeaponIcon();

    UFUNCTION(BlueprintCallable, Category = "Outpost UI")
    void UpdateNativeAirStrikeText();

    UFUNCTION(BlueprintCallable, Category = "Outpost UI")
    void UpdateNativeWaveNumber();

    UFUNCTION(BlueprintCallable, Category = "Outpost UI")
    void UpdateNativeMonsterCount();

    UFUNCTION(BlueprintCallable, Category = "Outpost UI")
    void UpdateNativeHPText();

    UFUNCTION(BlueprintCallable, Category = "Outpost UI")
    void UpdateNativePopupColor(double InTime);

protected:
    virtual void NativeConstruct() override;
    virtual void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;
    virtual void NativeDestruct() override;

private:
    void HideNativeWave();
    FTimerHandle WaveBannerTimer;
    double PopupTime = 0;
    int64 LastWeaponIcon = INDEX_NONE;
};
