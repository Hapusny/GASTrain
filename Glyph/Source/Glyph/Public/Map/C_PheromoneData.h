// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Glyph/C_GlyphBase.h"
#include "C_PheromoneData.generated.h"

//击杀归因记录：一次击杀贡献的伤害元素 + 造成击杀的刻印 + 放置槽（槽位+位格）
USTRUCT(BlueprintType)
struct FPheromoneKillRecord
{
	GENERATED_BODY()

	//造成击杀的伤害元素属性（实际伤害属性；如变位转水属性时记录水）
	UPROPERTY(BlueprintReadOnly, Category = "C|Pheromone")
	EGlyphAttribute Attribute = EGlyphAttribute::None;

	//造成击杀的刻印 ID（融合内源记录自身 ID）
	UPROPERTY(BlueprintReadOnly, Category = "C|Pheromone")
	FName GlyphID;

	//造成击杀时该刻印所在放置槽（AttackBase..MoveVariant，同时表达 槽位 与 位格）
	UPROPERTY(BlueprintReadOnly, Category = "C|Pheromone")
	EGlyphType SlotType = EGlyphType::None;

	//击杀次数
	UPROPERTY(BlueprintReadOnly, Category = "C|Pheromone")
	int32 Count = 0;
};

//D1-3：层内信息素账户；Boss 波开始时整体吸收并清零
USTRUCT(BlueprintType)
struct FPheromoneData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "C|Pheromone")
	TMap<EGlyphAttribute, float> Amounts;

	UPROPERTY(BlueprintReadOnly, Category = "C|Pheromone")
	float TotalAmount = 0.f;

	//击杀归因记录（Boss 各放置槽的刻印概率加权用）
	UPROPERTY(BlueprintReadOnly, Category = "C|Pheromone")
	TArray<FPheromoneKillRecord> KillRecords;

	void Add(EGlyphAttribute Attribute, float Amount)
	{
		if (Attribute == EGlyphAttribute::None || Amount <= 0.f)return;

		Amounts.FindOrAdd(Attribute) += Amount;
		TotalAmount += Amount;
	}

	//记录击杀：Amount = 单次击杀权重，KillCount = 击杀次数（元素累计 Amount×KillCount；归因记录 +KillCount）
	void AddKill(EGlyphAttribute Attribute, FName GlyphID, EGlyphType SlotType, float Amount, int32 KillCount = 1)
	{
		if (Attribute == EGlyphAttribute::None || Amount <= 0.f || KillCount <= 0)return;

		Add(Attribute, Amount * static_cast<float>(KillCount));

		if (GlyphID.IsNone() || SlotType == EGlyphType::None)return;

		for (FPheromoneKillRecord& Record : KillRecords)
		{
			if (Record.GlyphID == GlyphID && Record.SlotType == SlotType && Record.Attribute == Attribute)
			{
				Record.Count += KillCount;
				return;
			}
		}

		FPheromoneKillRecord& NewRecord = KillRecords.AddDefaulted_GetRef();
		NewRecord.Attribute = Attribute;
		NewRecord.GlyphID = GlyphID;
		NewRecord.SlotType = SlotType;
		NewRecord.Count = KillCount;
	}

	void Clear()
	{
		Amounts.Reset();
		TotalAmount = 0.f;
		KillRecords.Reset();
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

	//该放置槽（槽位+位格）用该刻印造成击杀的总次数（跨元素汇总）
	int32 GetKillCount(EGlyphType SlotType, FName GlyphID) const
	{
		int32 Count = 0;
		for (const FPheromoneKillRecord& Record : KillRecords)
		{
			if (Record.SlotType == SlotType && Record.GlyphID == GlyphID)Count += Record.Count;
		}
		return Count;
	}

	//该放置槽（槽位+位格）全部刻印的击杀次数合计
	int32 GetSlotKillTotal(EGlyphType SlotType) const
	{
		int32 Count = 0;
		for (const FPheromoneKillRecord& Record : KillRecords)
		{
			if (Record.SlotType == SlotType)Count += Record.Count;
		}
		return Count;
	}

	bool IsEmpty() const
	{
		return TotalAmount <= 0.f;
	}
};

//D1-3：账户变化事件，供 HUD 按事件刷新
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FPheromoneChanged);
