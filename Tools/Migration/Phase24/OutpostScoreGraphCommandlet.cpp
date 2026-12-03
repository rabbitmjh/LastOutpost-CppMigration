#include "OutpostScoreGraphCommandlet.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Curves/CurveFloat.h"
#include "EdGraph/EdGraph.h"
#include "Engine/Blueprint.h"
#include "Engine/Level.h"
#include "Engine/LevelScriptBlueprint.h"
#include "Engine/TimelineTemplate.h"
#include "Engine/World.h"
#include "K2Node_Timeline.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "OutpostPlayerCharacter.h"
#include "UObject/SavePackage.h"

namespace
{
bool Save(UObject& Object)
{
    UPackage* Package = Object.GetOutermost();
    const FString Filename = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    return UPackage::SavePackage(Package, &Object, *Filename, Args);
}

bool Compile(UBlueprint& Blueprint)
{
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(&Blueprint);
    FKismetEditorUtilities::CompileBlueprint(&Blueprint);
    return Blueprint.Status != BS_Error;
}

UCurveFloat* CreateCurve(const UTimelineTemplate& Timeline, const TCHAR* Name, float& Duration)
{
    if (Timeline.FloatTracks.Num() != 1 || Timeline.EventTracks.Num() || Timeline.VectorTracks.Num() ||
        Timeline.LinearColorTracks.Num() || Timeline.bAutoPlay || Timeline.bLoop || Timeline.bIgnoreTimeDilation)
        return nullptr;
    const auto& Track = Timeline.FloatTracks[0];
    const auto* Source = Track.CurveFloat.Get();
    if (!Source || Track.GetTrackName() != TEXT("arm")) return nullptr;

    float MinTime = 0;
    float MaxTime = 0;
    Source->FloatCurve.GetTimeRange(MinTime, MaxTime);
    Duration = Timeline.LengthMode == TL_LastKeyFrame ? MaxTime : Timeline.TimelineLength;
    if (Duration <= 0) return nullptr;

    auto* Package = CreatePackage(*FString::Printf(TEXT("/Game/Blueprints/Player/Curves/%s"), Name));
    auto* Curve = NewObject<UCurveFloat>(Package, FName(Name), RF_Public | RF_Standalone);
    Curve->FloatCurve = Source->FloatCurve;
    UE_LOG(LogTemp, Display, TEXT("Phase24 curve %s: %.6fs, %d keys, %.3f to %.3f"), Name, Duration,
        Curve->FloatCurve.GetNumKeys(), Curve->FloatCurve.Eval(0), Curve->FloatCurve.Eval(Duration));
    return Curve;
}

bool CheckLegacyConsumers(UBlueprint& Monster, UBlueprint& Wave)
{
    auto& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
    Registry.SearchAllAssets(true);
    TSet<FName> Packages;
    for (FName Owner : {Monster.GetOutermost()->GetFName(), Wave.GetOutermost()->GetFName()})
    {
        TArray<FName> References;
        Registry.GetReferencers(Owner, References);
        for (FName Reference : References)
            if (Reference.ToString().StartsWith(TEXT("/Game/"))) Packages.Add(Reference);
    }

    int32 Bindings = 0;
    for (FName Package : Packages)
    {
        TArray<FAssetData> Assets;
        if (!Registry.GetAssetsByPackageName(Package, Assets)) return false;
        for (const auto& Asset : Assets)
        {
            auto* Object = Asset.GetAsset();
            if (!Object) return false;
            auto* Blueprint = Cast<UBlueprint>(Object);
            if (auto* World = Cast<UWorld>(Object); World && World->PersistentLevel)
                Blueprint = World->PersistentLevel->GetLevelScriptBlueprint(true);
            if (Object->IsA<UWorld>() && !Blueprint)
                UE_LOG(LogTemp, Display, TEXT("Phase24 no level script in %s"), *Package.ToString());
            if (!Blueprint) continue;
            UE_LOG(LogTemp, Display, TEXT("Phase24 scanned %s"), *Package.ToString());
            TArray<UEdGraph*> Graphs;
            Blueprint->GetAllGraphs(Graphs);
            for (auto* Graph : Graphs)
                for (const UEdGraphNode* Node : Graph->Nodes)
                {
                    const FString Title = Node->GetNodeTitle(ENodeTitleType::ListView).ToString();
                    if (!Title.Contains(TEXT("OnMonsterDied")) && !Title.Contains(TEXT("On Monster Died"))) continue;
                    UE_LOG(LogTemp, Display, TEXT("Phase24 legacy death node %s.%s.%s: %s"),
                        *Blueprint->GetName(), *Graph->GetName(), *Node->GetName(), *Title);
                    if (Blueprint != &Wave ||
                        (Node->GetFName() != TEXT("K2Node_ClearDelegate_0") && Node->GetFName() != TEXT("K2Node_AddDelegate_0")))
                        return false;
                    ++Bindings;
                }
        }
    }
    return Bindings == 2;
}

bool RemoveApprovedNodes(UBlueprint& Blueprint, TConstArrayView<FName> Names)
{
    TArray<UEdGraphNode*> Removed;
    for (const UEdGraph* Graph : Blueprint.UbergraphPages)
        if (Graph->GetFName() == TEXT("EventGraph"))
            for (UEdGraphNode* Node : Graph->Nodes)
                if (Names.Contains(Node->GetFName())) Removed.Add(Node);
    if (Removed.Num() != Names.Num()) return false;
    for (auto* Node : Removed)
    {
        UE_LOG(LogTemp, Display, TEXT("Phase24 remove %s.%s"), *Blueprint.GetName(), *Node->GetName());
        FBlueprintEditorUtils::RemoveNode(&Blueprint, Node, true);
    }
    return Compile(Blueprint);
}
}

