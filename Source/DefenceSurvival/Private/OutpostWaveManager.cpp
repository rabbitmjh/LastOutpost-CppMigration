#include "OutpostWaveManager.h"

#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "OutpostBlueprintInterop.h"

namespace
{
    constexpr float HudReadyDelay = 0.1f;
    constexpr float SpawnInterval = 0.25f;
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
        if (OutpostBlueprint::InvokeNoArgs(this, TEXT("SaveResult")))
        {
            UGameplayStatics::OpenLevel(this, TEXT("WinEndMap"));
        }
        else
        {
            UE_LOG(LogTemp, Error, TEXT("%s could not save the victory result."), *GetName());
        }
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
    OutpostBlueprint::InvokeNoArgs(WaveWidget, TEXT("SetWaveText"));

    if (NativeSpawnQueue.IsEmpty())
    {
        CheckWaveComplete();
        return;
    }
    GetWorldTimerManager().SetTimer(SpawnTimer, this, &AOutpostWaveManager::SpawnOneMonster, SpawnInterval, true);
}

bool AOutpostWaveManager::FindSpawnLocation(const AActor& Point, FVector& Location)
{
    // Retain the asset's navigation and overlap query until its Blueprint dependencies are migrated.
    UFunction* Function = FindFunction(TEXT("FindValidSpawnLocation"));
    const auto* Found = FindFProperty<FBoolProperty>(GetClass(), TEXT("bFoundLocation"));
    const auto* Position = FindFProperty<FStructProperty>(GetClass(), TEXT("ValidSpawnLocation "));
    if (!Function || !Found || !Position || Position->Struct != TBaseStructure<FVector>::Get()) return false;

    FStructOnScope Parameters(Function);
    if (!OutpostBlueprint::SetInput(Function, Parameters, TEXT("InOrigin"), Point.GetActorLocation())) return false;

    Found->SetPropertyValue_InContainer(this, false);
    ProcessEvent(Function, Parameters.GetStructMemory());
    if (!Found->GetPropertyValue_InContainer(this)) return false;

    Location = *Position->ContainerPtrToValuePtr<FVector>(this);
    return true;
}

void AOutpostWaveManager::SpawnOneMonster()
{
    if (!bWaveActive || !IsValid(NativePool) || !NativeSpawnQueue.IsValidIndex(NativeSpawnedCount)) return;

    const AActor* Point = NativeSpawnPoints[FMath::RandHelper(NativeSpawnPoints.Num())];
    FVector Location;
    if (!IsValid(Point) || !FindSpawnLocation(*Point, Location)) return;

    AActor* Monster = NativePool->AcquireMonster(NativeSpawnQueue[NativeSpawnedCount], Location);
    if (!IsValid(Monster)) return;

    const auto* Died = FindFProperty<FMulticastDelegateProperty>(Monster->GetClass(), TEXT("OnMonsterDied"));
    if (ensureMsgf(Died && Died->SignatureFunction->NumParms == 0, TEXT("Incompatible OnMonsterDied on %s"), *GetNameSafe(Monster)))
    {
        FScriptDelegate Callback;
        Callback.BindUFunction(this, GET_FUNCTION_NAME_CHECKED(AOutpostWaveManager, HandleMonsterDeath));
        Died->AddDelegate(Callback, Monster, Died->ContainerPtrToValuePtr<void>(Monster));
        ++ActiveMonsterCount;
    }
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
