#include "OutpostScoreGraphCommandlet.h"

#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphPin.h"
#include "Engine/Blueprint.h"
#include "Engine/Level.h"
#include "Engine/LevelScriptBlueprint.h"
#include "Engine/World.h"
#include "K2Node_Event.h"
#include "K2Node_ComponentBoundEvent.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"

namespace
{
bool Disconnect(UBlueprint& Blueprint, TConstArrayView<FName> Events, bool bButtons = false)
{
    for (UEdGraph* Graph : Blueprint.UbergraphPages)
    {
        for (UEdGraphNode* Node : Graph->Nodes)
        {
            const auto* Event = Cast<UK2Node_Event>(Node);
            if (!Event || (!Events.Contains(Event->GetFunctionName()) &&
                !(bButtons && Event->IsA<UK2Node_ComponentBoundEvent>()))) continue;
            if (auto* Pin = Node->FindPin(TEXT("then"), EGPD_Output); Pin && !Pin->LinkedTo.IsEmpty())
            {
                UE_LOG(LogTemp, Display, TEXT("Disconnect %s.%s"), *Blueprint.GetName(),
                    *Event->GetFunctionName().ToString());
                Node->GetSchema()->BreakPinLinks(*Pin, true);
            }
        }
    }
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(&Blueprint);
    FKismetEditorUtilities::CompileBlueprint(&Blueprint);
    return Blueprint.Status != BS_Error;
}

bool Save(UBlueprint& Blueprint)
{
    UPackage* Package = Blueprint.GetOutermost();
    const FString Filename = FPackageName::LongPackageNameToFilename(
        Package->GetName(), FPackageName::GetAssetPackageExtension());
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    return UPackage::SavePackage(Package, &Blueprint, *Filename, Args);
}
}

