#include "OutpostScoreGraphCommandlet.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "EdGraph/EdGraph.h"
#include "WidgetBlueprint.h"
#include "K2Node_FunctionEntry.h"
#include "K2Node_Event.h"
#include "EdGraph/EdGraphPin.h"
#include "Engine/Blueprint.h"
#include "Engine/Level.h"
#include "Engine/LevelScriptBlueprint.h"
#include "Engine/World.h"
#include "K2Node_CallFunction.h"
#include "K2Node_CreateDelegate.h"
#include "Misc/Parse.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{
    FString Clean(FString Value)
    {
        return Value.Replace(TEXT("\t"), TEXT(" ")).Replace(TEXT("\r"), TEXT(" ")).Replace(TEXT("\n"), TEXT(" "));
    }

    bool IsRoot(const UEdGraphNode& Node)
    {
        const FString Class = Node.GetClass()->GetName();
        return Class == TEXT("K2Node_FunctionEntry") || Class == TEXT("K2Node_Event") ||
            Class == TEXT("K2Node_CustomEvent") || Class == TEXT("K2Node_ComponentBoundEvent") ||
            Class == TEXT("K2Node_ActorBoundEvent") || Class.StartsWith(TEXT("K2Node_EnhancedInputAction")) ||
            Class == TEXT("K2Node_InputAction") || Class == TEXT("K2Node_InputKey") ||
            Class == TEXT("K2Node_InputAxisEvent") || Class == TEXT("K2Node_InputTouch");
    }

    bool IsExec(const UEdGraphPin& Pin)
    {
        return Pin.PinType.PinCategory == TEXT("exec");
    }

    FString CallName(const UEdGraphNode& Node)
    {
        if (const auto* Call = Cast<UK2Node_CallFunction>(&Node))
        {
            if (const auto* Function = Call->GetTargetFunction())
                return Function->GetOuter()->GetPathName() + TEXT("::") + Function->GetName();
            return Call->FunctionReference.GetMemberName().ToString();
        }
        return Node.GetClass()->GetName() + TEXT("::") + Clean(Node.GetNodeTitle(ENodeTitleType::ListView).ToString());
    }

    void AddEntry(const FString& Asset, UEdGraph& Graph, UEdGraphNode& Root, UEdGraphPin& Entry, FString& Output)
    {
        TSet<UEdGraphNode*> Seen;
        TArray<UEdGraphNode*> Pending;
        TArray<FString> Steps;
        for (auto* Link : Entry.LinkedTo) Pending.Add(Link->GetOwningNode());
        while (!Pending.IsEmpty())
        {
            UEdGraphNode* Node = Pending.Pop();
            if (!Node || Node == &Root || Seen.Contains(Node)) continue;
            Seen.Add(Node);
            Steps.Add(CallName(*Node));
            for (auto* Pin : Node->Pins)
                if (IsExec(*Pin) && Pin->Direction == EGPD_Output)
                    for (auto* Link : Pin->LinkedTo) Pending.Add(Link->GetOwningNode());
        }
        const FString Section = FString::Printf(TEXT("%s/%s"), *Clean(Root.GetNodeTitle(ENodeTitleType::ListView).ToString()), *Entry.PinName.ToString());
        Output += FString::Printf(TEXT("%s\tEntry\t%s\t%s\t%s\n"), *Asset, *Graph.GetName(), *Section,
            *FString::Join(Steps, TEXT(" | ")));
    }

    void AddBlueprint(const FString& Asset, UBlueprint& BP, FString& Output, bool bFinalAudit)
    {
        Output += FString::Printf(TEXT("%s\t%s\t\t\t%s\n"), *Asset, *BP.GetClass()->GetName(), *GetPathNameSafe(BP.ParentClass));
        if (const auto* Widget = Cast<UWidgetBlueprint>(&BP))
        {
            for (const auto& Binding : Widget->Bindings)
                Output += FString::Printf(TEXT("%s\tBinding\t%s\t%s\t%s\n"), *Asset,
                    *Binding.ObjectName, *Binding.PropertyName.ToString(), *Binding.FunctionName.ToString());
        }
        TArray<UEdGraph*> Graphs;
        BP.GetAllGraphs(Graphs);
        for (UEdGraph* Graph : Graphs)
        {
            Output += FString::Printf(TEXT("%s\tGraph\t%s\t\t%d\n"), *Asset, *Graph->GetName(), Graph->Nodes.Num());
            for (UEdGraphNode* Node : Graph->Nodes)
            {
                if (IsRoot(*Node))
                    for (auto* Pin : Node->Pins)
                        if (Pin->Direction == EGPD_Output && IsExec(*Pin) && !Pin->LinkedTo.IsEmpty())
                            AddEntry(Asset, *Graph, *Node, *Pin, Output);
                const FString NodeId = Node->GetName();
                if (Cast<UK2Node_FunctionEntry>(Node))
                    Output += FString::Printf(TEXT("%s\tFunction\t%s\t%s\t%s\n"), *Asset, *Graph->GetName(),
                        *NodeId, *Clean(Node->GetNodeTitle(ENodeTitleType::ListView).ToString()));
                for (const auto* Pin : Node->Pins)
                {
                    if (Pin->Direction != EGPD_Input) continue;
                    for (const auto* Source : Pin->LinkedTo)
                        Output += FString::Printf(TEXT("%s\t%s\t%s\t%s\t%s\n"), *Asset, IsExec(*Pin) ? TEXT("ExecEdge") : TEXT("DataEdge"), *Graph->GetName(),
                            *NodeId, *Source->GetOwningNode()->GetName());
                }
                if (Node->GetClass()->GetName().Contains(TEXT("Delegate")))
                    Output += FString::Printf(TEXT("%s\tDelegate\t%s\t%s\t%s\n"), *Asset, *Graph->GetName(),
                        *NodeId, *Clean(Node->GetNodeTitle(ENodeTitleType::ListView).ToString()));
                const auto* Call = Cast<UK2Node_CallFunction>(Node);
                if (bFinalAudit)
                {
                    if (Call)
                    {
                        const auto* Target = Call->GetTargetFunction();
                        Output += FString::Printf(TEXT("%s\t%s\t%s\t%s\t%s\n"), *Asset,
                            Target ? TEXT("ResolvedCall") : TEXT("UnresolvedCall"),
                            *Graph->GetName(), *NodeId, *Clean(CallName(*Call)));
                    }
                    if (const auto* Delegate = Cast<UK2Node_CreateDelegate>(Node))
                    {
                        Output += FString::Printf(TEXT("%s\tDelegateMember\t%s\t%s\t%s\n"), *Asset,
                            *Graph->GetName(), *NodeId, *Delegate->GetFunctionName().ToString());
                    }
                    for (const auto* Pin : Node->Pins)
                    {
                        const bool bFunctionName = Pin->PinType.PinCategory == TEXT("string") &&
                            Pin->PinName == TEXT("FunctionName");
                        if (Pin->Direction == EGPD_Input && Pin->LinkedTo.IsEmpty() &&
                            (Pin->PinType.PinCategory == TEXT("name") || bFunctionName) && !Pin->DefaultValue.IsEmpty())
                        {
                            Output += FString::Printf(TEXT("%s\tNameLiteral\t%s\t%s\t%s\n"), *Asset,
                                *Graph->GetName(), *NodeId, *Clean(Pin->DefaultValue));
                        }
                    }
                }
                if (Call && Call->IsNodePure())
                    Output += FString::Printf(TEXT("%s\tPureCall\t%s\t%s\t%s\n"), *Asset, *Graph->GetName(),
                        *NodeId, *Clean(CallName(*Call)));
                FString Label = Call ? Call->FunctionReference.GetMemberName().ToString()
                                    : Node->GetNodeTitle(ENodeTitleType::ListView).ToString();
                if (Call)
                {
                    if (const UFunction* Function = Call->GetTargetFunction())
                        Label = Function->GetOuter()->GetPathName() + TEXT("::") + Label;
                }
                Output += FString::Printf(TEXT("%s\tNode\t%s\t%s\t%s\n"),
                    *Asset, *Graph->GetName(), *Node->GetClass()->GetName(), *Clean(Label));
                Output += FString::Printf(TEXT("%s\tNodeIdentity\t%s\t%s\t%s\n"),
                    *Asset, *Graph->GetName(), *NodeId, *Node->GetClass()->GetName());
            }
        }
    }
}

