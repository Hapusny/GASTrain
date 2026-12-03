// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Enemy/C_GlyphMonsterCharacter.h"
#include "C_EnemyCharacter.generated.h"

/**
 * D1-1 兼容层：保留旧类名，现有 BP_C_EnemyCharacter 父类不变、无需重定向。
 * 新内容直接使用 AC_GlyphMonsterCharacter；本类在 D4 清理。
 */
UCLASS()
class GLYPH_API AC_EnemyCharacter : public AC_GlyphMonsterCharacter
{
	GENERATED_BODY()
};
