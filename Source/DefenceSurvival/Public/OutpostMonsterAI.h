#pragma once

#include "AIController.h"
#include "BehaviorTree/Decorators/BTDecorator_BlueprintBase.h"
#include "BehaviorTree/Services/BTService_BlueprintBase.h"
#include "BehaviorTree/Tasks/BTTask_BlueprintBase.h"
#include "OutpostMonsterAI.generated.h"

UCLASS()
class DEFENCESURVIVAL_API AOutpostMonsterAI : public AAIController
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Monster")
    void StartNativeBehavior(APawn* ControlledMonster);

protected:
    virtual void OnPossess(APawn* InPawn) override;
};

UCLASS()
class DEFENCESURVIVAL_API UOutpostMonsterTargetService : public UBTService_BlueprintBase
{
    GENERATED_BODY()

public:
    UOutpostMonsterTargetService(const FObjectInitializer& ObjectInitializer);

    UFUNCTION(BlueprintCallable, Category = "Monster")
    void UpdateNativeMonsterTarget(AAIController* Controller, APawn* Pawn);

protected:
    virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
};

UCLASS()
class DEFENCESURVIVAL_API UOutpostMonsterRangeDecorator : public UBTDecorator_BlueprintBase
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintPure, Category = "Monster")
    bool IsNativeMonsterInRange(AAIController* Controller, APawn* Pawn) const;

protected:
    virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;
};

UCLASS()
class DEFENCESURVIVAL_API UOutpostMonsterAttackTask : public UBTTask_BlueprintBase
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Monster")
    void StartNativeMonsterAttack(APawn* Pawn);

protected:
    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
};
