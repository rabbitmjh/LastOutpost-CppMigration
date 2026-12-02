#include "OutpostWaveManager.h"

#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "OutpostBlueprintInterop.h"
#include "OutpostMonster.h"
#include "OutpostUI.h"
#include "NavigationSystem.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Engine/GameInstance.h"

namespace
{
    constexpr float HudReadyDelay = 0.1f;
    constexpr float SpawnInterval = 0.25f;
    constexpr float SpawnSearchRadius = 800.0f;
}

void AOutpostWaveManager::BeginPlay()
{
    Super::BeginPlay();
    const auto* Play = FindFProperty<FBoolProperty>(GetClass(), TEXT("bPlayWave"));
    if (const auto* Cooldown = FindFProperty<FDoubleProperty>(GetClass(), TEXT("WaveCoolTime")))
    {
        WaveCooldown = Cooldown->GetPropertyValue_InContainer(this);
    }
    if (!Play || Play->GetPropertyValue_InContainer(this))
    {
        GetWorldTimerManager().SetTimer(WaveTimer, this, &AOutpostWaveManager::StartFirstWave, HudReadyDelay);
    }
}

void AOutpostWaveManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    GetWorldTimerManager().ClearTimer(WaveTimer);
    GetWorldTimerManager().ClearTimer(SpawnTimer);
    Super::EndPlay(EndPlayReason);
}

void AOutpostWaveManager::StartFirstWave()
{
    NativePool = Cast<AOutpostMonsterPool>(UGameplayStatics::GetActorOfClass(this, AOutpostMonsterPool::StaticClass()));
    TArray<AActor*> Points;
    if (SpawnPointClass)
    {
        UGameplayStatics::GetAllActorsOfClass(this, SpawnPointClass, Points);
        NativeSpawnPoints.Append(Points);
    }
    if (!IsValid(NativePool) || NativeSpawnPoints.IsEmpty() || Waves.IsEmpty())
    {
        UE_LOG(LogTemp, Error, TEXT("%s needs a pool, spawn points, and wave definitions."), *GetName());
        return;
    }

    // The existing Blueprint player controller creates and owns the HUD.
    if (APlayerController* Controller = UGameplayStatics::GetPlayerController(this, 0))
    {
        if (const auto* Property = FindFProperty<FObjectPropertyBase>(Controller->GetClass(), TEXT("WBP UI")))
        {
            WaveWidget = Property->GetObjectPropertyValue_InContainer(Controller);
        }
    }
    WaveNumber = 1;
    StartWave();
}

void AOutpostWaveManager::StartWave()
{
    if (WaveNumber > Waves.Num())
    {
        SaveNativeWaveResult();
        UGameplayStatics::OpenLevel(this, TEXT("WinEndMap"));
        return;
    }

    NativeSpawnQueue.Reset();
    for (const FOutpostMonsterCount& Entry : Waves[WaveNumber - 1].Monsters)
    {
        for (int32 Index = 0; Entry.MonsterClass && Index < Entry.Count; ++Index)
        {
            NativeSpawnQueue.Add(Entry.MonsterClass);
        }
    }
    NativeSpawnedCount = 0;
    ActiveMonsterCount = 0;
    bWaveActive = true;
    OutpostBlueprint::Write<FDoubleProperty>(WaveWidget, TEXT("WaveTextDelayTime"), WaveCooldown);
    OutpostBlueprint::Write<FIntProperty>(WaveWidget, TEXT("CurrentAlive"), NativeSpawnQueue.Num());
    OutpostBlueprint::Write<FIntProperty>(WaveWidget, TEXT("CurrentWave"), WaveNumber);
    if (auto* HUD = Cast<UOutpostHUD>(WaveWidget)) HUD->ShowNativeWave();

    if (NativeSpawnQueue.IsEmpty())
    {
        CheckWaveComplete();
        return;
    }
    GetWorldTimerManager().SetTimer(SpawnTimer, this, &AOutpostWaveManager::SpawnOneMonster, SpawnInterval, true);
}

