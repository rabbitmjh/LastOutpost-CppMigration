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
#include "EdGraphSchema_K2.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"

namespace
{
struct FCleanup
{
    UBlueprint* Blueprint = nullptr;
    TSet<UEdGraphNode*> Nodes;
};

bool SelectNodes(FCleanup& Cleanup, FName GraphName, TConstArrayView<const TCHAR*> NodeNames)
{
    TArray<UEdGraph*> Graphs;
    Cleanup.Blueprint->GetAllGraphs(Graphs);
    for (const auto* Name : NodeNames)
    {
        UEdGraphNode* Match = nullptr;
        for (const auto* Graph : Graphs)
            if (Graph->GetFName() == GraphName)
                for (UEdGraphNode* Node : Graph->Nodes)
                    if (Node->GetFName() == Name)
                    {
                        if (Match) return false;
                        Match = Node;
                    }
        if (!Match) return false;
        Cleanup.Nodes.Add(Match);
    }
    return true;
}

bool HasLiveUpstream(const UEdGraphNode& Candidate, const TSet<UEdGraphNode*>& Candidates)
{
    // Follow upstream execution and value producers to any independent event or function entry.
    TArray<const UEdGraphNode*> Pending{&Candidate};
    TSet<const UEdGraphNode*> Visited;
    while (!Pending.IsEmpty())
    {
        const auto* Node = Pending.Pop();
        if (Visited.Contains(Node)) continue;
        Visited.Add(Node);
        const FString Class = Node->GetClass()->GetName();
        const bool Root = Node->IsA<UK2Node_Event>() || Class == TEXT("K2Node_FunctionEntry") ||
            Class.Contains(TEXT("InputAction")) || Class.StartsWith(TEXT("K2Node_Input"));
        if (Root && !Candidates.Contains(const_cast<UEdGraphNode*>(Node))) return true;
        for (const auto* Pin : Node->Pins)
            if (Pin->Direction == EGPD_Input)
                for (const auto* Source : Pin->LinkedTo) Pending.Add(Source->GetOwningNode());
    }

    return false;
}

bool IsConnectedToRuntime(const UEdGraphNode& Candidate, const TSet<UEdGraphNode*>& Candidates)
{
    if (HasLiveUpstream(Candidate, Candidates)) return true;
    if (!Candidate.IsA<UK2Node_Event>() && !Candidate.GetClass()->GetName().Contains(TEXT("EnhancedInputAction")))
        return false;

    // Data outputs can outlive a disconnected event chain. Check their consumers as well.
    TArray<const UEdGraphNode*> Pending{&Candidate};
    TSet<const UEdGraphNode*> Visited;
    while (!Pending.IsEmpty())
    {
        const auto* Node = Pending.Pop();
        if (Visited.Contains(Node)) continue;
        Visited.Add(Node);
        if (Node != &Candidate && (HasLiveUpstream(*Node, Candidates) ||
            Node->GetClass()->GetFName() == TEXT("K2Node_FunctionResult"))) return true;
        for (const auto* Pin : Node->Pins)
            if (Pin->Direction == EGPD_Output && !Pin->LinkedTo.IsEmpty())
            {
                if (Pin->PinType.PinCategory == UEdGraphSchema_K2::PC_Exec)
                {
                    if (Node == &Candidate) return true;
                    continue;
                }
                for (const auto* Linked : Pin->LinkedTo) Pending.Add(Linked->GetOwningNode());
            }
    }
    return false;
}

bool HasReference(const UEdGraphNode& Node, const TSet<FName>& Names)
{
    if (const auto* Call = Cast<UK2Node_CallFunction>(&Node))
        if (Names.Contains(Call->FunctionReference.GetMemberName())) return true;
    if (const auto* Delegate = Cast<UK2Node_CreateDelegate>(&Node))
        if (Names.Contains(Delegate->GetFunctionName())) return true;
    for (const auto* Pin : Node.Pins)
        if (!Pin->DefaultValue.IsEmpty() && Names.Contains(FName(*Pin->DefaultValue))) return true;
    return false;
}

bool Save(UBlueprint& Blueprint)
{
    auto* Package = Blueprint.GetOutermost();
    const FString Filename = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    return UPackage::SavePackage(Package, &Blueprint, *Filename, Args);
}
}

