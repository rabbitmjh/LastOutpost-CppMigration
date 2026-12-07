#include "Modules/ModuleManager.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camera/CameraComponent.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "Engine/LocalPlayer.h"
#include "EngineUtils.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "Input/Events.h"
#include "InputKeyEventArgs.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "OutpostBlueprintInterop.h"
#include "OutpostMonster.h"
#include "OutpostPlayerCharacter.h"
#include "OutpostSupportActors.h"
#include "OutpostWaveManager.h"
#include "Widgets/SWidget.h"

class FOutpostFlowProbeModule : public FDefaultGameModuleImpl
{
public:
    virtual void StartupModule() override
    {
        if (FParse::Value(FCommandLine::Get(), TEXT("OutpostFlowReport="), Report))
        {
            StartTime = FPlatformTime::Seconds();
            bVerifyMouse = FParse::Param(FCommandLine::Get(), TEXT("OutpostVerifyMouse"));
            bVerifyAim = FParse::Param(FCommandLine::Get(), TEXT("OutpostVerifyAim"));
            bVerifyGrenade = FParse::Param(FCommandLine::Get(), TEXT("OutpostVerifyGrenade"));
            bVerifyPause = FParse::Param(FCommandLine::Get(), TEXT("OutpostVerifyPause"));
            auto& TickDelegate = bVerifyPause ? FWorldDelegates::OnWorldTickStart : FWorldDelegates::OnWorldPostActorTick;
            TickHook = TickDelegate.AddRaw(this, &FOutpostFlowProbeModule::Tick);
        }
    }

    virtual void ShutdownModule() override
    {
        if (TickHook.IsValid())
        {
            auto& TickDelegate = bVerifyPause ? FWorldDelegates::OnWorldTickStart : FWorldDelegates::OnWorldPostActorTick;
            TickDelegate.Remove(TickHook);
        }
    }

private:
    enum class EStep { FirstMenu, Waves, Victory, SecondMenu, InflictDefeat, Defeat, RestartMenu, Restart, Done };
    EStep Step = EStep::FirstMenu;
    FString Report;
    FDelegateHandle TickHook;
    double StartTime = 0;
    TSet<TWeakObjectPtr<AOutpostMonster>> Active;
    TArray<int32> SpawnCounts = {0, 0, 0, 0, 0};
    bool bVerifyMouse = false;
    bool bMousePassed = false;
    bool bMouseSent = false;
    FRotator InitialLook;
    double MouseCheckStarted = 0;
    double MouseSentAt = 0;
    bool bVerifyAim = false;
    bool bAimPassed = false;
    bool bFirstPersonRequested = false;
    float AimRequestedAt = 0.0f;
    enum class EGrenadeStep { Select, Aim, Release, Flight };
    EGrenadeStep GrenadeStep = EGrenadeStep::Select;
    bool bVerifyGrenade = false;
    int32 GrenadeStock = 0;
    float GrenadeBorn = 0;
    double GrenadeStartZ = 0;
    double GrenadeRise = 0;
    double GrenadeFirstVZ = 0;
    bool bGrenadeDescended = false;
    TWeakObjectPtr<AOutpostGrenade> TestGrenade;
    bool bVerifyPause = false;
    enum class EPauseStep { Start, Open, Freeze, EscapeResume, ResumeButton, MainMenuButton, Arrived };
    EPauseStep PauseStep = EPauseStep::Start;
    double PausedAt = 0;
    double PausedWorldTime = 0;

    void Record(const FString& Line)
    {
        FFileHelper::SaveStringToFile(Line + LINE_TERMINATOR, *Report, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,
            &IFileManager::Get(), FILEWRITE_Append);
    }

