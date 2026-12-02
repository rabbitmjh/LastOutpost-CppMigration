#include "OutpostScoreGraphCommandlet.h"

#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphPin.h"
#include "Engine/Blueprint.h"
#include "K2Node_Event.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"

namespace
{
bool Disconnect(UBlueprint& Blueprint, TConstArrayView<FName> Events)
{
    for (UEdGraph* Graph : Blueprint.UbergraphPages)
    {
        for (UEdGraphNode* Node : Graph->Nodes)
        {
            const auto* Event = Cast<UK2Node_Event>(Node);
            if (!Event || !Events.Contains(Event->GetFunctionName())) continue;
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
