// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Enemy/C_EnemyBase.h"
#include "C_SmallMobCharacter.generated.h"

/**
 * D1-1：小怪基类，固定能力/蒙太奇/外观，不持有刻印库容。
 * 具体能力与外观在 BP 中配置；D1-1 只建立类边界。
 */
UCLASS()
class GLYPH_API AC_SmallMobCharacter : public AC_EnemyBase
{
	GENERATED_BODY()
};
