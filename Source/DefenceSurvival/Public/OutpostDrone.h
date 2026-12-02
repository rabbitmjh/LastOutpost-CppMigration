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
};

UCLASS()
class DEFENCESURVIVAL_API UOutpostDroneTargetService : public UBTService_BlueprintBase
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Drone")
    void UpdateNativeTarget(AAIController* Controller, APawn* Pawn);
};

UCLASS()
class DEFENCESURVIVAL_API UOutpostDroneRangeDecorator : public UBTDecorator_BlueprintBase
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintPure, Category = "Drone")
    bool IsNativeTargetOutsideRange(AAIController* Controller) const;
};

UCLASS()
class DEFENCESURVIVAL_API UOutpostDroneFlyTask : public UBTTask_BlueprintBase
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Drone")
    void FlyNativeDrone(AAIController* Controller, APawn* Pawn, float DeltaSeconds);
};

UCLASS()
class DEFENCESURVIVAL_API UOutpostDroneAttackTask : public UBTTask_BlueprintBase
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Drone")
    void AttackWithNativeDrone(APawn* Pawn, float DeltaSeconds);
};
