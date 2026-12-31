// Fill out your copyright notice in the Description page of Project Settings.


#include "Enemy/C_EnemyBase.h"
#include "Ability/C_AttributeSet.h"
#include "Ability/C_Tags.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "GameplayEffect.h"
#include "Glyph/C_GlyphInventoryComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Map/C_GameMode.h"
#include "GlyphLog.h"
#include "Player/C_PlayerCharacter.h"
#include "UObject/ConstructorHelpers.h"

AC_EnemyBase::AC_EnemyBase()
{
	PrimaryActorTick.bCanEverTick = false;

	//12 枚：阵营判定——玩家与玩家侧召唤 = 0，敌人 = 1
	TeamId = 1;

	AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>("AbilitySystemComponent");
	AttributeSet = CreateDefaultSubobject<UC_AttributeSet>("AttributeSet");

	//敌人开发：默认伤害 GE（小怪 / Boss 基础攻击对玩家结算用）
	static ConstructorHelpers::FClassFinder<UGameplayEffect> DamageEffectFinder(TEXT("/Game/Game/AbilitySystem/Effect/GE_Damage"));
	if (DamageEffectFinder.Succeeded())DefaultAttackDamageEffect = DamageEffectFinder.Class;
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

void AC_EnemyBase::ApplyHealthScale(float Scale)
{
	if (FMath::IsNearlyEqual(Scale, 1.f))
	{
		return;
	}

	if (Scale <= 0.f)
	{
		UE_LOG(LogGlyph, Warning, TEXT("%s ApplyHealthScale ignored: invalid scale %.2f"), *GetNameSafe(this), Scale);
		return;
	}

	UC_AttributeSet* EnemyAttributeSet = Cast<UC_AttributeSet>(GetAttributeSet());
	if (!IsValid(EnemyAttributeSet))
	{
		UE_LOG(LogGlyph, Warning, TEXT("%s ApplyHealthScale ignored: attribute set is invalid"), *GetNameSafe(this));
		return;
	}

	const float BaseMaxHealth = EnemyAttributeSet->GetMaxHealth();
	if (BaseMaxHealth <= 0.f)
	{
		UE_LOG(LogGlyph, Warning, TEXT("%s ApplyHealthScale ignored: MaxHealth is not initialized"), *GetNameSafe(this));
		return;
	}

	const float NewMaxHealth = FMath::Max(1.f, BaseMaxHealth * Scale);
	EnemyAttributeSet->SetMaxHealth(NewMaxHealth);
	EnemyAttributeSet->SetHealth(NewMaxHealth);

	UE_LOG(LogGlyph, Log, TEXT("%s health scaled: %.1f -> %.1f (x%.2f)"),
		*GetNameSafe(this), BaseMaxHealth, NewMaxHealth, Scale);
}

void AC_EnemyBase::SetElementalResistance(EGlyphAttribute Element, float Value)
{
	UC_AttributeSet* EnemyAttributeSet = Cast<UC_AttributeSet>(GetAttributeSet());
	if (!IsValid(EnemyAttributeSet))
	{
		UE_LOG(LogGlyph, Warning, TEXT("%s SetElementalResistance ignored: attribute set is invalid"), *GetNameSafe(this));
		return;
	}

	const float ClampedValue = FMath::Clamp(Value, 0.f, 1.f);
	switch (Element)
	{
	case EGlyphAttribute::Fire:
		EnemyAttributeSet->SetFireResistance(ClampedValue);
		break;
	case EGlyphAttribute::Water:
		EnemyAttributeSet->SetWaterResistance(ClampedValue);
		break;
	case EGlyphAttribute::Wind:
		EnemyAttributeSet->SetWindResistance(ClampedValue);
		break;
	case EGlyphAttribute::Soil:
		EnemyAttributeSet->SetSoilResistance(ClampedValue);
		break;
	default:
		UE_LOG(LogGlyph, Warning, TEXT("%s SetElementalResistance ignored: invalid element %d"),
			*GetNameSafe(this), static_cast<int32>(Element));
		return;
	}

	UE_LOG(LogGlyph, Verbose, TEXT("%s resistance set: Element=%d Value=%.3f"),
		*GetNameSafe(this), static_cast<int32>(Element), ClampedValue);
}

void AC_EnemyBase::ApplyDamageToTarget(AC_BaseCharacter* Target, float Damage, EGlyphAttribute Attribute, TSubclassOf<UGameplayEffect> EffectOverride)
{
	if (!IsValid(Target))return;

	const TSubclassOf<UGameplayEffect> Effect = IsValid(EffectOverride) ? EffectOverride : DefaultAttackDamageEffect;
	if (!IsValid(Effect))return;

	ApplyDamageEffectTo(Target, Damage, Attribute, Effect, this);

	UE_LOG(LogGlyph, Verbose, TEXT("%s hit %s (Damage=%.1f)"), *GetNameSafe(this), *GetNameSafe(Target), Damage);
}

AC_BaseCharacter* AC_EnemyBase::FindAttackTarget() const
{
	//嘲讽：目标改为嘲讽者（泥偶被毁 / 过期后 GetTaunter 为空，回退到玩家）
	if (HasStatus(EGlyphStatusType::Taunted))
	{
		if (AC_BaseCharacter* Taunter = Cast<AC_BaseCharacter>(GetTaunter()))
		{
			if (IsValid(Taunter) && IsHostileTo(Taunter)) return Taunter;
		}
	}

	//玩家：隐身 / 地下（遁地）时看不见
	if (AC_PlayerCharacter* Player = Cast<AC_PlayerCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		if (!Player->IsHiddenFromEnemies()) return Player;
	}
	return nullptr;
}

void AC_EnemyBase::ApplyDamageEffectTo(AActor* Target, float Damage, EGlyphAttribute Attribute, TSubclassOf<UGameplayEffect> Effect, UObject* SourceObject)
{
	AC_BaseCharacter* TargetCharacter = Cast<AC_BaseCharacter>(Target);
	if (!IsValid(TargetCharacter) || !IsValid(Effect))return;
	UAbilitySystemComponent* TargetASC = TargetCharacter->GetAbilitySystemComponent();
	if (!IsValid(TargetASC))return;

	FGameplayEffectContextHandle ContextHandle = TargetASC->MakeEffectContext();
	ContextHandle.AddSourceObject(IsValid(SourceObject) ? SourceObject : TargetCharacter);

	FGameplayEffectSpecHandle SpecHandle = TargetASC->MakeOutgoingSpec(Effect, 1.f, ContextHandle);
	if (!SpecHandle.IsValid() || !SpecHandle.Data.IsValid())return;

	UAbilitySystemBlueprintLibrary::AssignTagSetByCallerMagnitude(SpecHandle, CTags::Datas::Damage, FMath::Max(0.f, Damage));
	const FGameplayTag ElementTag = UC_GlyphBase::ElementToAttributeTag(Attribute);
	if (ElementTag.IsValid())SpecHandle.Data->AddDynamicAssetTag(ElementTag);

	TargetASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
}

void AC_EnemyBase::EnsureInitialAttributes(TSubclassOf<UGameplayEffect> InitEffect, bool bVerboseLog)
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	UC_AttributeSet* Attributes = Cast<UC_AttributeSet>(GetAttributeSet());
	if (!IsValid(ASC) || !IsValid(Attributes))return;

	//已有初始化（BP_BeginInit / GE_Init 已结算）时不重复应用
	if (Attributes->GetMaxHealth() > 0.f)return;

	if (!IsValid(InitEffect))
	{
		UE_LOG(LogGlyph, Warning, TEXT("%s has no InitialAttributesEffect; health stays at 0"), *GetNameSafe(this));
		return;
	}

	FGameplayEffectContextHandle ContextHandle = ASC->MakeEffectContext();
	ContextHandle.AddSourceObject(this);
	ASC->ApplyGameplayEffectToSelf(InitEffect.GetDefaultObject(), 1.f, ContextHandle);

	if (bVerboseLog)
	{
		UE_LOG(LogGlyph, Verbose, TEXT("%s initial attributes applied by C++ fallback: Health=%.1f/%.1f"),
			*GetNameSafe(this), Attributes->GetHealth(), Attributes->GetMaxHealth());
	}
	else
	{
		UE_LOG(LogGlyph, Log, TEXT("%s initial attributes applied by C++ fallback: Health=%.1f/%.1f"),
			*GetNameSafe(this), Attributes->GetHealth(), Attributes->GetMaxHealth());
	}
}

void AC_EnemyBase::HandleDeath(const FGlyphKillSource& KillSource)
{
	UE_LOG(LogGlyph, Log, TEXT("%s died: Class=%s Source=%s"),
		*GetNameSafe(this), *GetNameSafe(GetClass()), *GetNameSafe(KillSource.GlyphClass));

	//只有持有库容的子类（刻印怪）需要清理
	if (IsValid(GlyphInventoryComponent))GlyphInventoryComponent->RemoveAllGlyph();

	UWorld* World = GetWorld();
	AC_GameMode* GM = IsValid(World) ? Cast<AC_GameMode>(World->GetAuthGameMode()) : nullptr;
	if (IsValid(GM)) {
		//M-19/D1-3：无来源或 None 元素不计入信息素，但死亡与移除流程照常
		GM->AddPheromoneForKill(KillSource);
		GM->RemoveEnemy(this);
	}
	BP_HandleDeath(KillSource.GlyphClass);
	Destroy();
}
