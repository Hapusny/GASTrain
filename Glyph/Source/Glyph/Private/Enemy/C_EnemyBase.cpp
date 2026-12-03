// Fill out your copyright notice in the Description page of Project Settings.


#include "Enemy/C_EnemyBase.h"
#include "Ability/C_AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Glyph/C_GlyphInventoryComponent.h"
#include "Map/C_GameMode.h"
#include "GlyphLog.h"

AC_EnemyBase::AC_EnemyBase()
{
	PrimaryActorTick.bCanEverTick = false;

	AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>("AbilitySystemComponent");
	AttributeSet = CreateDefaultSubobject<UC_AttributeSet>("AttributeSet");
}

UAbilitySystemComponent* AC_EnemyBase::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

UAttributeSet* AC_EnemyBase::GetAttributeSet() const
{
	return AttributeSet;
}

void AC_EnemyBase::BeginPlay()
{
	Super::BeginPlay();
	if (!IsValid(GetAbilitySystemComponent()))return;

	GetAbilitySystemComponent()->InitAbilityActorInfo(this, this);

	GiveStartupAbilities();
}

void AC_EnemyBase::HandleDeath(UClass* MarkedGlyphClass)
{
	UE_LOG(LogGlyph, Log, TEXT("%s died: Class=%s Source=%s"),
		*GetNameSafe(this), *GetNameSafe(GetClass()), *GetNameSafe(MarkedGlyphClass));

	//只有持有库容的子类（刻印怪）需要清理
	if (IsValid(GlyphInventoryComponent))GlyphInventoryComponent->RemoveAllGlyph();

	UWorld* World = GetWorld();
	AC_GameMode* GM = IsValid(World) ? Cast<AC_GameMode>(World->GetAuthGameMode()) : nullptr;
	if (IsValid(GM)) {
		//M-19：无有效来源刻印时不计入信息素，但死亡流程照常进行
		if (IsValid(MarkedGlyphClass)) {
			GM->SpawnPheromone(GetActorLocation(), MarkedGlyphClass);
		}
		else {
			UE_LOG(LogGlyph, Log, TEXT("%s died without a glyph source; pheromone not counted"), *GetNameSafe(this));
		}
		GM->RemoveEnemy(this);
	}
	BP_HandleDeath(MarkedGlyphClass);
	Destroy();
}
