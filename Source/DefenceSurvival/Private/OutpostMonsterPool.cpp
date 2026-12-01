#include "OutpostMonsterPool.h"

#include "Engine/World.h"
#include "OutpostBlueprintInterop.h"

void AOutpostMonsterPool::BeginPlay()
{
    Super::BeginPlay();

    for (const FOutpostMonsterCount& Entry : PoolEntries)
    {
        if (!Entry.MonsterClass) continue;
        for (int32 Index = 0; Index < Entry.Count; ++Index)
        {
            AActor* Monster = GetWorld()->SpawnActor<AActor>(Entry.MonsterClass, GetActorTransform());
            if (!IsValid(Monster))
            {
                UE_LOG(LogTemp, Warning, TEXT("%s could not spawn %s for its monster pool."), *GetName(), *GetNameSafe(Entry.MonsterClass));
                continue;
            }
            if (!OutpostBlueprint::InvokeNoArgs(Monster, TEXT("DisableMonster")))
            {
                UE_LOG(LogTemp, Error, TEXT("%s has no compatible DisableMonster Blueprint function."), *GetNameSafe(Monster));
                Monster->Destroy();
                continue;
            }
            Monsters.Add(Monster);
        }
    }
}

AActor* AOutpostMonsterPool::AcquireMonster(TSubclassOf<AActor> MonsterClass, const FVector& Location)
{
    for (AActor* Monster : Monsters)
    {
        if (!IsValid(Monster) || Monster->GetClass() != MonsterClass || !Monster->IsHidden()) continue;

        UFunction* Enable = Monster->FindFunction(TEXT("EnableMonster"));
        if (!Enable || Enable->NumParms != 2)
        {
            UE_LOG(LogTemp, Error, TEXT("%s has no compatible EnableMonster Blueprint function."), *GetNameSafe(Monster));
            return nullptr;
        }
        FStructOnScope Parameters(Enable);
        if (!OutpostBlueprint::SetInput(Enable, Parameters, TEXT("SpawnLocation"), Location) ||
            !OutpostBlueprint::SetInput(Enable, Parameters, TEXT("SpawnRotation"), FRotator::ZeroRotator))
        {
            UE_LOG(LogTemp, Error, TEXT("%s has incompatible EnableMonster parameters."), *GetNameSafe(Monster));
            return nullptr;
        }

        Monster->ProcessEvent(Enable, Parameters.GetStructMemory());
        return Monster;
    }
    return nullptr;
}
