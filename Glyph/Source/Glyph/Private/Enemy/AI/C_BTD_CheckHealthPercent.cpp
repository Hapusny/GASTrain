// Fill out your copyright notice in the Description page of Project Settings.


#include "Enemy/AI/C_BTD_CheckHealthPercent.h"

#include "Ability/C_AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "GameFramework/Pawn.h"

UBTD_CheckHealthPercent::UBTD_CheckHealthPercent()
{
	NodeName = TEXT("Check Health Percent");
}

bool UBTD_CheckHealthPercent::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
{
	const AAIController* AIController = OwnerComp.GetAIOwner();
	const APawn* Pawn = IsValid(AIController) ? AIController->GetPawn() : nullptr;
	if (!IsValid(Pawn))
	{
		return false;
	}

	const IAbilitySystemInterface* AbilityInterface = Cast<IAbilitySystemInterface>(Pawn);
	UAbilitySystemComponent* ASC = AbilityInterface ? AbilityInterface->GetAbilitySystemComponent() : nullptr;
	const UC_AttributeSet* AttributeSet = IsValid(ASC) ? ASC->GetSet<UC_AttributeSet>() : nullptr;
	if (!IsValid(AttributeSet) || AttributeSet->GetMaxHealth() <= 0.f)
	{
		return false;
	}

	const float HealthFraction = AttributeSet->GetHealth() / AttributeSet->GetMaxHealth();
	return bLessThan ? HealthFraction < Threshold : HealthFraction >= Threshold;
}

FString UBTD_CheckHealthPercent::GetStaticDescription() const
{
	return FString::Printf(TEXT("Health %s %.0f%%"), bLessThan ? TEXT("<") : TEXT(">="), Threshold * 100.f);
}
