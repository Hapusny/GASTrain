// Fill out your copyright notice in the Description page of Project Settings.


#include "Enemy/AI/C_BTD_CheckDistance.h"

#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "GameFramework/Pawn.h"

UBTD_CheckDistance::UBTD_CheckDistance()
{
	NodeName = TEXT("Check Distance");
	TargetActorKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UBTD_CheckDistance, TargetActorKey), AActor::StaticClass());
}

bool UBTD_CheckDistance::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
{
	const AAIController* AIController = OwnerComp.GetAIOwner();
	const APawn* Pawn = IsValid(AIController) ? AIController->GetPawn() : nullptr;
	const UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
	if (!IsValid(Pawn) || !IsValid(Blackboard))
	{
		return false;
	}

	const AActor* Target = Cast<AActor>(Blackboard->GetValueAsObject(TargetActorKey.SelectedKeyName));
	if (!IsValid(Target))
	{
		return false;
	}

	const float Distance = FVector::Dist2D(Pawn->GetActorLocation(), Target->GetActorLocation());
	const bool bInRange = Distance >= MinDistance && Distance <= MaxDistance;
	return bInvert ? !bInRange : bInRange;
}

FString UBTD_CheckDistance::GetStaticDescription() const
{
	return FString::Printf(TEXT("Distance %.0f-%.0f%s"), MinDistance, MaxDistance, bInvert ? TEXT(" (inverted)") : TEXT(""));
}