bool AOutpostWaveManager::FindNativeSpawnLocation(const FVector& Origin, FVector& Location)
{
    const TArray<TEnumAsByte<EObjectTypeQuery>> ObjectTypes{ObjectTypeQuery3};
    TArray<AActor*> Blocking;
    for (int32 Attempt = 0; Attempt < 10; ++Attempt)
    {
        // When navigation cannot move the point, the original graph still tests the spawn origin.
        Location = Origin;
        UNavigationSystemV1::K2_GetRandomReachablePointInRadius(this, Origin, Location, SpawnSearchRadius);
        if (!UKismetSystemLibrary::CapsuleOverlapActors(this, Location, SpawnSearchRadius / 10.f, 120.f, ObjectTypes, nullptr, {}, Blocking))
            return true;
    }
    return false;
}

void AOutpostWaveManager::UpdateNativeSpawnLocation(FVector InOrigin)
{
    FVector Location;
    const bool bFound = FindNativeSpawnLocation(InOrigin, Location);
    OutpostBlueprint::Write<FBoolProperty>(this, TEXT("bFoundLocation"), bFound);
    if (bFound) OutpostBlueprint::WriteStructure(this, TEXT("ValidSpawnLocation "), Location);
}

void AOutpostWaveManager::SaveNativeWaveResult()
{
    using namespace OutpostBlueprint;
    auto* Player = UGameplayStatics::GetPlayerCharacter(this, 0);
    auto* Instance = GetGameInstance();
    auto* Rifle = Object<AActor>(Player, TEXT("Rifle"));
    auto* Pistol = Object<AActor>(Player, TEXT("Pistol"));
    auto* Shotgun = Object<AActor>(Player, TEXT("Shotgun"));
    if (!IsValid(Rifle) || !IsValid(Pistol) || !IsValid(Shotgun) || !Instance) return;

    const auto Ammo = [](const AActor* Gun)
    {
        return Read<FIntProperty>(Gun, TEXT("CurrentClip"), 0) + Read<FIntProperty>(Gun, TEXT("MaxClip"), 0);
    };
    Write<FIntProperty>(Instance, TEXT("ResultAssaultAmmo"), Ammo(Rifle));
    Write<FIntProperty>(Instance, TEXT("ResultPistolAmmo"), Ammo(Pistol));
    Write<FIntProperty>(Instance, TEXT("ResultShotgunAmmo"), Ammo(Shotgun));
    Write<FIntProperty>(Instance, TEXT("ResultGrenadeCount"), Read<FIntProperty>(Player, TEXT("GrenadeCount"), 0));
    Write<FIntProperty>(Instance, TEXT("ResultAirStrikeCount"), Read<FIntProperty>(Player, TEXT("AirStrikeCount"), 0));
}

void AOutpostWaveManager::SpawnOneMonster()
{
    if (!bWaveActive || !IsValid(NativePool) || !NativeSpawnQueue.IsValidIndex(NativeSpawnedCount)) return;

    const AActor* Point = NativeSpawnPoints[FMath::RandHelper(NativeSpawnPoints.Num())];
    FVector Location;
    if (!IsValid(Point) || !FindNativeSpawnLocation(Point->GetActorLocation(), Location)) return;

    auto* Monster = NativePool->AcquireMonster(NativeSpawnQueue[NativeSpawnedCount], Location);
    if (!IsValid(Monster)) return;

    Monster->NativeDied.AddUniqueDynamic(this, &AOutpostWaveManager::HandleMonsterDeath);
    ++ActiveMonsterCount;
    if (++NativeSpawnedCount == NativeSpawnQueue.Num())
    {
        GetWorldTimerManager().ClearTimer(SpawnTimer);
        CheckWaveComplete();
    }
}

void AOutpostWaveManager::HandleMonsterDeath()
{
    if (!bWaveActive || ActiveMonsterCount == 0) return;

    --ActiveMonsterCount;
    OutpostBlueprint::Write<FIntProperty>(WaveWidget, TEXT("CurrentAlive"), ActiveMonsterCount);
    CheckWaveComplete();
}

void AOutpostWaveManager::CheckWaveComplete()
{
    if (!bWaveActive || NativeSpawnedCount < NativeSpawnQueue.Num() || ActiveMonsterCount > 0) return;

    bWaveActive = false;
    ++WaveNumber;
    if (WaveCooldown > 0.0)
    {
        GetWorldTimerManager().SetTimer(WaveTimer, this, &AOutpostWaveManager::StartWave, static_cast<float>(WaveCooldown));
    }
    else
    {
        WaveTimer = GetWorldTimerManager().SetTimerForNextTick(this, &AOutpostWaveManager::StartWave);
    }
}