int32 UOutpostScoreGraphCommandlet::Main(const FString& Params)
{
    const bool bFinalAudit = FParse::Param(*Params, TEXT("Phase31"));
    IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
    Registry.SearchAllAssets(true);
    TArray<FAssetData> Assets;
    Registry.GetAssetsByPath(FName(TEXT("/Game")), Assets, true);
    Assets.Sort([](const FAssetData& A, const FAssetData& B) { return A.PackageName.LexicalLess(B.PackageName); });
    TArray<FString> Cooked;
    if (!FFileHelper::LoadFileToStringArray(Cooked, *(FPaths::ProjectSavedDir() / TEXT("audit_package_seed.txt")))) return 3;
    TSet<FName> CookedPackages;
    for (const auto& Line : Cooked) CookedPackages.Add(FName(*Line));
    TArray<FName> Pending = CookedPackages.Array();
    for (int32 Index = 0; Index < Pending.Num(); ++Index)
    {
        TArray<FName> Dependencies;
        Registry.GetDependencies(Pending[Index], Dependencies);
        for (FName Dependency : Dependencies)
        {
            if (!Dependency.ToString().StartsWith(TEXT("/Game/")) || CookedPackages.Contains(Dependency)) continue;
            CookedPackages.Add(Dependency);
            Pending.Add(Dependency);
        }
    }
    FString Output = TEXT("Asset\tKind\tGraph\tNodeClass\tDetail\n");
    for (const FAssetData& Asset : Assets)
    {
        FString Package = Asset.PackageName.ToString();
        const FString Kind = Asset.AssetClassPath.GetAssetName().ToString();
        const bool bInRuntimeClosure = CookedPackages.Contains(Asset.PackageName);
        if (Kind.EndsWith(TEXT("Blueprint")) || Kind == TEXT("World"))
        {
            Output += FString::Printf(TEXT("%s\tRegistryAsset\t\t%s\t%s\n"),
                *Package, *Kind, bInRuntimeClosure ? TEXT("InClosure") : TEXT("OutsideClosure"));
            if (bInRuntimeClosure)
            {
                TArray<FName> Referencers;
                Registry.GetReferencers(Asset.PackageName, Referencers);
                Referencers.Sort(FNameLexicalLess());
                for (FName Referencer : Referencers)
                    if (Referencer.ToString().StartsWith(TEXT("/Game/")))
                        Output += FString::Printf(TEXT("%s\tReferencer\t\t%s\t%s\n"), *Package,
                            CookedPackages.Contains(Referencer) ? TEXT("InClosure") : TEXT("OutsideClosure"), *Referencer.ToString());
            }
        }
        if (!bInRuntimeClosure) continue;
        Output += FString::Printf(TEXT("%s\tPackage\t\t%s\t\n"), *Package, *Kind);
        if (Kind.EndsWith(TEXT("Blueprint")))
        {
            if (auto* BP = Cast<UBlueprint>(Asset.GetAsset())) AddBlueprint(Package, *BP, Output, bFinalAudit);
            else Output += FString::Printf(TEXT("%s\tRegistryOnly\t\t\t%s\n"), *Package, *Kind);
        }
        else if (Kind == TEXT("World") && Package.StartsWith(TEXT("/Game/Maps/")))
        {
            if (const auto* World = Cast<UWorld>(Asset.GetAsset()); World && World->PersistentLevel)
            {
                if (auto* BP = World->PersistentLevel->GetLevelScriptBlueprint(true)) AddBlueprint(Package, *BP, Output, bFinalAudit);
                else Output += FString::Printf(TEXT("%s\tNoLevelBlueprint\t\t\t\n"), *Package);
            }
            else Output += FString::Printf(TEXT("%s\tUnreadMap\t\t\t\n"), *Package);
        }
        else if (Kind == TEXT("AnimSequence") || Kind == TEXT("AnimMontage") || Kind == TEXT("AnimComposite"))
        {
            if (const auto* Animation = Cast<UAnimSequenceBase>(Asset.GetAsset()))
            {
                for (const FAnimNotifyEvent& Event : Animation->Notifies)
                {
                    const UObject* Notify = Event.Notify ? static_cast<UObject*>(Event.Notify.Get()) : Event.NotifyStateClass.Get();
                    Output += FString::Printf(TEXT("%s\tNotify\t\t%s\t%s\n"), *Package,
                       Notify ? *Notify->GetClass()->GetPathName() : TEXT("Named"), *Event.NotifyName.ToString());
                }
            }
        }
    }
    return FFileHelper::SaveStringToFile(Output, *(FPaths::ProjectSavedDir() / TEXT("blueprint_audit.tsv")),
        FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM) ? 0 : 1;
}
