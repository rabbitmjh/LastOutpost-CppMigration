#include "OutpostDrone.h"
#include "Components/SphereComponent.h"
#include "BehaviorTree/BehaviorTreeComponent.h"

#include "Animation/AnimMontage.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "OutpostBlueprintInterop.h"
#include "Sound/SoundBase.h"

namespace
{
using namespace OutpostBlueprint;

FName BlackboardKey(const UObject* Node, FName FieldName)
{
    const auto* Field = FindFProperty<FStructProperty>(Node->GetClass(), FieldName);
    return Field && Field->Struct == FBlackboardKeySelector::StaticStruct()
        ? Field->ContainerPtrToValuePtr<FBlackboardKeySelector>(Node)->SelectedKeyName : NAME_None;
}

struct FDroneTargets
{
    explicit FDroneTargets(AOutpostDrone& Drone)
        : Property(FindFProperty<FArrayProperty>(Drone.GetClass(), TEXT("InRangeMonster"))),
          Item(Property ? CastField<FObjectPropertyBase>(Property->Inner) : nullptr),
          Array(Property, Property ? Property->ContainerPtrToValuePtr<void>(&Drone) : nullptr)
    {
    }

    int32 Find(const AActor* Target)
    {
        for (int32 Index = 0; Index < Array.Num(); ++Index)
            if (Item->GetObjectPropertyValue(Array.GetRawPtr(Index)) == Target) return Index;
        return INDEX_NONE;
    }

    const FArrayProperty* Property;
    const FObjectPropertyBase* Item;
    FScriptArrayHelper Array;
};
}

void AOutpostDrone::BeginPlay()
{
    Super::BeginPlay();
    InitializeNativeDrone();
    if (auto* Sphere = Object<USphereComponent>(this, TEXT("Sphere")))
    {
        Sphere->OnComponentBeginOverlap.AddUniqueDynamic(this, &AOutpostDrone::OnTargetBeginOverlap);
        Sphere->OnComponentEndOverlap.AddUniqueDynamic(this, &AOutpostDrone::OnTargetEndOverlap);
        TArray<AActor*> Overlapping;
        Sphere->GetOverlappingActors(Overlapping);
        for (auto* Target : Overlapping) AddNativeTarget(Target);
    }
}

void AOutpostDrone::OnTargetBeginOverlap(UPrimitiveComponent*, AActor* Target, UPrimitiveComponent*, int32, bool, const FHitResult&)
{
    AddNativeTarget(Target);
}

void AOutpostDrone::OnTargetEndOverlap(UPrimitiveComponent*, AActor* Target, UPrimitiveComponent*, int32)
{
    RemoveNativeTarget(Target);
}

void AOutpostDrone::InitializeNativeDrone()
{
    SetObject(this, TEXT("TargetActor"), UGameplayStatics::GetPlayerCharacter(this, 0));
    GetCharacterMovement()->SetMovementMode(MOVE_Flying);
}

void AOutpostDrone::AddNativeTarget(AActor* Target)
{
    if (!IsValid(Target) || !FindFProperty<FArrayProperty>(GetClass(), TEXT("InRangeMonster"))) return;
    FDroneTargets Targets(*this);
    if (!Targets.Item || !Target->IsA(Targets.Item->PropertyClass)) return;
    if (Targets.Find(Target) == INDEX_NONE)
        Targets.Item->SetObjectPropertyValue(Targets.Array.GetRawPtr(Targets.Array.AddValue()), Target);
    Write<FBoolProperty>(this, TEXT("bHasAttackTarget"), true);
}

void AOutpostDrone::RemoveNativeTarget(AActor* Target)
{
    if (!Target || !FindFProperty<FArrayProperty>(GetClass(), TEXT("InRangeMonster"))) return;
    FDroneTargets Targets(*this);
    if (!Targets.Item) return;
    const int32 Index = Targets.Find(Target);
    if (Index != INDEX_NONE) Targets.Array.RemoveValues(Index);
    Write<FBoolProperty>(this, TEXT("bHasAttackTarget"), Targets.Array.Num() != 0);
}

