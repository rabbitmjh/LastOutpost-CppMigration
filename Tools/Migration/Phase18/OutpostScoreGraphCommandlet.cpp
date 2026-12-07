#include "OutpostScoreGraphCommandlet.h"

#include "Animation/AnimInstance.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphPin.h"
#include "Engine/Blueprint.h"
#include "InputAction.h"
#include "K2Node_ComponentBoundEvent.h"
#include "K2Node_Event.h"
#include "K2Node_FunctionEntry.h"
#include "K2Node_Timeline.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "OutpostPlayerCharacter.h"
#include "OutpostTouchControls.h"
#include "UObject/SavePackage.h"
#include "WidgetBlueprint.h"

namespace
{
UBlueprint* Load(const TCHAR* Path)
{
    const FString Name = FPaths::GetCleanFilename(Path);
    return LoadObject<UBlueprint>(nullptr, *(FString(TEXT("/Game/")) + Path + TEXT(".") + Name));
}

bool Compile(UBlueprint& BP)
{
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(&BP);
    FKismetEditorUtilities::CompileBlueprint(&BP);
    return BP.Status != BS_Error;
}

bool Save(UBlueprint& BP)
{
    auto* Package = BP.GetOutermost();
    const FString Path = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    return UPackage::SavePackage(Package, &BP, *Path, Args);
}

void DumpTouch(UBlueprint& BP, FString& Report)
{
    TArray<UEdGraph*> Graphs;
    BP.GetAllGraphs(Graphs);
    for (const auto* Graph : Graphs)
    {
        Report += BP.GetName() + TEXT("/") + Graph->GetName() + TEXT("\n");
        for (const UEdGraphNode* Node : Graph->Nodes)
        {
            Report += Node->GetName() + TEXT(" ") + Node->GetNodeTitle(ENodeTitleType::ListView).ToString() + TEXT("\n");
            for (const auto* Pin : Node->Pins)
            {
                Report += TEXT("  ") + Pin->PinName.ToString() + TEXT(" = ") + Pin->GetDefaultAsString();
                for (const auto* Link : Pin->LinkedTo)
                    Report += TEXT(" ") + Link->GetOwningNode()->GetName() + TEXT(".") + Link->PinName.ToString();
                Report += TEXT("\n");
            }
        }
    }
    const auto* CDO = BP.GeneratedClass->GetDefaultObject();
    for (TFieldIterator<FProperty> Field(BP.GeneratedClass, EFieldIterationFlags::None); Field; ++Field)
    {
        FString Value;
        Field->ExportText_InContainer(0, Value, CDO, CDO, const_cast<UObject*>(CDO), PPF_None);
        Report += Field->GetName() + TEXT(" ") + Field->GetCPPType() + TEXT(" = ") + Value + TEXT("\n");
    }
}

void Disconnect(UEdGraphNode& Node, FName PinName)
{
    if (auto* Pin = Node.FindPin(PinName, EGPD_Output); Pin && !Pin->LinkedTo.IsEmpty())
    {
        UE_LOG(LogTemp, Display, TEXT("Disconnect %s.%s.%s"), *Node.GetGraph()->GetOuter()->GetName(),
            *Node.GetName(), *PinName.ToString());
        Node.GetSchema()->BreakPinLinks(*Pin, true);
    }
}

bool ReparentTouch(UWidgetBlueprint& BP, UClass* Parent)
{
    for (UEdGraph* Graph : BP.UbergraphPages)
    {
        for (UEdGraphNode* Node : Graph->Nodes)
        {
            const auto* Event = Cast<UK2Node_Event>(Node);
            if (!Event) continue;
            const FName Name = Event->GetFunctionName();
            if (Name == TEXT("Construct") || Name == TEXT("PreConstruct") || Name == TEXT("Tick") ||
                Node->IsA<UK2Node_ComponentBoundEvent>())
                Disconnect(*Node, TEXT("then"));
        }
    }
    BP.ParentClass = Parent;
    return Compile(BP);
}

bool DisconnectPlayerEntries(UBlueprint& BP)
{
    const FName Legacy[] = {TEXT("initializePlayer"), TEXT("SelectWeapon"), TEXT("DeltaYaw"),
        TEXT("Rotate_TheActor"), TEXT("SwitchPlayerCamera"), TEXT("Leaning"), TEXT("DropDuplicatedWeapons"),
        TEXT("UserConstructionScript")};
    TArray<UEdGraph*> Graphs;
    BP.GetAllGraphs(Graphs);
    for (auto* Graph : Graphs)
    {
        for (UEdGraphNode* Node : Graph->Nodes)
        {
            if (const auto* Event = Cast<UK2Node_Event>(Node))
            {
                const auto Name = Event->GetFunctionName();
                if (Name == TEXT("ReceiveBeginPlay") || Name == TEXT("ReceiveTick"))
                    Disconnect(*Node, TEXT("then"));
            }
            else if (Node->GetClass()->GetName() == TEXT("K2Node_EnhancedInputAction"))
            {
                Disconnect(*Node, TEXT("Started"));
                Disconnect(*Node, TEXT("Completed"));
            }
            else if (auto* Timeline = Cast<UK2Node_Timeline>(Node))
                Disconnect(*Timeline, TEXT("Update"));
            else if (Node->IsA<UK2Node_FunctionEntry>() && TConstArrayView<FName>(Legacy).Contains(Graph->GetFName()))
            {
                // A pure function has a result data expression even when its exec link is absent.
                // Keep the function body intact for any asset still referencing it.
                if (Graph->GetFName() != TEXT("DeltaYaw")) Disconnect(*Node, TEXT("then"));
            }
        }
    }
    return Compile(BP);
}
}

