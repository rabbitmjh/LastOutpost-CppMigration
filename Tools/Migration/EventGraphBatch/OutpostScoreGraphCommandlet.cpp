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
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "EdGraphSchema_K2.h"
#include "WidgetBlueprint.h"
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

namespace
{
struct FEdit
{
    UBlueprint* Blueprint;
    UObject* Asset;
    UEdGraph* Graph;
    TArray<UEdGraphNode*> Removed;
};

UBlueprint* BlueprintFor(UObject* Asset)
{
    if (auto* World = Cast<UWorld>(Asset); World && World->PersistentLevel)
        return World->PersistentLevel->GetLevelScriptBlueprint(true);
    return Cast<UBlueprint>(Asset);
}

bool IsLegacyEvent(FName Asset, FName Event)
{
    if (Asset == TEXT("BP_AirStrike")) return Event == TEXT("StartBombing") || Event == TEXT("SpawnNextExplosion");
    if (Asset == TEXT("BP_Grenade")) return Event == TEXT("Explode");
    if (Asset == TEXT("BP_WaveManager")) return Event == TEXT("SpawnOneMonster");
    if (Asset == TEXT("BP_BaseWeapon")) return Event == TEXT("initializeWeapon");
    return false;
}

bool HasLinkedExec(const UEdGraphNode& Node)
{
    for (const auto* Pin : Node.Pins)
        if (Pin->Direction == EGPD_Output && Pin->PinType.PinCategory == UEdGraphSchema_K2::PC_Exec &&
            !Pin->LinkedTo.IsEmpty()) return true;
    return false;
}

bool BuildEdit(UObject& Asset, UBlueprint& Blueprint, UEdGraph& Graph, IAssetRegistry& Registry, TArray<FEdit>& Edits)
{
    TArray<UEdGraphNode*> Pending;
    TMap<FName, UEdGraphNode*> Eligible;
    for (UEdGraphNode* Node : Graph.Nodes)
    {
        const FString Class = Node->GetClass()->GetName();
        if (auto* Event = Cast<UK2Node_Event>(Node))
        {
            if (Event->IsA<UK2Node_CustomEvent>())
            {
                if (IsLegacyEvent(Blueprint.GetFName(), Event->GetFunctionName()) && !HasLinkedExec(*Event))
                    Eligible.Add(Event->GetFunctionName(), Node);
                else
                    Pending.Add(Node);
            }
            else if (HasLinkedExec(*Event))
                Pending.Add(Node);
        }
        else if (Class.Contains(TEXT("Input")) || Class.Contains(TEXT("Timeline")) || Class.Contains(TEXT("BoundEvent")))
            Pending.Add(Node);
    }

    if (!Eligible.IsEmpty())
    {
        TArray<FName> Packages;
        Registry.GetReferencers(Asset.GetOutermost()->GetFName(), Packages);
        Packages.AddUnique(Asset.GetOutermost()->GetFName());
        for (FName Package : Packages)
        {
            if (!Package.ToString().StartsWith(TEXT("/Game/"))) continue;
            TArray<FAssetData> Referencers;
            if (!Registry.GetAssetsByPackageName(Package, Referencers)) return false;
            for (const auto& Entry : Referencers)
            {
                auto* Referencer = Entry.GetAsset();
                if (!Referencer) return false;
                auto* Other = BlueprintFor(Referencer);
                if (!Other) continue;
                TArray<UEdGraph*> Graphs;
                Other->GetAllGraphs(Graphs);
                for (const auto* OtherGraph : Graphs)
                    if (OtherGraph != &Graph)
                        for (const UEdGraphNode* Node : OtherGraph->Nodes) QueueReferences(*Node, Eligible, Pending);
                if (const auto* Widget = Cast<UWidgetBlueprint>(Other))
                    for (const auto& Binding : Widget->Bindings)
                        if (auto* const* Node = Eligible.Find(Binding.FunctionName)) Pending.Add(*Node);
            }
        }
    }

    TSet<UEdGraphNode*> Keep;
    while (!Pending.IsEmpty())
    {
        auto* Node = Pending.Pop();
        if (Keep.Contains(Node)) continue;
        Keep.Add(Node);
        QueueReferences(*Node, Eligible, Pending);
        for (const auto* Pin : Node->Pins)
            for (const auto* Linked : Pin->LinkedTo)
                Pending.Add(Linked->GetOwningNode());
    }
    FEdit Edit{&Blueprint, &Asset, &Graph, {}};
    for (UEdGraphNode* Node : Graph.Nodes) if (!Keep.Contains(Node)) Edit.Removed.Add(Node);
    if (!Edit.Removed.IsEmpty()) Edits.Add(MoveTemp(Edit));
    return true;
}

bool Save(UObject& Asset)
{
    auto* Package = Asset.GetOutermost();
    const FString Extension = Asset.IsA<UWorld>() ? FPackageName::GetMapPackageExtension() : FPackageName::GetAssetPackageExtension();
    const FString Filename = FPackageName::LongPackageNameToFilename(Package->GetName(), Extension);
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    return UPackage::SavePackage(Package, &Asset, *Filename, Args);
}
}

