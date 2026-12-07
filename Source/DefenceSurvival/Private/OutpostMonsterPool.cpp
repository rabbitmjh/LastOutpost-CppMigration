#include "OutpostMonsterPool.h"

#include "Engine/World.h"
#include "OutpostMonster.h"

void AOutpostMonsterPool::BeginPlay()
{
    Super::BeginPlay();

    for (const FOutpostMonsterCount& Entry : PoolEntries)
    {
        if (!Entry.MonsterClass || !Entry.MonsterClass->IsChildOf(AOutpostMonster::StaticClass())) continue;
        for (int32 Index = 0; Index < Entry.Count; ++Index)
        {
            auto* Monster = GetWorld()->SpawnActor<AOutpostMonster>(Entry.MonsterClass, GetActorTransform());
            if (!IsValid(Monster))
            {
                UE_LOG(LogTemp, Warning, TEXT("%s could not spawn %s for its monster pool."), *GetName(), *GetNameSafe(Entry.MonsterClass));
                continue;
            }
            Monster->DisableNativeMonster();
            Monsters.Add(Monster);
        }
    }
}

AOutpostMonster* AOutpostMonsterPool::AcquireMonster(TSubclassOf<AActor> MonsterClass, const FVector& Location, FRotator Rotation)
{
    for (AOutpostMonster* Monster : Monsters)
    {
        if (!IsValid(Monster) || Monster->GetClass() != MonsterClass || !Monster->IsHidden()) continue;

        Monster->EnableNativeMonster(Location, Rotation);
        return Monster;
    }
    return nullptr;
}
