#include "OutpostScoreGraphCommandlet.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphPin.h"
#include "Engine/Blueprint.h"
#include "Engine/Level.h"
#include "Engine/LevelScriptBlueprint.h"
#include "Engine/World.h"
#include "K2Node_CallFunction.h"
#include "K2Node_CreateDelegate.h"
#include "K2Node_CustomEvent.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"

namespace
{
void QueueReferences(const UEdGraphNode& Node, const TMap<FName, UEdGraphNode*>& Events, TArray<UEdGraphNode*>& Pending)
{
    const auto Queue = [&](FName Name)
    {
        if (auto* const* Event = Events.Find(Name)) Pending.Add(*Event);
    };
    if (const auto* Call = Cast<UK2Node_CallFunction>(&Node)) Queue(Call->FunctionReference.GetMemberName());
    if (const auto* Delegate = Cast<UK2Node_CreateDelegate>(&Node)) Queue(Delegate->GetFunctionName());
    for (const auto* Pin : Node.Pins)
        if (!Pin->DefaultValue.IsEmpty()) Queue(FName(*Pin->DefaultValue));
}
}

int32 UOutpostScoreGraphCommandlet::Main(const FString& Params)
{
    auto* Player = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Blueprints/Player/BP_Character.BP_Character"));
    if (!Player) return 1;
    UEdGraph* EventGraph = nullptr;
    for (UEdGraph* Graph : Player->UbergraphPages)
        if (Graph->GetFName() == TEXT("EventGraph")) EventGraph = Graph;
    if (!EventGraph) return 2;

    // Only these previously migrated or disconnected custom entry points are eligible.
    const TSet<FName> Legacy{TEXT("footSteps"), TEXT("shootBullet"), TEXT("stopShooting"), TEXT("reloading"),
        TEXT("dropWeapon_event"), TEXT("AimSpace"), TEXT("PickupWeapon_event"), TEXT("AssignWeaponToPickup_event"),
        TEXT("SwitchPlayerCamera"), TEXT("Leaning"), TEXT("SelectGrenade"), TEXT("SpawnGrenade"), TEXT("CallAirStrike"),
        TEXT("AirStrikeTargeting"), TEXT("UpdateGrenadePreview"), TEXT("SpawnAirStrike"), TEXT("ThrowGrenade"),
        TEXT("DestroyAirStrike"), TEXT("UnsetGrenade")};
    TMap<FName, UEdGraphNode*> Events;
    TArray<UEdGraphNode*> Pending;
    for (UEdGraphNode* Node : EventGraph->Nodes)
    {
        if (auto* Event = Cast<UK2Node_Event>(Node))
        {
            if (Event->IsA<UK2Node_CustomEvent>() && Legacy.Contains(Event->GetFunctionName()))
                Events.Add(Event->GetFunctionName(), Node);
            else
            {
                const FName Name = Event->GetFunctionName();
                const bool bReplaced = Name == TEXT("ReceiveBeginPlay") || Name == TEXT("ReceiveTick") || Name == TEXT("ReceiveAnyDamage");
                const bool bLinked = Node->Pins.ContainsByPredicate([](const UEdGraphPin* Pin) { return !Pin->LinkedTo.IsEmpty(); });
                if (!bReplaced || bLinked) Pending.Add(Node);
            }
        }
        else if (Node->GetClass()->GetName().StartsWith(TEXT("K2Node_Input")) ||
                 Node->GetClass()->GetName().Contains(TEXT("EnhancedInput")))
            Pending.Add(Node);
    }

    auto& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
    Registry.SearchAllAssets(true);
    TArray<FName> Packages;
    Registry.GetReferencers(Player->GetOutermost()->GetFName(), Packages);
    Packages.AddUnique(Player->GetOutermost()->GetFName());
    for (FName Package : Packages)
    {
        if (!Package.ToString().StartsWith(TEXT("/Game/"))) continue;
        TArray<FAssetData> Assets;
        if (!Registry.GetAssetsByPackageName(Package, Assets)) return 3;
        for (const auto& Asset : Assets)
        {
            auto* Object = Asset.GetAsset();
            if (!Object) return 4;
            auto* Blueprint = Cast<UBlueprint>(Object);
            if (auto* World = Cast<UWorld>(Object); World && World->PersistentLevel)
                Blueprint = World->PersistentLevel->GetLevelScriptBlueprint(true);
            if (!Blueprint) continue;
            TArray<UEdGraph*> Graphs;
            Blueprint->GetAllGraphs(Graphs);
            UE_LOG(LogTemp, Display, TEXT("PlayerGraph reviewed %s"), *Package.ToString());
            for (const auto* Graph : Graphs)
                if (Graph != EventGraph)
                    for (const UEdGraphNode* Node : Graph->Nodes) QueueReferences(*Node, Events, Pending);
        }
    }

    TSet<UEdGraphNode*> Keep;
    while (!Pending.IsEmpty())
    {
        auto* Node = Pending.Pop();
        if (Keep.Contains(Node)) continue;
        Keep.Add(Node);
        QueueReferences(*Node, Events, Pending);
        for (const auto* Pin : Node->Pins)
            for (const auto* Link : Pin->LinkedTo)
                Pending.Add(Link->GetOwningNode());
    }
    for (const auto& Event : Events)
        if (Keep.Contains(Event.Value)) UE_LOG(LogTemp, Display, TEXT("PlayerGraph retained %s"), *Event.Key.ToString());

    const int32 Before = EventGraph->Nodes.Num();
    TArray<UEdGraphNode*> Removed;
    for (UEdGraphNode* Node : EventGraph->Nodes) if (!Keep.Contains(Node)) Removed.Add(Node);
    if (Removed.IsEmpty()) return 5;
    for (auto* Node : Removed) FBlueprintEditorUtils::RemoveNode(Player, Node, true);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Player);
    FKismetEditorUtilities::CompileBlueprint(Player);
    if (Player->Status == BS_Error || EventGraph->Nodes.Num() != Before - Removed.Num()) return 6;

    if (Params.Contains(TEXT("SavePlayerGraph")))
    {
        auto* Package = Player->GetOutermost();
        const FString File = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
        FSavePackageArgs Args;
        Args.TopLevelFlags = RF_Public | RF_Standalone;
        if (!UPackage::SavePackage(Package, Player, *File, Args)) return 7;
    }
    UE_LOG(LogTemp, Display, TEXT("PlayerGraph done: %d -> %d nodes"), Before, EventGraph->Nodes.Num());
    return 0;
}