int32 UOutpostScoreGraphCommandlet::Main(const FString& Params)
{
    TArray<FString> Seed;
    if (!FFileHelper::LoadFileToStringArray(Seed, *(FPaths::ProjectSavedDir() / TEXT("audit_package_seed.txt")))) return 1;
    auto& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
    Registry.SearchAllAssets(true);
    TArray<FEdit> Edits;
    int32 Reviewed = 0;
    const bool bAnimation = FParse::Param(*Params, TEXT("Phase26"));
    const TSet<FString> AnimationScope{
        TEXT("/Game/Animation/Drone/ABP_Drone"),
        TEXT("/Game/Animation/Monsters/Lizard/Dragonide/ABP_Dragonide"),
        TEXT("/Game/Animation/Monsters/Skeleton/ABP_Skeleton"),
        TEXT("/Game/Animation/Player/ABP_PlayerCharacter"),
        TEXT("/Game/Animation/Player/Unarmed/ABP_Unarmed_Player"),
        TEXT("/Game/M4A1/Animations/weapons/AB_M4A1"),
        TEXT("/Game/Weapons/Pistol/Animations/ABP_Weap_Pistol"),
        TEXT("/Game/Weapons/Shotgun/Animations/ABP_Weap_Shotgun")};
    const bool bAI = FParse::Param(*Params, TEXT("Phase27"));
    if (bAnimation && bAI) return 11;
    const TSet<FString> AIScope{
        TEXT("/Game/Blueprints/Drone/AIC_Drone"),
        TEXT("/Game/Blueprints/Drone/BP_Drone"),
        TEXT("/Game/Blueprints/Drone/BTService_FindTarget_Drone"),
        TEXT("/Game/Blueprints/Drone/BTT_AutoAttack"),
        TEXT("/Game/Blueprints/Drone/BTT_FlyToTarget"),
        TEXT("/Game/Blueprints/Monsters/AIC_Monster"),
        TEXT("/Game/Blueprints/Monsters/BP_MonsterBase"),
        TEXT("/Game/Blueprints/Monsters/BTDecorator_InAttackRange"),
        TEXT("/Game/Blueprints/Monsters/BTService_FindTarget_Monster"),
        TEXT("/Game/Blueprints/Monsters/BTTask_Attack"),
        TEXT("/Game/Blueprints/Monsters/Lizard/Dragonide/BP_Dragonide"),
        TEXT("/Game/Blueprints/Monsters/Lizard/Dragonide/BP_Dragonide_Weapon"),
        TEXT("/Game/Blueprints/Monsters/Skeleton/BP_Skeleton"),
        TEXT("/Game/Blueprints/ObjectPool/BP_MonsterPool")};
    const TSet<FString> GameplayScope{
        TEXT("/Game/Blueprints/AirStrike/BP_AirStrike"),
        TEXT("/Game/Blueprints/Wave/BP_WaveManager"),
        TEXT("/Game/Blueprints/weapons/BP_BaseWeapon"),
        TEXT("/Game/Blueprints/weapons/Grenade/BP_Grenade")};
    const auto& Scope = bAnimation ? AnimationScope : bAI ? AIScope : GameplayScope;
    for (const FString& Package : Seed)
    {
        if (!Scope.Contains(Package)) continue;
        TArray<FAssetData> Assets;
        if (!Registry.GetAssetsByPackageName(FName(*Package), Assets)) continue;
        for (const auto& Entry : Assets)
        {
            const FString Class = Entry.AssetClassPath.GetAssetName().ToString();
            if (bAnimation && Class != TEXT("AnimBlueprint")) return 9;
            if (!Class.EndsWith(TEXT("Blueprint")) && !(Class == TEXT("World") && Package.StartsWith(TEXT("/Game/Maps/")))) continue;
            auto* Asset = Entry.GetAsset();
            if (!Asset) return 2;
            auto* Blueprint = BlueprintFor(Asset);
            if (!Blueprint) continue;
            for (UEdGraph* Graph : Blueprint->UbergraphPages)
                if (Graph->GetFName() == TEXT("EventGraph"))
                {
                    ++Reviewed;
                    if (!BuildEdit(*Asset, *Blueprint, *Graph, Registry, Edits)) return 3;
                }
        }
    }

    if (Reviewed != Scope.Num()) return 8;
    Edits.Sort([](const FEdit& A, const FEdit& B) { return A.Asset->GetOutermost()->GetFName().LexicalLess(B.Asset->GetOutermost()->GetFName()); });
    FString Plan;
    int32 Total = 0;
    for (auto& Edit : Edits)
    {
        const int32 Before = Edit.Graph->Nodes.Num();
        Total += Edit.Removed.Num();
        Plan += FString::Printf(TEXT("%s\t%s\t%d\t%d\n"), *Edit.Asset->GetOutermost()->GetName(),
            Edit.Asset->IsA<UWorld>() ? TEXT("umap") : TEXT("uasset"), Before, Before - Edit.Removed.Num());
    }
    const TCHAR* PlanFilename = bAnimation ? TEXT("phase26_plan.tsv") : bAI ? TEXT("phase27_plan.tsv") : TEXT("eventgraph_batch_plan.tsv");
    const FString PlanPath = FPaths::ProjectSavedDir() / PlanFilename;
    if (bAnimation && (Edits.Num() != 8 || Total != 208)) return 10;
    if (bAI && (Edits.Num() != 14 || Total != 303)) return 12;
    const bool bSave = Params.Contains(TEXT("SaveEventGraphBatch"));
    if (bSave)
    {
        FString DryPlan;
        if (!FFileHelper::LoadFileToString(DryPlan, *PlanPath) || DryPlan != Plan) return 4;
    }

    for (auto& Edit : Edits)
    {
        const int32 Expected = Edit.Graph->Nodes.Num() - Edit.Removed.Num();
        for (auto* Node : Edit.Removed) FBlueprintEditorUtils::RemoveNode(Edit.Blueprint, Node, true);
        FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Edit.Blueprint);
        FKismetEditorUtilities::CompileBlueprint(Edit.Blueprint);
        if (Edit.Blueprint->Status == BS_Error || Edit.Graph->Nodes.Num() != Expected)
        {
            UE_LOG(LogTemp, Error, TEXT("BatchGraph compile or count failed: %s"), *Edit.Asset->GetOutermost()->GetName());
            return 5;
        }
    }
    if (bSave)
    {
        for (auto& Edit : Edits)
            if (!Save(*Edit.Asset)) return 6;
    }
    else if (!FFileHelper::SaveStringToFile(Plan, *PlanPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) return 7;
    UE_LOG(LogTemp, Display, TEXT("BatchGraph done: %d reviewed, %d changed, %d nodes removed"), Reviewed, Edits.Num(), Total);
    return 0;
}
