#pragma once

#include "AIController.h"
#include "BehaviorTree/Decorators/BTDecorator_BlueprintBase.h"
#include "BehaviorTree/Services/BTService_BlueprintBase.h"
#include "BehaviorTree/Tasks/BTTask_BlueprintBase.h"
#include "GameFramework/Character.h"
#include "OutpostDrone.generated.h"

class UAnimMontage;
class UBehaviorTree;

UCLASS()
class DEFENCESURVIVAL_API AOutpostDrone : public ACharacter
{
    GENERATED_BODY()

public:
    UPROPERTY(EditDefaultsOnly, Category = "Drone")
    TObjectPtr<UAnimMontage> AttackMontage;

    UFUNCTION(BlueprintCallable, Category = "Drone")
    void InitializeNativeDrone();

    UFUNCTION(BlueprintCallable, Category = "Drone")
    void AddNativeTarget(AActor* Target);

    UFUNCTION(BlueprintCallable, Category = "Drone")
    void RemoveNativeTarget(AActor* Target);

    UFUNCTION(BlueprintCallable, Category = "Drone")
    void AttackNativeTarget(AActor* Target);

    UFUNCTION(BlueprintCallable, Category = "Drone")
    void FireNativeDrone();

    AActor* FindNearestNativeTarget();

protected:
    virtual void BeginPlay() override;

private:
    UFUNCTION()
    void OnTargetBeginOverlap(UPrimitiveComponent* Component, AActor* Target, UPrimitiveComponent* OtherComponent,
        int32 OtherBodyIndex, bool bFromSweep, const FHitResult& Sweep);
    UFUNCTION()
    void OnTargetEndOverlap(UPrimitiveComponent* Component, AActor* Target, UPrimitiveComponent* OtherComponent,
        int32 OtherBodyIndex);
};

UCLASS()
class DEFENCESURVIVAL_API AOutpostDroneController : public AAIController
{
    GENERATED_BODY()

public:
    UPROPERTY(EditDefaultsOnly, Category = "Drone")
    TObjectPtr<UBehaviorTree> DroneBehavior;

    UFUNCTION(BlueprintCallable, Category = "Drone")
    void RunNativeDroneBehavior();

protected:
    virtual void OnPossess(APawn* InPawn) override;
};

UCLASS()
class DEFENCESURVIVAL_API UOutpostDroneTargetService : public UBTService_BlueprintBase
{
    GENERATED_BODY()

public:
    UOutpostDroneTargetService(const FObjectInitializer& ObjectInitializer);

    UFUNCTION(BlueprintCallable, Category = "Drone")
    void UpdateNativeTarget(AAIController* Controller, APawn* Pawn);

protected:
    virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
};

UCLASS()
class DEFENCESURVIVAL_API UOutpostDroneRangeDecorator : public UBTDecorator_BlueprintBase
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintPure, Category = "Drone")
    bool IsNativeTargetOutsideRange(AAIController* Controller) const;

protected:
    virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;
};

UCLASS()
class DEFENCESURVIVAL_API UOutpostDroneFlyTask : public UBTTask_BlueprintBase
{
    GENERATED_BODY()

public:
    UOutpostDroneFlyTask(const FObjectInitializer& ObjectInitializer);

    UFUNCTION(BlueprintCallable, Category = "Drone")
    void FlyNativeDrone(AAIController* Controller, APawn* Pawn, float DeltaSeconds);

protected:
    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
    virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
};

UCLASS()
class DEFENCESURVIVAL_API UOutpostDroneAttackTask : public UBTTask_BlueprintBase
{
    GENERATED_BODY()

public:
    UOutpostDroneAttackTask(const FObjectInitializer& ObjectInitializer);

    UFUNCTION(BlueprintCallable, Category = "Drone")
    void AttackWithNativeDrone(APawn* Pawn, float DeltaSeconds);

protected:
    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
    virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
};