int32 UOutpostScoreGraphCommandlet::Main(const FString& Params)
{
    auto* Player = Load(TEXT("Blueprints/Player/BP_Character"));
    auto* Stick = Cast<UWidgetBlueprint>(Load(TEXT("Inputs/Touch/UI_Thumbstick")));
    auto* Touch = Cast<UWidgetBlueprint>(Load(TEXT("Inputs/Touch/UI_TouchSimple")));
    if (!Player || !Stick || !Touch) return 1;
    if (Params.Contains(TEXT("Inspect")))
    {
        FString Report;
        DumpTouch(*Stick, Report);
        DumpTouch(*Touch, Report);
        return FFileHelper::SaveStringToFile(Report, *(FPaths::ProjectSavedDir() / TEXT("Phase18TouchBefore.txt")),
            FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM) ? 0 : 2;
    }
    if (!DisconnectPlayerEntries(*Player) || !ReparentTouch(*Stick, UOutpostThumbstick::StaticClass()) ||
        !ReparentTouch(*Touch, UOutpostTouchControls::StaticClass())) return 3;

    auto* Defaults = CastChecked<AOutpostPlayerCharacter>(Player->GeneratedClass->GetDefaultObject());
    Defaults->UnarmedAnimationClass = LoadClass<UAnimInstance>(nullptr,
        TEXT("/Game/Animation/Player/Unarmed/ABP_Unarmed_Player.ABP_Unarmed_Player_C"));
    Defaults->RadialBlurMaterial = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/M4A1/Materials/MI_RadialBlur_Inst.MI_RadialBlur_Inst"));
    if (!Defaults->UnarmedAnimationClass || !Defaults->RadialBlurMaterial) return 4;
    const TCHAR* Actions[] = {TEXT("IA_ShootBullet"), TEXT("IA_PickUp"), TEXT("IA_ReloadingWeapon"),
        TEXT("IA_SelectFirstWeapon"), TEXT("IA_SelectSecondWeapon"), TEXT("IA_SelectThirdWeapon"),
        TEXT("IA_SelectGrenade"), TEXT("IA_AirStrike"), TEXT("IA_Popup")};
    for (const auto* Name : Actions)
    {
        const FString Path = FString::Printf(TEXT("/Game/Inputs/Actions/%s.%s"), Name, Name);
        auto* Action = LoadObject<UInputAction>(nullptr, *Path);
        if (!Action) return 5;
        Defaults->NativeActions.Add(Name, Action);
    }

    if (!Params.Contains(TEXT("ApplyMigration"))) return 0;
    return Save(*Player) && Save(*Stick) && Save(*Touch) ? 0 : 6;
}
