// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTDecorator.h"
#include "BehaviorTree/BehaviorTreeTypes.h"
#include "C_BTD_CheckDistance.generated.h"

/**
 * D3：距离装饰器。读取黑板的 TargetActor，检查 AI Pawn 与目标的 2D 距离区间。
 * 供行为树在 Ranged / AOE / Summon / Heal 等分支前使用；由编辑器接线。
 */
UCLASS()
class GLYPH_API UBTD_CheckDistance : public UBTDecorator
{
	GENERATED_BODY()

public:
	UBTD_CheckDistance();

	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector TargetActorKey;

	UPROPERTY(EditAnywhere, Category = "Distance")
	float MinDistance = 0.f;

	UPROPERTY(EditAnywhere, Category = "Distance")
	float MaxDistance = 2000.f;

	UPROPERTY(EditAnywhere, Category = "Distance")
	bool bInvert = false;

protected:
	virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;

	virtual FString GetStaticDescription() const override;
};