AActor* AOutpostDrone::FindNearestNativeTarget()
{
    if (!FindFProperty<FArrayProperty>(GetClass(), TEXT("InRangeMonster"))) return nullptr;
    FDroneTargets Targets(*this);
    if (!Targets.Item) return nullptr;

    AActor* Nearest = nullptr;
    double NearestDistance = TNumericLimits<double>::Max();
    for (int32 Index = Targets.Array.Num() - 1; Index >= 0; --Index)
    {
        auto* Target = Cast<AActor>(Targets.Item->GetObjectPropertyValue(Targets.Array.GetRawPtr(Index)));
        if (!IsValid(Target) || Flag(Target, TEXT("bIsDead")))
        {
            Targets.Array.RemoveValues(Index);
            continue;
        }
        const double Distance = FVector::DistSquared(GetActorLocation(), Target->GetActorLocation());
        if (Distance < NearestDistance)
        {
            Nearest = Target;
            NearestDistance = Distance;
        }
    }
    Write<FBoolProperty>(this, TEXT("bHasAttackTarget"), Nearest != nullptr);
    return Nearest;
}

void AOutpostDrone::AttackNativeTarget(AActor* Target)
{
    if (!IsValid(Target) || !AttackMontage) return;
    SetObject(this, TEXT("AttackTarget"), Target);
    PlayAnimMontage(AttackMontage);
}

void AOutpostDrone::FireNativeDrone()
{
    auto* Target = Object<AActor>(this, TEXT("AttackTarget"));
    if (!IsValid(Target)) return;
    constexpr TCHAR Muzzle[] = TEXT("MuzzleSocket");
    const FTransform Socket = GetMesh()->GetSocketTransform(Muzzle);
    if (auto* Effect = Object<UNiagaraSystem>(this, TEXT("MuzzleFlashEffect")))
        UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Effect, Socket.GetLocation(), Socket.Rotator());
    if (auto* Sound = Object<USoundBase>(this, TEXT("FireSound")))
        UGameplayStatics::SpawnSoundAttached(Sound, GetMesh(), Muzzle, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, false, 0.5f);
    UGameplayStatics::ApplyDamage(Target, Number(this, TEXT("Damage")), GetController(), this, nullptr);
}

void AOutpostDroneController::OnPossess(APawn* InPawn)
{
    Super::OnPossess(InPawn);
    RunNativeDroneBehavior();
}

void AOutpostDroneController::RunNativeDroneBehavior()
{
    if (DroneBehavior) RunBehaviorTree(DroneBehavior);
}

UOutpostDroneTargetService::UOutpostDroneTargetService(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    bNotifyTick = true;
}

void UOutpostDroneTargetService::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
    Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);
    if (auto* Controller = OwnerComp.GetAIOwner()) UpdateNativeTarget(Controller, Controller->GetPawn());
}

void UOutpostDroneTargetService::UpdateNativeTarget(AAIController* Controller, APawn* Pawn)
{
    auto* Drone = Cast<AOutpostDrone>(Pawn);
    auto* Board = Controller ? Controller->GetBlackboardComponent() : nullptr;
    if (!Drone || !Board) return;

    auto* Target = UGameplayStatics::GetPlayerCharacter(Drone, 0);
    Board->SetValueAsObject(BlackboardKey(this, TEXT("KeyTargetActor")), Target);
    if (!Target) return;
    const FVector Location = Target->GetActorLocation() + FVector(0, 0, Number(this, TEXT("Zup")));
    Board->SetValueAsVector(BlackboardKey(this, TEXT("KeyTargetLocation")), Location);
    Board->SetValueAsFloat(BlackboardKey(this, TEXT("KeyDistance")), FVector::Dist(Drone->GetActorLocation(), Location));
    Board->SetValueAsFloat(BlackboardKey(this, TEXT("KeyRange")), Number(Drone, TEXT("Range")));
    Board->SetValueAsBool(BlackboardKey(this, TEXT("KeyAttackMode")), Flag(Drone, TEXT("bAttackMode")));
    Board->SetValueAsBool(BlackboardKey(this, TEXT("KeyFolowMode")), Flag(Drone, TEXT("bFollowMode")));
    Board->SetValueAsBool(BlackboardKey(this, TEXT("KeyHasAttackTarget")), Flag(Drone, TEXT("bHasAttackTarget")));
}