int32 UOutpostScoreGraphCommandlet::Main(const FString& Params)
{
    FCleanup Player{LoadObject<UBlueprint>(nullptr, TEXT("/Game/Blueprints/Player/BP_Character.BP_Character"))};
    FCleanup Wave{LoadObject<UBlueprint>(nullptr, TEXT("/Game/Blueprints/Wave/BP_WaveManager.BP_WaveManager"))};
    FCleanup Weapon{LoadObject<UBlueprint>(nullptr, TEXT("/Game/Blueprints/weapons/BP_BaseWeapon.BP_BaseWeapon"))};
    if (!Player.Blueprint || !Wave.Blueprint || !Weapon.Blueprint) return 1;

    TArray<FString> InputIds;
    TArray<const TCHAR*> Inputs;
    for (int32 Index = 0; Index < 18; ++Index) InputIds.Add(FString::Printf(TEXT("K2Node_EnhancedInputAction_%d"), Index));
    for (const auto& Id : InputIds) Inputs.Add(*Id);
    const TCHAR* WaveIds[] = {TEXT("K2Node_CallFunction_8"), TEXT("K2Node_CallFunction_10"), TEXT("K2Node_CallFunction_13"),
        TEXT("K2Node_CustomEvent_0"), TEXT("K2Node_CustomEvent_1"), TEXT("K2Node_CustomEvent_2"), TEXT("K2Node_CustomEvent_3")};
    const TCHAR* WeaponIds[] = {TEXT("K2Node_CustomEvent_8"), TEXT("K2Node_CallFunction_25"), TEXT("K2Node_CustomEvent_1"),
        TEXT("K2Node_CustomEvent_0"), TEXT("K2Node_CallFunction_7"), TEXT("K2Node_CustomEvent_7"), TEXT("K2Node_CallFunction_14"),
        TEXT("K2Node_CallFunction_54"), TEXT("K2Node_CustomEvent_3"), TEXT("K2Node_CallFunction_32"), TEXT("K2Node_CallFunction_29")};
    const TCHAR* ShootIds[] = {TEXT("K2Node_CallFunction_5"), TEXT("K2Node_CallFunction_0")};
    if (!SelectNodes(Player, TEXT("EventGraph"), Inputs) || !SelectNodes(Wave, TEXT("EventGraph"), WaveIds) ||
        !SelectNodes(Weapon, TEXT("EventGraph"), WeaponIds) || !SelectNodes(Weapon, TEXT("shootBullet"), ShootIds)) return 2;

    TSet<UEdGraphNode*> Selected;
    TMap<FName, UEdGraphNode*> RemovedEvents;
    TSet<FName> Packages;
    auto& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
    Registry.SearchAllAssets(true);
    for (const auto* Cleanup : {&Player, &Wave, &Weapon})
    {
        const FName Package = Cleanup->Blueprint->GetOutermost()->GetFName();
        Packages.Add(Package);
        TArray<FName> Referencers;
        Registry.GetReferencers(Package, Referencers);
        for (FName Referencer : Referencers)
            if (Referencer.ToString().StartsWith(TEXT("/Game/"))) Packages.Add(Referencer);
        for (auto* Node : Cleanup->Nodes)
        {
            Selected.Add(Node);
            if (auto* Event = Cast<UK2Node_CustomEvent>(Node)) RemovedEvents.Add(Event->GetFunctionName(), Node);
        }
    }

    // Held events keep their existing signatures for any caller outside this exact removal set.
    TSet<FName> Names;
    for (const auto& Pair : RemovedEvents) Names.Add(Pair.Key);
    TSet<FName> Held;
    for (const FName Package : Packages)
    {
        TArray<FAssetData> Assets;
        if (!Registry.GetAssetsByPackageName(Package, Assets)) return 3;
        UE_LOG(LogTemp, Display, TEXT("Phase25 reviewed %s"), *Package.ToString());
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
            for (auto* Graph : Graphs)
                for (UEdGraphNode* Node : Graph->Nodes)
                    if (!Selected.Contains(Node) && HasReference(*Node, Names))
                        for (const FName Name : Names)
                        {
                            const TSet<FName> Single{Name};
                            if (HasReference(*Node, Single))
                            {
                                Held.Add(Name);
                                UE_LOG(LogTemp, Display, TEXT("Phase25 hold %s: %s.%s"), *Name.ToString(),
                                    *Package.ToString(), *Node->GetName());
                            }
                        }
        }
    }
    for (const FName Name : Held) Selected.Remove(RemovedEvents.FindChecked(Name));
    for (const auto* Node : Selected)
        if (IsConnectedToRuntime(*Node, Selected))
        {
            UE_LOG(LogTemp, Error, TEXT("Phase25 linked candidate %s"), *Node->GetPathName());
            return 5;
        }

    for (const auto* Cleanup : {&Player, &Wave, &Weapon})
    {
        for (auto* Node : Cleanup->Nodes)
            if (Selected.Contains(Node))
            {
                UE_LOG(LogTemp, Display, TEXT("Phase25 removed %s %s %s"), *Cleanup->Blueprint->GetOutermost()->GetName(),
                    *Node->GetGraph()->GetName(), *Node->GetName());
                FBlueprintEditorUtils::RemoveNode(Cleanup->Blueprint, Node, true);
            }
        FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Cleanup->Blueprint);
        FKismetEditorUtilities::CompileBlueprint(Cleanup->Blueprint);
        if (Cleanup->Blueprint->Status == BS_Error) return 6;
    }
    if (Params.Contains(TEXT("Phase25Save")) && (!Save(*Player.Blueprint) || !Save(*Wave.Blueprint) || !Save(*Weapon.Blueprint))) return 7;
    UE_LOG(LogTemp, Display, TEXT("Phase25 done: %d removed, %d held"), Selected.Num(), Held.Num());
    return 0;
}
