// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Glyph/C_GlyphBase.h"
#include "C_PheromoneData.generated.h"

//D1-3：层内信息素账户；Boss 波开始时整体吸收并清零
USTRUCT(BlueprintType)
struct FPheromoneData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "C|Pheromone")
	TMap<EGlyphAttribute, float> Amounts;

	UPROPERTY(BlueprintReadOnly, Category = "C|Pheromone")
	float TotalAmount = 0.f;

	void Add(EGlyphAttribute Attribute, float Amount)
	{
		if (Attribute == EGlyphAttribute::None || Amount <= 0.f)return;

		Amounts.FindOrAdd(Attribute) += Amount;
		TotalAmount += Amount;
	}

	void Clear()
	{
		Amounts.Reset();
		TotalAmount = 0.f;
	}

	//返回快照并清零
	FPheromoneData Absorb()
	{
		FPheromoneData Snapshot = *this;
		Clear();
		return Snapshot;
	}

	float GetAmount(EGlyphAttribute Attribute) const
	{
		const float* Found = Amounts.Find(Attribute);
		return Found ? *Found : 0.f;
	}

	bool IsEmpty() const
	{
		return TotalAmount <= 0.f;
	}
};

//D1-3：账户变化事件，供 HUD 按事件刷新
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FPheromoneChanged);