int32 UOutpostScoreGraphCommandlet::Main(const FString& Params)
{
    auto* Player = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Blueprints/Player/BP_Character.BP_Character"));
    auto* Monster = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Blueprints/Monsters/BP_MonsterBase.BP_MonsterBase"));
    auto* Wave = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Blueprints/Wave/BP_WaveManager.BP_WaveManager"));
    if (!Player || !Monster || !Wave || !CheckLegacyConsumers(*Monster, *Wave)) return 1;

    if (Params.Contains(TEXT("Phase24Remove")))
    {
        auto* Defaults = CastChecked<AOutpostPlayerCharacter>(Player->GeneratedClass->GetDefaultObject());
        if (!Defaults->CrouchHeightCurve || !Defaults->StandHeightCurve) return 2;
        const FName PlayerNodes[] = {TEXT("K2Node_Timeline_0"), TEXT("K2Node_Timeline_30")};
        const FName MonsterNodes[] = {TEXT("K2Node_CallDelegate_0")};
        const FName WaveNodes[] = {TEXT("K2Node_ClearDelegate_0"), TEXT("K2Node_AddDelegate_0")};
        if (!RemoveApprovedNodes(*Player, PlayerNodes) || !RemoveApprovedNodes(*Wave, WaveNodes) ||
            !RemoveApprovedNodes(*Monster, MonsterNodes) || Player->FindTimelineTemplateByVariableName(TEXT("crouch")) ||
            Player->FindTimelineTemplateByVariableName(TEXT("stand"))) return 3;
        UEdGraph* Signature = nullptr;
        for (UEdGraph* Graph : Monster->DelegateSignatureGraphs)
            if (Graph->GetFName() == TEXT("OnMonsterDied")) Signature = Graph;
        if (!Signature) return 8;
        FBlueprintEditorUtils::RemoveMemberVariable(Monster, TEXT("OnMonsterDied"));
        if (Monster->DelegateSignatureGraphs.Contains(Signature))
            FBlueprintEditorUtils::RemoveGraph(Monster, Signature);
        if (!Compile(*Monster) || !Compile(*Wave)) return 9;
        UE_LOG(LogTemp, Display, TEXT("Phase24 removed BP_MonsterBase.OnMonsterDied signature"));
        if (Params.Contains(TEXT("Phase24Save")) && (!Save(*Player) || !Save(*Monster) || !Save(*Wave))) return 4;
        return 0;
    }

    const auto* CrouchTimeline = Player->FindTimelineTemplateByVariableName(TEXT("crouch"));
    const auto* StandTimeline = Player->FindTimelineTemplateByVariableName(TEXT("stand"));
    if (!CrouchTimeline || !StandTimeline) return 5;
    float CrouchDuration = 0;
    float StandDuration = 0;
    auto* Crouch = CreateCurve(*CrouchTimeline, TEXT("CrouchHeight"), CrouchDuration);
    auto* Stand = CreateCurve(*StandTimeline, TEXT("StandHeight"), StandDuration);
    if (!Crouch || !Stand) return 6;
    auto* Defaults = CastChecked<AOutpostPlayerCharacter>(Player->GeneratedClass->GetDefaultObject());
    Defaults->CrouchHeightCurve = Crouch;
    Defaults->StandHeightCurve = Stand;
    Defaults->CrouchHeightDuration = CrouchDuration;
    Defaults->StandHeightDuration = StandDuration;
    if (Params.Contains(TEXT("Phase24Save")) && (!Save(*Crouch) || !Save(*Stand) || !Save(*Player))) return 7;
    return 0;
}
