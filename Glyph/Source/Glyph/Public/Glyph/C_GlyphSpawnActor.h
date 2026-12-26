// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "C_GlyphSpawnActor.generated.h"

class UC_GlyphBase;
enum class EGlyphAttribute :uint8;

//刻印生成物基类：投射物 / 场 / 粉尘 / 召唤物共用（归属刻印弱引用 + 伤害 / 属性）
UCLASS()
class GLYPH_API AC_GlyphSpawnActor : public AActor
{
	GENERATED_BODY()

public:
	AC_GlyphSpawnActor();

	UPROPERTY(BlueprintReadWrite, Category = "C|Glyph")
	TWeakObjectPtr<UC_GlyphBase>Glyph;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "C|Actor|Damage")
	float Damage = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "C|Actor|Damage")
	EGlyphAttribute DamageAttribute;
};
