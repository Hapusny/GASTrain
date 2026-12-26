// Fill out your copyright notice in the Description page of Project Settings.


#include "Glyph/C_GlyphSpawnActor.h"
#include "Glyph/C_GlyphBase.h"

AC_GlyphSpawnActor::AC_GlyphSpawnActor()
{
	PrimaryActorTick.bCanEverTick = false;
	DamageAttribute = EGlyphAttribute::None;
}
