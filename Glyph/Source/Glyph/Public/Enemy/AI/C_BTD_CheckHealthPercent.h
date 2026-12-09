// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTDecorator.h"
#include "C_BTD_CheckHealthPercent.generated.h"

/**
 * D3：生命百分比装饰器。用于 Heal 技能分支（生命 < 阈值才允许施放）。
 * 由编辑器接线；C++ 侧的 Heal 门槛仍会在 ActivateSlotGlyph 前兜底。
 */
UCLASS()
class GLYPH_API UBTD_CheckHealthPercent : public UBTDecorator
{
	GENERATED_BODY()

public:
	UBTD_CheckHealthPercent();

	UPROPERTY(EditAnywhere, Category = "Health")
	float Threshold = 0.5f;

	UPROPERTY(EditAnywhere, Category = "Health")
	bool bLessThan = true;

protected:
	virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;

	virtual FString GetStaticDescription() const override;
};
