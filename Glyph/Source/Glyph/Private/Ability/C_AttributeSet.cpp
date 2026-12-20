// Fill out your copyright notice in the Description page of Project Settings.


#include "Ability/C_AttributeSet.h"
#include "Character/C_BaseCharacter.h"
#include "Glyph/C_GlyphBase.h"
#include "GameplayEffectExtension.h"
#include "Ability/C_Tags.h"
#include "GlyphLog.h"

void UC_AttributeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	if (Data.EvaluatedData.Attribute == GetIncomingDamageAttribute())
	{
		// 1. 读取原始伤害值
		float RawDamage = GetIncomingDamage();

		SetIncomingDamage(0.f);

		if (RawDamage <= 0.f) return;

		UAbilitySystemComponent* ASC = GetOwningAbilitySystemComponent();
		AC_BaseCharacter* SelfCharacter = IsValid(ASC) ? Cast<AC_BaseCharacter>(ASC->GetAvatarActor()) : nullptr;

		// 12 枚：§3.6 结算顺序
		//   1) 抗性（无视抗性动态标签时跳过）
		//   2) 免伤 → 0；否则乘 易伤 × 减伤（GetIncomingDamageMultiplier）
		//   3) 护盾先吃伤害
		//   4) 受击通知（盾反 / 格挡成功判定、受击解除隐身、受击中断判定）
		//   5) 扣 Health、死亡判定照旧
		float FinalDamage = CalculateFinalDamage(Data, RawDamage);
		if (IsValid(SelfCharacter))
		{
			if (SelfCharacter->IsDamageImmune())
			{
				FinalDamage = 0.f;
			}
			else
			{
				FinalDamage *= SelfCharacter->GetIncomingDamageMultiplier();
			}
			FinalDamage = FMath::Max(0.f, FinalDamage);

			SelfCharacter->AbsorbByShield(FinalDamage);
			SelfCharacter->NotifyDamageReceived(RawDamage, FinalDamage);
		}
		if (FinalDamage <= 0.f) return;

		// 应用最终伤害到 Health
		float OldHealth = GetHealth();
		float NewHealth = OldHealth - FinalDamage;
		SetHealth(FMath::Clamp(NewHealth, 0.f, GetMaxHealth()));

		// 死亡判定（M-19：无有效来源也要走死亡流程；只在生命由正数归零时触发一次）
		if (GetHealth() <= 0.f && OldHealth > 0.f)
		{
			// 提取伤害来源Glyph（可为空）
			UC_GlyphBase* SourceGlyph = Cast<UC_GlyphBase>(Data.EffectSpec.GetContext().GetSourceObject());
			UClass* SourceGlyphClass = IsValid(SourceGlyph) ? SourceGlyph->GetClass() : nullptr;

			// 调用死亡处理函数
			if (IsValid(SelfCharacter)) {
				SelfCharacter->HandleDeath(SourceGlyphClass);
				if (SourceGlyphClass == nullptr) {
					UE_LOG(LogGlyph, Log, TEXT("%s died without a valid glyph source"), *GetNameSafe(SelfCharacter));
				}
			}
		}
	}
}

void UC_AttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);

	if (Attribute == GetHealthAttribute())
	{
		//血量限制在 [0, MaxHealth] 区间
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxHealth());
	}
	else if (Attribute == GetMaxHealthAttribute())
	{
		//最大血量不能低于1
		NewValue = FMath::Max(NewValue, 1.f);
	}
	else if (Attribute == GetFireResistanceAttribute()
		|| Attribute == GetWaterResistanceAttribute()
		|| Attribute == GetWindResistanceAttribute()
		|| Attribute == GetSoilResistanceAttribute())
	{
		//抗性限制在 [0, 1] 区间
		NewValue = FMath::Clamp(NewValue, 0.f, 1.f);
	}
}

float UC_AttributeSet::CalculateFinalDamage(const FGameplayEffectModCallbackData& Data, float RawDamage) const
{
	if (RawDamage <= 0.f) return 0.f;

	//获取元素（含动态标签）
	FGameplayTagContainer AllAssetTags;
	Data.EffectSpec.GetAllAssetTags(AllAssetTags);

	//12 枚：无视抗性（spec 动态标签 CTags.Datas.IgnoreResistance）跳过抗性计算
	if (AllAssetTags.HasTag(CTags::Datas::IgnoreResistance))
	{
		return RawDamage;
	}

	FGameplayTag ElementType;
	for (const FGameplayTag& Tag : AllAssetTags)
	{
		if (Tag.MatchesTag(FGameplayTag::RequestGameplayTag("CTags.Datas.Elements")))
		{
			ElementType = Tag;
			break;
		}
	}

	//根据元素类型应用抗性
	float Resistance = 0.f;
	if (ElementType == CTags::Datas::Elements::Fire)
	{
		Resistance = GetFireResistance();
	}
	else if (ElementType == CTags::Datas::Elements::Water)
	{
		Resistance = GetWaterResistance();
	}
	else if (ElementType == CTags::Datas::Elements::Wind)
	{
		Resistance = GetWindResistance();
	}
	else if (ElementType == CTags::Datas::Elements::Soil)
	{
		Resistance = GetSoilResistance();
	}

	//12 枚：原 Block / DamageReduction 标签分支已迁入 AC_BaseCharacter 状态层（IsDamageImmune / GetIncomingDamageMultiplier）
	return FMath::Max(0.f, RawDamage * (1.f - Resistance));
}
