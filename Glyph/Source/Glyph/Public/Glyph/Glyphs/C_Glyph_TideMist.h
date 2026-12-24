// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Glyph/C_GlyphBase.h"
#include "C_Glyph_TideMist.generated.h"

//潮雾分级结构参数（§5.3.10）
USTRUCT(BlueprintType)
struct FTideMistLevelParams
{
	GENERATED_BODY()

	//普攻：锥形角度（60 / 90 / 90）；射程取 CollisionSize.X（4/5/5m）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|TideMist")
	float ConeAngle = 60.f;

	//潮湿易伤比例（0.10 / 0.12 / 0.15；普攻 / 技能 / 雾带 / 变位共用）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|TideMist")
	float WetPercent = 0.10f;

	//普攻 L3：追加残留雾团（半径 2m、3s、每秒潮湿）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|TideMist")
	bool bMist = false;

	//位移 L3：沿路径生成雾带（宽 1.5m、2s），穿行中穿过的敌人立即潮湿
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|TideMist")
	bool bFogTrail = false;
};

/**
 * 12 枚 · 潮雾（水）：
 * - 普攻：锥形水雾（前方 4/5/5m、60/90/90°）10/12/15 + 潮湿 10/12/15%（3s）；L3 追加残留雾团 2m/3s
 * - 技能：雾霭领域 半径 3/3.5/4m、3/4/4s：范围内敌人失去视野 + 潮湿（无伤害）
 * - 位移：化雾穿行 3/4/5m（Ghost + 免伤 0.5s + 再按提前结束）；L3 沿路径雾带 1.5m/2s（失明 + 潮湿）
 * - 变位：命中附加潮湿 10/12/15%（3s）
 */
UCLASS()
class GLYPH_API UC_Glyph_TideMist : public UC_GlyphBase
{
	GENERATED_BODY()

public:
	UC_Glyph_TideMist();

	virtual void HandleTimelineEvent(const FGlyphTimelineEvent& Event) override;
	virtual void BaseEventReceived_Implementation(EBaseEventType EventType, const FGlyphEventContext& Context) override;

	//潮湿持续时间（秒）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|TideMist")
	float WetDuration = 3.f;

	//普攻 L3 残留雾团：半径 2m、3s、每秒 1 次；位置 = 前方射程 × MistDistanceScale
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|TideMist")
	float MistRadius = 200.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|TideMist")
	float MistDuration = 3.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|TideMist")
	float MistTickInterval = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|TideMist")
	float MistDistanceScale = 0.5f;

	//雾霭领域 / 雾带：tick 间隔（秒）与失明刷新时长（秒）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|TideMist")
	float FogTickInterval = 0.25f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|TideMist")
	float BlindDuration = 0.5f;

	//位移：雾带宽度（1.5m）与持续（2s）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|TideMist")
	float FogTrailWidth = 150.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|TideMist")
	float FogTrailDuration = 2.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|TideMist")
	float FogTrailTickInterval = 0.25f;

	//分级结构参数（索引 0/1/2 = L1/L2/L3）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|TideMist")
	TArray<FTideMistLevelParams> LevelParams;

private:
	void DoBreath();
	void DoMist();
	void DoField();
	void DoGhost();
	void ApplyWetAlongPath(const FVector& Start, const FVector& End);
};
