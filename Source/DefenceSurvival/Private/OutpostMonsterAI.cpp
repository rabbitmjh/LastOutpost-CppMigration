#include "OutpostMonsterAI.h"

#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "OutpostBlueprintInterop.h"
#include "OutpostMonster.h"

namespace
{
using namespace OutpostBlueprint;

FName MonsterBlackboardKey(const UObject* Node, FName FieldName)
{
    const auto* Field = FindFProperty<FStructProperty>(Node->GetClass(), FieldName);
    return Field && Field->Struct == FBlackboardKeySelector::StaticStruct()
        ? Field->ContainerPtrToValuePtr<FBlackboardKeySelector>(Node)->SelectedKeyName : NAME_None;
}
}

void AOutpostMonsterAI::StartNativeBehavior(APawn* ControlledMonster)
{
    if (auto* Tree = Object<UBehaviorTree>(ControlledMonster, TEXT("BehaviorTree"))) RunBehaviorTree(Tree);
}

void UOutpostMonsterTargetService::UpdateNativeMonsterTarget(AAIController* Controller, APawn* Pawn)
{
    auto* Monster = Cast<AOutpostMonster>(Pawn);
    auto* Board = Controller ? Controller->GetBlackboardComponent() : nullptr;
    if (!Monster || !Board) return;

    auto* Target = Monster->FindNativeMonsterTarget();
    const FName TargetKey = MonsterBlackboardKey(this, TEXT("KeyTargetActor"));
    Board->SetValueAsObject(TargetKey, Target);
    SetObject(Monster, TEXT("TargetActor"), Target);
    if (!Target) return;
    Board->SetValueAsFloat(MonsterBlackboardKey(this, TEXT("KeyDistance")), Monster->GetDistanceTo(Target));
    Board->SetValueAsFloat(MonsterBlackboardKey(this, TEXT("KeyAttackRange")), Number(Monster, TEXT("AttackRange")));
}

bool UOutpostMonsterRangeDecorator::IsNativeMonsterInRange(AAIController* Controller, APawn* Pawn) const
{
    const auto* Monster = Cast<AOutpostMonster>(Pawn);
    const auto* Board = Controller ? Controller->GetBlackboardComponent() : nullptr;
    const auto* Target = Board ? Cast<AActor>(Board->GetValueAsObject(MonsterBlackboardKey(this, TEXT("KeyTargetActor")))) : nullptr;
    return Monster && IsValid(Target) && Monster->GetDistanceTo(Target) <= Number(Monster, TEXT("AttackRange"));
}

void UOutpostMonsterAttackTask::StartNativeMonsterAttack(APawn* Pawn)
{
    auto* Monster = Cast<AOutpostMonster>(Pawn);
    const bool bCanAttack = IsValid(Monster) && Flag(Monster, TEXT("bCanAttack"));
    if (bCanAttack) Monster->StartNativeAttack(NAME_None);
    FinishExecute(bCanAttack);
}
