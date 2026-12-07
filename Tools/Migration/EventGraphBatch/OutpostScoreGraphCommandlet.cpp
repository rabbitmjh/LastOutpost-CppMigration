#include "OutpostScoreGraphCommandlet.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Blueprint/WidgetTree.h"
#include "Components/PanelSlot.h"
#include "Components/PanelWidget.h"
#include "Components/SceneComponent.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphPin.h"
#include "Engine/Blueprint.h"
#include "Engine/Level.h"
#include "Engine/LevelStreaming.h"
#include "Engine/LevelScriptBlueprint.h"
#include "Engine/World.h"
#include "Engine/LevelScriptActor.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/WorldSettings.h"
#include "FileHelpers.h"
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
void QueueReferences(const UEdGraphNode& Node, const TMap<FName, UEdGraphNode*>& Events, TArray<UEdGraphNode*>& Pending, bool bPhase35)
{
    const auto Queue = [&](FName Name)
    {
        if (auto* const* Event = Events.Find(Name)) Pending.Add(*Event);
    };
    const auto* Call = Cast<UK2Node_CallFunction>(&Node);
    const UFunction* Target = Call && bPhase35 ? Call->GetTargetFunction() : nullptr;
    if (Call && !(Target && Target->GetPathName() == TEXT("/Script/Engine.Controller:StopMovement")))
        Queue(Call->FunctionReference.GetMemberName());

    // The weapon's timer defaults its unconnected Object pin to the weapon itself.
    const auto* TimerObject = Target && Target->GetPathName() == TEXT("/Script/Engine.KismetSystemLibrary:K2_SetTimer")
        ? Node.FindPin(TEXT("Object"), EGPD_Input) : nullptr;
    const bool bWeaponTimer = TimerObject && TimerObject->LinkedTo.IsEmpty() && !TimerObject->DefaultObject &&
        Node.GetOutermost()->GetName() == TEXT("/Game/Blueprints/weapons/BP_BaseWeapon");
    if (const auto* Event = Cast<UK2Node_Event>(&Node); Event && !Event->IsA<UK2Node_CustomEvent>())
        Queue(Event->EventReference.GetMemberName());
    if (const auto* Delegate = Cast<UK2Node_CreateDelegate>(&Node)) Queue(Delegate->GetFunctionName());
    for (const auto* Pin : Node.Pins)
        if (!Pin->DefaultValue.IsEmpty() && !(bWeaponTimer && Pin->PinName == TEXT("FunctionName") &&
            Pin->DefaultValue.Equals(TEXT("shootBullet"), ESearchCase::IgnoreCase))) Queue(FName(*Pin->DefaultValue));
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

FString WidgetLayout(const TArray<FEdit>& Edits)
{
    FString Layout;
    for (const FEdit& Edit : Edits)
    {
        const auto* Blueprint = Cast<UWidgetBlueprint>(Edit.Blueprint);
        if (!Blueprint || !Blueprint->WidgetTree) continue;
        Layout += Edit.Asset->GetOutermost()->GetName() + TEXT("\n");
        TArray<UWidget*> Widgets;
        Blueprint->WidgetTree->GetAllWidgets(Widgets);
        for (const UWidget* Widget : Widgets)
        {
            Layout += Widget->GetName() + TEXT("\t") + Widget->GetClass()->GetPathName();
            if (const UPanelWidget* Parent = Widget->GetParent())
                Layout += TEXT("\t") + Parent->GetName() + TEXT("\t") + LexToString(Parent->GetChildIndex(Widget));
            if (const UPanelSlot* Slot = Widget->Slot)
            {
                Layout += TEXT("\t") + Slot->GetClass()->GetPathName();
                for (TFieldIterator<FProperty> Property(Slot->GetClass()); Property; ++Property)
                    if (Property->HasAnyPropertyFlags(CPF_Edit))
                    {
                        FString Value;
                        Property->ExportText_InContainer(0, Value, Slot, nullptr, nullptr, PPF_None);
                        Layout += TEXT("\t") + Property->GetName() + TEXT("=") + Value;
                    }
            }
            Layout += TEXT("\n");
        }
        for (const auto& Binding : Blueprint->Bindings)
            Layout += Binding.ObjectName + TEXT(".") + Binding.PropertyName.ToString() +
                TEXT("=") + Binding.FunctionName.ToString() + TEXT("\n");
    }
    return Layout;
}

FString WorldLayout(const TArray<FEdit>& Edits)
{
    FString Layout;
    for (const FEdit& Edit : Edits)
    {
        const auto* World = Cast<UWorld>(Edit.Asset);
        if (!World || !World->PersistentLevel) continue;
        Layout += World->GetOutermost()->GetName() + TEXT("\n");
        if (const auto* Settings = World->GetWorldSettings())
            Layout += GetPathNameSafe(Settings->DefaultGameMode.Get()) + TEXT("\n");
        TArray<FString> Entries;
        for (const AActor* Actor : World->PersistentLevel->Actors)
        {
            if (!IsValid(Actor) || Actor->IsA<ALevelScriptActor>()) continue;
            const USceneComponent* Root = Actor->GetRootComponent();
            Entries.Add(Actor->GetName() + TEXT("\t") + Actor->GetClass()->GetPathName() +
                TEXT("\t") + (Root ? Root->GetRelativeTransform().ToString() : TEXT("NoRoot")));
        }
        for (const ULevelStreaming* Streaming : World->GetStreamingLevels())
            if (Streaming) Entries.Add(Streaming->GetWorldAssetPackageName());
        Entries.Sort();
        Layout += FString::Join(Entries, TEXT("\n")) + TEXT("\n");
    }
    return Layout;
}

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

bool BuildEdit(UObject& Asset, UBlueprint& Blueprint, UEdGraph& Graph, IAssetRegistry& Registry, TArray<FEdit>& Edits, bool bAuditRemaining, bool bPhase35)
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
                const FName Name = Event->GetFunctionName();
                const bool bPhase35Candidate = bPhase35 &&
                    ((Blueprint.GetFName() == TEXT("BP_MonsterBase") && Name == TEXT("StopMovement")) ||
                     (Blueprint.GetFName() == TEXT("BP_Character") && Name == TEXT("shootBullet")));
                if (bPhase35Candidate || bAuditRemaining || (IsLegacyEvent(Blueprint.GetFName(), Event->GetFunctionName()) && !HasLinkedExec(*Event)))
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
                        for (const UEdGraphNode* Node : OtherGraph->Nodes) QueueReferences(*Node, Eligible, Pending, bPhase35);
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
        QueueReferences(*Node, Eligible, Pending, bPhase35);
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
    if (auto* World = Cast<UWorld>(&Asset))
    {
        const FString MapFilename = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetMapPackageExtension());
        return FEditorFileUtils::SaveMap(World, FPaths::ConvertRelativePathToFull(MapFilename));
    }
    const FString Filename = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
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
    const bool bUI = FParse::Param(*Params, TEXT("Phase28"));
    const bool bWorld = FParse::Param(*Params, TEXT("Phase29"));
    const bool bPhase35 = FParse::Param(*Params, TEXT("Phase35"));
    const bool bRemaining = FParse::Param(*Params, TEXT("Phase30"));
    const bool bVerifyWorldLayout = bWorld && FParse::Param(*Params, TEXT("VerifyWorldLayout"));
    if (static_cast<int32>(bAnimation) + bAI + bUI + bWorld + bRemaining + bPhase35 > 1) return 11;
    if (bWorld)
    {
        const FString GameMapFilename = FPackageName::LongPackageNameToFilename(
            TEXT("/Game/Maps/GameMap"), FPackageName::GetMapPackageExtension());
        if (!FEditorFileUtils::LoadMap(FPaths::ConvertRelativePathToFull(GameMapFilename), false, false)) return 22;
    }
    const TSet<FString> Phase35Scope{TEXT("/Game/Blueprints/Monsters/BP_MonsterBase"),
        TEXT("/Game/Blueprints/Player/BP_Character")};
    const TSet<FString> RemainingScope{
        TEXT("/Game/Blueprints/Drone/BP_Drone"),
        TEXT("/Game/Blueprints/Monsters/BP_MonsterBase"),
        TEXT("/Game/Blueprints/Player/BP_Character"),
        TEXT("/Game/Blueprints/UI/WBP_HPBar"),
        TEXT("/Game/Blueprints/UI/WBP_UI"),
        TEXT("/Game/Blueprints/weapons/BP_BaseWeapon")};
    const TSet<FString> WorldScope{
        TEXT("/Game/Blueprints/AirStrike/BP_AirStrikePreview"),
        TEXT("/Game/Blueprints/Lights/BP_FloodLight"),
        TEXT("/Game/Blueprints/Wave/BP_MonsterSpawnPoint"),
        TEXT("/Game/Blueprints/weapons/BP_Pistol_Lyra"),
        TEXT("/Game/Blueprints/weapons/BP_Rifle_M4A1"),
        TEXT("/Game/Blueprints/weapons/BP_Shotgun_Lyra"),
        TEXT("/Game/Maps/GameMap"),
        TEXT("/Game/Maps/LostEndMap"),
        TEXT("/Game/Maps/StartMap"),
        TEXT("/Game/Maps/WinEndMap")};
    const TSet<FString> UIScope{
        TEXT("/Game/Blueprints/UI/LostEndMap/WBP_LostEndMap"),
        TEXT("/Game/Blueprints/UI/Popup/WBP_HowToPopup"),
        TEXT("/Game/Blueprints/UI/StartMap/WBP_StartHowTo"),
        TEXT("/Game/Blueprints/UI/StartMap/WBP_StartMap"),
        TEXT("/Game/Blueprints/UI/WBP_Cursor"),
        TEXT("/Game/Blueprints/UI/WBP_HPBar"),
        TEXT("/Game/Blueprints/UI/WBP_UI"),
        TEXT("/Game/Blueprints/UI/WinEndMap/WBP_WinEndMap"),
        TEXT("/Game/Framework/GM_MyGameMode"),
        TEXT("/Game/Framework/GM_UIOnly"),
        TEXT("/Game/Framework/PC_MyController"),
        TEXT("/Game/Inputs/Touch/UI_Thumbstick"),
        TEXT("/Game/Inputs/Touch/UI_TouchSimple")};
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
    const auto& Scope = bAnimation ? AnimationScope : bAI ? AIScope : bUI ? UIScope : bWorld ? WorldScope : bRemaining ? RemainingScope : bPhase35 ? Phase35Scope : GameplayScope;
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
                    if (bVerifyWorldLayout)
                        Edits.Add(FEdit{Blueprint, Asset, Graph, {}});
                    else if (!BuildEdit(*Asset, *Blueprint, *Graph, Registry, Edits, bRemaining, bPhase35)) return 3;
                }
        }
    }

    if (Reviewed != Scope.Num()) return 8;
    Edits.Sort([](const FEdit& A, const FEdit& B) { return A.Asset->GetOutermost()->GetFName().LexicalLess(B.Asset->GetOutermost()->GetFName()); });
    const FString WorldLayoutPath = FPaths::ProjectSavedDir() / TEXT("phase29_world_layout.tsv");
    if (bVerifyWorldLayout)
    {
        FString Expected;
        if (!FFileHelper::LoadFileToString(Expected, *WorldLayoutPath) || Expected.IsEmpty() ||
            Expected != WorldLayout(Edits)) return 18;
        UE_LOG(LogTemp, Display, TEXT("Phase 29 world layout matches after reload."));
        return 0;
    }
    FString Plan;
    int32 Total = 0;
    for (auto& Edit : Edits)
    {
        const int32 Before = Edit.Graph->Nodes.Num();
        Total += Edit.Removed.Num();
        Plan += FString::Printf(TEXT("%s\t%s\t%d\t%d\n"), *Edit.Asset->GetOutermost()->GetName(),
            Edit.Asset->IsA<UWorld>() ? TEXT("umap") : TEXT("uasset"), Before, Before - Edit.Removed.Num());
    }
    const TCHAR* PlanFilename = bAnimation ? TEXT("phase26_plan.tsv") : bAI ? TEXT("phase27_plan.tsv") :
        bUI ? TEXT("phase28_plan.tsv") : bWorld ? TEXT("phase29_plan.tsv") :
        bRemaining ? TEXT("phase30_plan.tsv") : bPhase35 ? TEXT("phase35_plan.tsv") : TEXT("eventgraph_batch_plan.tsv");
    const FString PlanPath = FPaths::ProjectSavedDir() / PlanFilename;
    if (bAnimation && (Edits.Num() != 8 || Total != 208)) return 10;
    if (bAI && (Edits.Num() != 14 || Total != 303)) return 12;
    if (bUI && (Edits.Num() != 13 || Total != 344)) return 13;
    if (bWorld && (Edits.Num() != 10 || Total != 85)) return 17;
    if (bPhase35 && (Edits.Num() != 2 || Total != 5)) return 23;
    const bool bSave = Params.Contains(TEXT("SaveEventGraphBatch"));
    const FString LayoutPath = FPaths::ProjectSavedDir() / (bRemaining ? TEXT("phase30_widget_layout.tsv") : TEXT("phase28_widget_layout.tsv"));
    const FString LayoutBefore = (bUI || bRemaining) ? WidgetLayout(Edits) : FString();
    const FString WorldBefore = bWorld ? WorldLayout(Edits) : FString();
    if (bSave)
    {
        FString DryPlan;
        if (!FFileHelper::LoadFileToString(DryPlan, *PlanPath) || DryPlan != Plan) return 4;
        FString DryLayout;
        if ((bUI || bRemaining) && (!FFileHelper::LoadFileToString(DryLayout, *LayoutPath) || DryLayout != LayoutBefore)) return 14;
        if (bWorld && (!FFileHelper::LoadFileToString(DryLayout, *WorldLayoutPath) || DryLayout != WorldBefore)) return 19;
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
    if ((bUI || bRemaining) && (LayoutBefore.IsEmpty() || LayoutBefore != WidgetLayout(Edits))) return 15;
    if (bWorld && (WorldBefore.IsEmpty() || WorldBefore != WorldLayout(Edits))) return 20;
    if (bSave)
    {
        for (auto& Edit : Edits)
            if (!Save(*Edit.Asset)) return 6;
    }
    else
    {
        if ((bUI || bRemaining) && !FFileHelper::SaveStringToFile(LayoutBefore, *LayoutPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) return 16;
        if (bWorld && !FFileHelper::SaveStringToFile(WorldBefore, *WorldLayoutPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) return 21;
        if (!FFileHelper::SaveStringToFile(Plan, *PlanPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) return 7;
    }
    UE_LOG(LogTemp, Display, TEXT("BatchGraph done: %d reviewed, %d changed, %d nodes removed"), Reviewed, Edits.Num(), Total);
    return 0;
}