int32 UOutpostScoreGraphCommandlet::Main(const FString& Params)
{
    if (Params.Contains(TEXT("BehaviorCallbacks")))
    {
        const TCHAR* Paths[] = {
            TEXT("/Game/Blueprints/Drone/BTService_FindTarget_Drone.BTService_FindTarget_Drone"),
            TEXT("/Game/Blueprints/Drone/BTT_AutoAttack.BTT_AutoAttack"),
            TEXT("/Game/Blueprints/Drone/BTT_FlyToTarget.BTT_FlyToTarget"),
            TEXT("/Game/Blueprints/Monsters/BTService_FindTarget_Monster.BTService_FindTarget_Monster"),
            TEXT("/Game/Blueprints/Monsters/BTTask_Attack.BTTask_Attack")};
        const FName Events[] = {TEXT("ReceiveTickAI"), TEXT("ReceiveExecuteAI")};
        TArray<UBlueprint*> Blueprints;
        for (const auto* Path : Paths)
        {
            auto* Blueprint = LoadObject<UBlueprint>(nullptr, Path);
            if (!Blueprint || !Disconnect(*Blueprint, Events)) return 16;
            Blueprints.Add(Blueprint);
        }
        if (Params.Contains(TEXT("ApplyMigration")))
            for (auto* Blueprint : Blueprints)
                if (!Save(*Blueprint)) return 17;
        return 0;
    }
    if (Params.Contains(TEXT("ActorFlow")))
    {
        const TCHAR* Paths[] = {
            TEXT("/Game/Blueprints/Drone/AIC_Drone.AIC_Drone"),
            TEXT("/Game/Blueprints/Drone/BP_Drone.BP_Drone"),
            TEXT("/Game/Blueprints/Monsters/AIC_Monster.AIC_Monster"),
            TEXT("/Game/Blueprints/Monsters/BP_MonsterBase.BP_MonsterBase"),
            TEXT("/Game/Blueprints/Monsters/Skeleton/BP_Skeleton.BP_Skeleton"),
            TEXT("/Game/Blueprints/Monsters/Lizard/Dragonide/BP_Dragonide.BP_Dragonide"),
            TEXT("/Game/Blueprints/Monsters/Lizard/Dragonide/BP_Dragonide_Weapon.BP_Dragonide_Weapon")};
        const FName Events[] = {TEXT("ReceiveBeginPlay"), TEXT("ReceiveAnyDamage"), TEXT("ReceivePossess"),
            TEXT("ReceiveTick"), TEXT("ReceiveActorBeginOverlap")};
        TArray<UBlueprint*> Blueprints;
        for (const auto* Path : Paths)
        {
            auto* Blueprint = LoadObject<UBlueprint>(nullptr, Path);
            if (!Blueprint || !Disconnect(*Blueprint, Events, Blueprint->GetFName() == TEXT("BP_Drone"))) return 14;
            Blueprints.Add(Blueprint);
        }
        if (Params.Contains(TEXT("ApplyMigration")))
            for (auto* Blueprint : Blueprints)
                if (!Save(*Blueprint)) return 15;
        return 0;
    }
    if (Params.Contains(TEXT("LevelFlow")))
    {
        const TCHAR* Names[] = {TEXT("GameMap"), TEXT("StartMap"), TEXT("WinEndMap"), TEXT("LostEndMap")};
        const FName Events[] = {TEXT("ReceiveBeginPlay")};
        TArray<UWorld*> Worlds;
        for (const auto* Name : Names)
        {
            auto* World = LoadObject<UWorld>(nullptr, *FString::Printf(TEXT("/Game/Maps/%s.%s"), Name, Name));
            auto* Script = World && World->PersistentLevel ? World->PersistentLevel->GetLevelScriptBlueprint(true) : nullptr;
            if (!Script || !Disconnect(*Script, Events)) return 10;
            Worlds.Add(World);
        }
        if (Params.Contains(TEXT("ApplyMigration")))
            for (auto* World : Worlds)
            {
                auto* Package = World->GetOutermost();
                const auto Filename = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetMapPackageExtension());
                FSavePackageArgs Args;
                Args.TopLevelFlags = RF_Public | RF_Standalone;
                if (!UPackage::SavePackage(Package, World, *Filename, Args)) return 11;
            }
        return 0;
    }
    if (Params.Contains(TEXT("LegacyWave")))
    {
        auto* Wave = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Blueprints/Wave/BP_WaveManager.BP_WaveManager"));
        const FName Events[] = {TEXT("StartWave"), TEXT("NextWave"), TEXT("SpawnOneMonster"), TEXT("OnMonsterDead")};
        if (!Wave || !Disconnect(*Wave, Events)) return 12;
        return !Params.Contains(TEXT("ApplyMigration")) || Save(*Wave) ? 0 : 13;
    }
    if (Params.Contains(TEXT("CombatAnimation")))
    {
        const TCHAR* Paths[] = {
            TEXT("/Game/Animation/Drone/ABP_Drone.ABP_Drone"),
            TEXT("/Game/Animation/Monsters/Lizard/Dragonide/ABP_Dragonide.ABP_Dragonide"),
            TEXT("/Game/Animation/Monsters/Skeleton/ABP_Skeleton.ABP_Skeleton"),
            TEXT("/Game/Animation/Player/ABP_PlayerCharacter.ABP_PlayerCharacter"),
            TEXT("/Game/Animation/Player/Unarmed/ABP_Unarmed_Player.ABP_Unarmed_Player")};
        const FName Events[] = {TEXT("BlueprintInitializeAnimation"), TEXT("BlueprintUpdateAnimation")};
        TArray<UBlueprint*> Blueprints;
        for (const auto* Path : Paths)
        {
            auto* Blueprint = LoadObject<UBlueprint>(nullptr, Path);
            if (!Blueprint || !Disconnect(*Blueprint, Events)) return 8;
            Blueprints.Add(Blueprint);
        }
        if (Params.Contains(TEXT("ApplyMigration")))
            for (auto* Blueprint : Blueprints)
                if (!Save(*Blueprint)) return 9;
        return 0;
    }
    if (Params.Contains(TEXT("WidgetFlow")))
    {
        const TCHAR* Paths[] = {
            TEXT("/Game/Blueprints/UI/WBP_UI.WBP_UI"),
            TEXT("/Game/Blueprints/UI/WBP_HPBar.WBP_HPBar"),
            TEXT("/Game/Blueprints/UI/StartMap/WBP_StartMap.WBP_StartMap"),
            TEXT("/Game/Blueprints/UI/StartMap/WBP_StartHowTo.WBP_StartHowTo"),
            TEXT("/Game/Blueprints/UI/WinEndMap/WBP_WinEndMap.WBP_WinEndMap"),
            TEXT("/Game/Blueprints/UI/LostEndMap/WBP_LostEndMap.WBP_LostEndMap"),
            TEXT("/Game/Framework/PC_MyController.PC_MyController")};
        const FName Events[] = {TEXT("Construct"), TEXT("Tick"), TEXT("ReceiveBeginPlay")};
        TArray<UBlueprint*> Blueprints;
        for (const auto* Path : Paths)
        {
            auto* Blueprint = LoadObject<UBlueprint>(nullptr, Path);
            if (!Blueprint || !Disconnect(*Blueprint, Events, true)) return 6;
            Blueprints.Add(Blueprint);
        }
        if (Params.Contains(TEXT("ApplyMigration")))
            for (auto* Blueprint : Blueprints)
                if (!Save(*Blueprint)) return 7;
        return 0;
    }
    if (Params.Contains(TEXT("Support")))
    {
        auto* Grenade = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Blueprints/weapons/Grenade/BP_Grenade.BP_Grenade"));
        auto* AirStrike = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Blueprints/AirStrike/BP_AirStrike.BP_AirStrike"));
        const FName GrenadeEvents[] = {TEXT("ReceiveBeginPlay"), TEXT("ReceiveTick"), TEXT("Explode")};
        const FName AirStrikeEvents[] = {TEXT("ReceiveBeginPlay"), TEXT("StartBombing"), TEXT("SpawnNextExplosion")};
        if (!Grenade || !AirStrike || !Disconnect(*Grenade, GrenadeEvents) || !Disconnect(*AirStrike, AirStrikeEvents))
            return 4;
        return !Params.Contains(TEXT("ApplyMigration")) || (Save(*Grenade) && Save(*AirStrike)) ? 0 : 5;
    }
    const bool bFootsteps = Params.Contains(TEXT("Footsteps"));
    auto* Blueprint = LoadObject<UBlueprint>(nullptr, bFootsteps
        ? TEXT("/Game/Blueprints/Player/BP_Character.BP_Character")
        : TEXT("/Game/Blueprints/weapons/BP_BaseWeapon.BP_BaseWeapon"));
    if (!Blueprint) return 1;
    const FName WeaponEvents[] = {TEXT("ReceiveBeginPlay"), TEXT("initializeWeapon"), TEXT("SetDamageShoot"),
        TEXT("ImpactFX"), TEXT("addPhysics"), TEXT("MonsterHitNiagara"), TEXT("Shooting"), TEXT("Damage")};
    const FName PlayerEvents[] = {TEXT("footSteps")};
    if (!Disconnect(*Blueprint, bFootsteps ? TConstArrayView<FName>(PlayerEvents) : TConstArrayView<FName>(WeaponEvents)))
        return 2;
    if (Params.Contains(TEXT("ApplyMigration")) && !Save(*Blueprint)) return 3;
    return 0;
}