bool UOutpostDroneRangeDecorator::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8*) const
{
    return IsNativeTargetOutsideRange(OwnerComp.GetAIOwner());
}

bool UOutpostDroneRangeDecorator::IsNativeTargetOutsideRange(AAIController* Controller) const
{
    const auto* Board = Controller ? Controller->GetBlackboardComponent() : nullptr;
    return Board && Board->GetValueAsFloat(BlackboardKey(this, TEXT("Key Distance"))) >
        Board->GetValueAsFloat(BlackboardKey(this, TEXT("Key Range")));
}

UOutpostDroneFlyTask::UOutpostDroneFlyTask(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    bNotifyTick = true;
}

void UOutpostDroneFlyTask::TickTask(UBehaviorTreeComponent& OwnerComp, uint8*, float DeltaSeconds)
{
    auto* Controller = OwnerComp.GetAIOwner();
    FlyNativeDrone(Controller, Controller ? Controller->GetPawn() : nullptr, DeltaSeconds);
}

EBTNodeResult::Type UOutpostDroneFlyTask::ExecuteTask(UBehaviorTreeComponent&, uint8*)
{
    bIsAborting = false;
    return EBTNodeResult::InProgress;
}

void UOutpostDroneFlyTask::FlyNativeDrone(AAIController* Controller, APawn* Pawn, float DeltaSeconds)
{
    const auto* Board = Controller ? Controller->GetBlackboardComponent() : nullptr;
    const auto* Target = Board ? Cast<AActor>(Board->GetValueAsObject(BlackboardKey(this, TEXT("TargetActorKey")))) : nullptr;
    if (!Pawn || !IsValid(Target))
    {
        FinishExecute(false);
        return;
    }
    const FVector Offset(0, 0, Board->GetValueAsFloat(BlackboardKey(this, TEXT("HeightOffset"))));
    const FVector Delta = Target->GetActorLocation() + Offset - Pawn->GetActorLocation();
    if (Delta.Length() > Board->GetValueAsFloat(BlackboardKey(this, TEXT("StopDistance"))))
    {
        Pawn->SetActorRotation(FMath::RInterpTo(Pawn->GetActorRotation(), Delta.GetSafeNormal().Rotation(), DeltaSeconds, 4));
        Pawn->AddMovementInput(Delta.GetSafeNormal());
    }
    FinishExecute(true);
}

UOutpostDroneAttackTask::UOutpostDroneAttackTask(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    bNotifyTick = true;
}

void UOutpostDroneAttackTask::TickTask(UBehaviorTreeComponent& OwnerComp, uint8*, float DeltaSeconds)
{
    auto* Controller = OwnerComp.GetAIOwner();
    AttackWithNativeDrone(Controller ? Controller->GetPawn() : nullptr, DeltaSeconds);
}

EBTNodeResult::Type UOutpostDroneAttackTask::ExecuteTask(UBehaviorTreeComponent&, uint8*)
{
    bIsAborting = false;
    return EBTNodeResult::InProgress;
}

void UOutpostDroneAttackTask::AttackWithNativeDrone(APawn* Pawn, float DeltaSeconds)
{
    auto* Drone = Cast<AOutpostDrone>(Pawn);
    auto* Target = Drone ? Drone->FindNearestNativeTarget() : nullptr;
    if (!Target)
    {
        FinishExecute(false);
        return;
    }
    const FRotator Desired = (Target->GetActorLocation() - Drone->GetActorLocation()).Rotation();
    Drone->SetActorRotation(FMath::RInterpTo(Drone->GetActorRotation(), Desired, DeltaSeconds, 4));
    const FRotator Remaining = (Desired - Drone->GetActorRotation()).GetNormalized();
    if (FMath::Abs(Remaining.Yaw) <= 3 && FMath::Abs(Remaining.Roll) <= 3)
    {
        Drone->AttackNativeTarget(Target);
        FinishExecute(true);
    }
}