    void Finish(bool bPassed)
    {
        Step = EStep::Done;
        Record(bPassed ? TEXT("PASS") : TEXT("FAIL"));
        FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1);
    }

    static UUserWidget* FindWidget(UWorld& World, const TCHAR* ClassName)
    {
        TArray<UUserWidget*> Widgets;
        UWidgetBlueprintLibrary::GetAllWidgetsOfClass(&World, Widgets, UUserWidget::StaticClass(), true);
        for (auto* Widget : Widgets)
            if (Widget->GetClass()->GetFName() == ClassName) return Widget;
        return nullptr;
    }

    bool Click(UWorld& World, const TCHAR* ClassName, FName Button, EStep Next)
    {
        auto* Widget = FindWidget(World, ClassName);
        auto* Handler = OutpostBlueprint::Object<UButton>(Widget, Button);
        if (!Handler) return false;
        Step = Next;
        Handler->OnClicked.Broadcast();
        return true;
    }

    bool VerifyMouse(APlayerController& PC)
    {
        const double Now = FPlatformTime::Seconds();
        if (MouseCheckStarted == 0) MouseCheckStarted = Now;
        auto* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC.GetLocalPlayer());
        static const auto* Context = LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/Inputs/IMC_MouseLook.IMC_MouseLook"));
        static const auto* Action = LoadObject<UInputAction>(nullptr, TEXT("/Game/Inputs/Actions/IA_MouseLook.IA_MouseLook"));
        const bool bContextActive = Subsystem && Context && Subsystem->HasMappingContext(Context);
        const bool bMapped = Subsystem && Action && Subsystem->QueryKeysMappedToAction(Action).Contains(EKeys::Mouse2D);
        if (!bContextActive || !bMapped)
        {
            // Enhanced Input rebuilds the control mappings after map travel on a later frame.
            if (Now - MouseCheckStarted < 2.0) return false;
            Record(FString::Printf(TEXT("Mouse mapping missing: subsystem=%d context=%d action=%d active=%d Mouse2D=%d"),
                Subsystem != nullptr, Context != nullptr, Action != nullptr, bContextActive, bMapped));
            Finish(false);
            return false;
        }
        if (!bMouseSent)
        {
            InitialLook = PC.GetControlRotation();
            MouseSentAt = Now;
            bMouseSent = true;
            PC.InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::MouseX, IE_Axis, 16.0f, 1));
            PC.InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::MouseY, IE_Axis, 12.0f, 1));
            return false;
        }
        const FRotator Delta = (PC.GetControlRotation() - InitialLook).GetNormalized();
        if (FMath::Abs(Delta.Yaw) > 0.1 && FMath::Abs(Delta.Pitch) > 0.1)
        {
            Record(FString::Printf(TEXT("Cooked Mouse2D mapping: simulated mouse axes changed yaw %.2f and pitch %.2f"),
                Delta.Yaw, Delta.Pitch));
            bMousePassed = true;
            return true;
        }
        if (Now - MouseSentAt > 2.0)
        {
            Record(TEXT("Active Mouse2D mapping did not rotate the controller"));
            Finish(false);
        }
        return false;
    }

    bool VerifyAim(APlayerController& PC, APawn& Player)
    {
        using namespace OutpostBlueprint;
        auto* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC.GetLocalPlayer());
        auto* Camera = Object<UCameraComponent>(&Player, TEXT("FPS_Camera"));
        const auto* Scope = Object<UCameraComponent>(Object<AActor>(&Player, TEXT("ActiveWeapon")), TEXT("ScopeCamera"));
        const float Now = Player.GetWorld()->GetTimeSeconds();
        if (!Input || !Camera || !Scope || Now < 2.0f ||
            Flag(&Player, TEXT("IsSelectingWeapon")) || Flag(&Player, TEXT("isHolstering?"))) return false;
        if (!bFirstPersonRequested)
        {
            static const auto* Switch = LoadObject<UInputAction>(nullptr,
                TEXT("/Game/Inputs/Actions/IA_SwitchCamera.IA_SwitchCamera"));
            if (!Switch) { Finish(false); return false; }
            Input->InjectInputForAction(Switch, FInputActionValue(true), {}, {});
            bFirstPersonRequested = true;
            return false;
        }
        if (Object<UCameraComponent>(&Player, TEXT("CameraActive")) != Camera) return false;
        if (AimRequestedAt == 0.0f)
        {
            static const auto* Aim = LoadObject<UInputAction>(nullptr, TEXT("/Game/Inputs/Actions/IA_Aiming.IA_Aiming"));
            if (!Aim) { Finish(false); return false; }
            Input->InjectInputForAction(Aim, FInputActionValue(true), {}, {});
            AimRequestedAt = Now;
            return false;
        }
        if (Now - AimRequestedAt < 0.75f) return false;

        FVector Origin;
        FRotator ViewRotation;
        PC.GetPlayerViewPoint(Origin, ViewRotation);
        const double Alignment = FVector::DotProduct(ViewRotation.Vector(), Scope->GetForwardVector());
        const double Error = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Alignment, -1.0, 1.0)));
        const bool bAiming = Flag(&Player, TEXT("isAiming"));
        Record(FString::Printf(TEXT("Cooked rifle ADS: aiming=%d, view-to-scope error %.3f degrees"), bAiming, Error));
        bAimPassed = bAiming && Camera->bUsePawnControlRotation && Error < 0.5;
        if (!bAimPassed) Finish(false);
        return bAimPassed;
    }

    void VerifyGrenade(UWorld& World, APlayerController& PC)
    {
        auto* Player = Cast<AOutpostPlayerCharacter>(PC.GetPawn());
        auto* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC.GetLocalPlayer());
        if (!Player || !Input || World.GetTimeSeconds() < 2.0f) return;
        using namespace OutpostBlueprint;
        if (GrenadeStep == EGrenadeStep::Select)
        {
            static const auto* Select = LoadObject<UInputAction>(nullptr, TEXT("/Game/Inputs/Actions/IA_SelectGrenade.IA_SelectGrenade"));
            if (!Select) { Finish(false); return; }
            Player->SetCanBeDamaged(false);
            Player->GetCharacterMovement()->DisableMovement();
            Player->AddActorWorldOffset(FVector(0, 0, 350));
            PC.SetControlRotation(FRotator(0, PC.GetControlRotation().Yaw, 0));
            GrenadeStock = Read<FIntProperty>(Player, TEXT("GrenadeCount"), 0);
            Input->InjectInputForAction(Select, FInputActionValue(true), {}, {});
            GrenadeStep = EGrenadeStep::Aim;
        }
        else if (GrenadeStep == EGrenadeStep::Aim)
        {
            const auto* Velocity = Structure<FVector>(Player, TEXT("PredictedGrenadeVelocity"));
            if (!Flag(Player, TEXT("bGrenadeAiming")) || !Velocity || Velocity->Z < 200) return;
            static const auto* Shoot = LoadObject<UInputAction>(nullptr, TEXT("/Game/Inputs/Actions/IA_ShootBullet.IA_ShootBullet"));
            if (!Shoot) { Finish(false); return; }
            Input->InjectInputForAction(Shoot, FInputActionValue(true), {}, {});
            GrenadeStep = EGrenadeStep::Release;
        }
        else if (GrenadeStep == EGrenadeStep::Release)
        {
            for (TActorIterator<AOutpostGrenade> It(&World); It; ++It)
            {
                auto* Movement = It->FindComponentByClass<UProjectileMovementComponent>();
                if (!Movement) { Finish(false); return; }
                TestGrenade = *It;
                GrenadeStartZ = It->GetActorLocation().Z;
                GrenadeBorn = World.GetTimeSeconds();
                GrenadeFirstVZ = Movement->Velocity.Z;
                GrenadeStep = EGrenadeStep::Flight;
                break;
            }
        }
        else if (auto* Grenade = TestGrenade.Get())
        {
            auto* Movement = Grenade->FindComponentByClass<UProjectileMovementComponent>();
            GrenadeRise = FMath::Max(GrenadeRise, Grenade->GetActorLocation().Z - GrenadeStartZ);
            bGrenadeDescended |= Movement && Movement->Velocity.Z < -50.0;
        }
        else
        {
            const float FlightTime = World.GetTimeSeconds() - GrenadeBorn;
            const int32 StockUsed = GrenadeStock - Read<FIntProperty>(Player, TEXT("GrenadeCount"), 0);
            Record(FString::Printf(TEXT("Cooked grenade: initial Z %.1f, rise %.1f cm, descended=%d, fuse %.2f s, stock used=%d"),
                GrenadeFirstVZ, GrenadeRise, bGrenadeDescended, FlightTime, StockUsed));
            Finish(GrenadeFirstVZ > 200 && GrenadeRise > 30 && bGrenadeDescended &&
                FlightTime > 2.3f && FlightTime < 2.7f && StockUsed == 1);
        }
    }

    static void PressEscape(APlayerController& PC)
    {
        PC.InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::Escape, IE_Pressed, 1.0f, 1));
        PC.InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::Escape, IE_Released, 0.0f, 1));
    }

    void VerifyPause(UWorld& World, APlayerController& PC, FName Map)
    {
        if (Map == TEXT("StartMap"))
        {
            if (!PC.bShowMouseCursor || !FindWidget(World, TEXT("WBP_StartMap_C"))) return;
            if (PauseStep == EPauseStep::Start && Click(World, TEXT("WBP_StartMap_C"), TEXT("StartButton"), EStep::Waves))
                PauseStep = EPauseStep::Open;
            if (PauseStep == EPauseStep::Arrived)
            {
                Record(TEXT("Main Menu button opened StartMap with a cursor and no pause menu"));
                Finish(!PC.IsPaused() && !FindWidget(World, TEXT("OutpostPauseMenu")));
            }
            return;
        }
        if (Map != TEXT("GameMap") || !PC.GetPawn()) return;
        auto* Menu = FindWidget(World, TEXT("OutpostPauseMenu"));
        switch (PauseStep)
        {
        case EPauseStep::Open:
            if (World.GetTimeSeconds() < 1.0f) return;
            PressEscape(PC);
            PauseStep = EPauseStep::Freeze;
            break;
        case EPauseStep::Freeze:
            if (!Menu || !PC.IsPaused() || !PC.bShowMouseCursor) return;
            if (PausedAt == 0)
            {
                PausedAt = FPlatformTime::Seconds();
                PausedWorldTime = World.GetTimeSeconds();
            }
            if (FPlatformTime::Seconds() - PausedAt < 0.3) return;
            if (World.GetTimeSeconds() != PausedWorldTime)
            {
                Record(TEXT("World time advanced during pause"));
                Finish(false);
                return;
            }
            Record(TEXT("Esc showed the pause menu, enabled the cursor and froze world time"));
            Menu->TakeWidget()->OnPreviewKeyDown(FGeometry(),
                FKeyEvent(EKeys::Escape, FModifierKeysState(), 0u, false, 0, 0));
            PauseStep = EPauseStep::EscapeResume;
            break;
        case EPauseStep::EscapeResume:
            if (Menu || PC.IsPaused() || PC.bShowMouseCursor || World.GetTimeSeconds() <= PausedWorldTime) return;
            Record(TEXT("Esc closed the menu and restored game input"));
            PressEscape(PC);
            PauseStep = EPauseStep::ResumeButton;
            break;
        case EPauseStep::ResumeButton:
            if (!Menu || !PC.IsPaused()) return;
            if (auto* Button = Cast<UButton>(Menu->GetWidgetFromName(TEXT("ResumeButton"))))
            {
                Button->OnClicked.Broadcast();
                if (PC.IsPaused() || PC.bShowMouseCursor)
                {
                    Finish(false);
                    return;
                }
                Record(TEXT("Resume button unpaused the game"));
                PressEscape(PC);
                PauseStep = EPauseStep::MainMenuButton;
            }
            break;
        case EPauseStep::MainMenuButton:
            if (!Menu || !PC.IsPaused()) return;
            if (auto* Button = Cast<UButton>(Menu->GetWidgetFromName(TEXT("MainMenuButton"))))
            {
                PauseStep = EPauseStep::Arrived;
                Button->OnClicked.Broadcast();
            }
            break;
        default:
            break;
        }
    }

    void Tick(UWorld* World, ELevelTick, float)
    {
        if (!World || !World->IsGameWorld() || Step == EStep::Done) return;
        if (FPlatformTime::Seconds() - StartTime > 105)
        {
            Record(FString::Printf(TEXT("Timeout step %d on %s"), static_cast<int32>(Step), *World->GetMapName()));
            Finish(false);
            return;
        }

        auto* PC = UGameplayStatics::GetPlayerController(World, 0);
        if (!PC) return;
        const FName Map(*World->GetMapName());
        if (bVerifyPause)
        {
            VerifyPause(*World, *PC, Map);
            return;
        }
        if (bVerifyGrenade)
        {
            if (Map == TEXT("StartMap") && Step == EStep::FirstMenu &&
                Click(*World, TEXT("WBP_StartMap_C"), TEXT("StartButton"), EStep::Waves))
                Record(TEXT("Grenade probe: StartMap StartButton -> GameMap"));
            else if (Map == TEXT("GameMap")) VerifyGrenade(*World, *PC);
            return;
        }
        if (Map == TEXT("StartMap"))
        {
            if (!PC->bShowMouseCursor) return;
            if (Step == EStep::FirstMenu && Click(*World, TEXT("WBP_StartMap_C"), TEXT("StartButton"), EStep::Waves))
                Record(TEXT("StartMap default, StartButton -> GameMap"));
            else if (Step == EStep::SecondMenu && Click(*World, TEXT("WBP_StartMap_C"), TEXT("StartButton"), EStep::InflictDefeat))
                Record(TEXT("StartMap after victory -> GameMap"));
            else if (Step == EStep::RestartMenu && Click(*World, TEXT("WBP_StartMap_C"), TEXT("StartButton"), EStep::Restart))
                Record(TEXT("StartMap after defeat -> GameMap"));
            return;
        }

        if (Map == TEXT("GameMap"))
        {
            APawn* Player = PC->GetPawn();
            auto* Manager = UGameplayStatics::GetActorOfClass(World, AOutpostWaveManager::StaticClass());
            auto* HUD = OutpostBlueprint::Object<UUserWidget>(PC, TEXT("WBP UI"));
            if (!Player || !Manager || !HUD || PC->bShowMouseCursor) return;
            const int32 Wave = OutpostBlueprint::Read<FIntProperty>(Manager, TEXT("WaveNumber"), 0);
            if (Step == EStep::Waves)
            {
                Player->SetCanBeDamaged(false);
                if (bVerifyMouse && !bMousePassed && !VerifyMouse(*PC)) return;
                if (bVerifyAim && !bAimPassed && !VerifyAim(*PC, *Player)) return;
                UGameplayStatics::SetGlobalTimeDilation(World, 5.0f);
                TSet<TWeakObjectPtr<AOutpostMonster>> Current;
                for (TActorIterator<AOutpostMonster> Monster(World); Monster; ++Monster)
                {
                    if (!Monster->GetActorEnableCollision()) continue;
                    Current.Add(*Monster);
                    if (!Active.Contains(*Monster) && SpawnCounts.IsValidIndex(Wave - 1))
                    {
                        ++SpawnCounts[Wave - 1];
                        UGameplayStatics::ApplyDamage(*Monster, 1000.0f, PC, Player, nullptr);
                    }
                }
                Active = MoveTemp(Current);
                return;
            }
            bool bHasMonster = false;
            for (TActorIterator<AOutpostMonster> Monster(World); Monster; ++Monster)
                if (Monster->GetActorEnableCollision()) { bHasMonster = true; break; }
            if (Wave != 1 || !bHasMonster) return;
            if (Step == EStep::InflictDefeat)
            {
                Step = EStep::Defeat;
                Record(TEXT("GameMap first wave -> lethal damage"));
                UGameplayStatics::ApplyDamage(Player, 1000.0f, nullptr, nullptr, nullptr);
            }
            else if (Step == EStep::Restart)
            {
                Record(TEXT("GameMap restarted, HUD present, wave 1 has an active monster"));
                Finish(true);
            }
            return;
        }

        if (Map == TEXT("WinEndMap") && Step == EStep::Waves && PC->bShowMouseCursor)
        {
            auto* Widget = FindWidget(*World, TEXT("WBP_WinEndMap_C"));
            auto* Label = OutpostBlueprint::Object<UTextBlock>(Widget, TEXT("ScoreSumText"));
            if (!Label) return;
            const auto Score = OutpostBlueprint::Read<FIntProperty>(Widget, TEXT("ScoreSum"), 0);
            Record(FString::Printf(TEXT("WinEndMap wave counts %d,%d,%d,%d,%d; score %d; label %s"),
                SpawnCounts[0], SpawnCounts[1], SpawnCounts[2], SpawnCounts[3], SpawnCounts[4], Score, *Label->GetText().ToString()));
            const TArray<int32> Expected = {8, 14, 22, 32, 45};
            if (SpawnCounts != Expected || Score != 4293 || Label->GetText().ToString() != TEXT("4293점"))
            {
                Finish(false);
                return;
            }
            Click(*World, TEXT("WBP_WinEndMap_C"), TEXT("StartMapButton"), EStep::SecondMenu);
        }
        else if (Map == TEXT("LostEndMap") && Step == EStep::Defeat && PC->bShowMouseCursor)
        {
            if (Click(*World, TEXT("WBP_LostEndMap_C"), TEXT("StartMapButton"), EStep::RestartMenu))
                Record(TEXT("LostEndMap StartMapButton -> StartMap"));
        }
    }
};

IMPLEMENT_PRIMARY_GAME_MODULE(FOutpostFlowProbeModule, DefenceSurvival, "DefenceSurvival");
