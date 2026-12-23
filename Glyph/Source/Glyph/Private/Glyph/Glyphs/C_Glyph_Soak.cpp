// Fill out your copyright notice in the Description page of Project Settings.


#include "Glyph/Glyphs/C_Glyph_Soak.h"
#include "Ability/C_AttributeSet.h"
#include "Glyph/VFX/GreyVfx.h"

UC_Glyph_Soak::UC_Glyph_Soak()
{
	GlyphID = FName(TEXT("Soak"));
	GlyphName = FName(TEXT("Soak"));
	GlyphAttribute = EGlyphAttribute::Water;
	MaxLevel = 3;

	BeamDecayRates = { 0.f, 0.25f, 0.15f, 0.10f };

	//分级结构参数
	LevelParams.SetNum(3);
	LevelParams[0].LaserCount = 1; LevelParams[0].HealPercent = 0.02f;  LevelParams[0].bOverflowShield = false;
	LevelParams[1].LaserCount = 2; LevelParams[1].HealPercent = 0.025f; LevelParams[1].bOverflowShield = false;
	LevelParams[2].LaserCount = 4; LevelParams[2].HealPercent = 0.03f;  LevelParams[2].bOverflowShield = true;

	auto MakeLaser = []()
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Damage = 2.f;                                       //每道每 tick 2 点
		Ctx.DamageAttribute = EGlyphAttribute::Water;
		Ctx.CollisionSize = FVector(1000.f, 50.f, 50.f);       //X = 射程 10m
		Ctx.EffectTime = 2.f;                                   //持续 2s
		return Ctx;
	};
	auto MakeHeal = [](float Cooldown)
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Cooldown = Cooldown;
		Ctx.DamageAttribute = EGlyphAttribute::Water;
		Ctx.CollisionSize = FVector(100.f, 100.f, 100.f);
		Ctx.EffectTime = 3.f;
		return Ctx;
	};
	auto MakeCleanse = [](float Cooldown, float ImmunityDuration)
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Cooldown = Cooldown;
		Ctx.DamageAttribute = EGlyphAttribute::Water;
		Ctx.CollisionSize = FVector(100.f, 100.f, 100.f);
		Ctx.EffectTime = ImmunityDuration;
		return Ctx;
	};

	//普攻时间轴：前摇 0.3s → 每 0.2s 一 tick 共 10 tick → 过载 0.6s，2.9s 自动结束
	const FGlyphTimeline LaserTimeline = MakeTimeline(2.9f, {
		MakeTimelineEvent(0.3f, TEXT("LaserTick"), 0.2f, 10),
		MakeTimelineEvent(2.3f, TEXT("Overload")) });

	LevelConfigurations.SetNum(3);

	//L1
	LevelConfigurations[0].Attack = MakeLaser();
	LevelConfigurations[0].Skill = MakeHeal(10.f);
	LevelConfigurations[0].Move = MakeCleanse(10.f, 2.f);
	LevelConfigurations[0].AttackTimeline = LaserTimeline;
	LevelConfigurations[0].SkillTimeline = MakeTimeline(3.f, { MakeTimelineEvent(1.f, TEXT("Heal"), 1.f, 3) });
	LevelConfigurations[0].MoveTimeline = MakeTimeline(0.5f, { MakeTimelineEvent(0.05f, TEXT("Cleanse")) });

	//L2
	LevelConfigurations[1].Attack = MakeLaser();
	LevelConfigurations[1].Skill = MakeHeal(12.f);
	LevelConfigurations[1].Move = MakeCleanse(12.f, 2.5f);
	LevelConfigurations[1].AttackTimeline = LaserTimeline;
	LevelConfigurations[1].SkillTimeline = MakeTimeline(3.f, { MakeTimelineEvent(1.f, TEXT("Heal"), 1.f, 3) });
	LevelConfigurations[1].MoveTimeline = MakeTimeline(0.5f, { MakeTimelineEvent(0.05f, TEXT("Cleanse")) });

	//L3
	LevelConfigurations[2].Attack = MakeLaser();
	LevelConfigurations[2].Skill = MakeHeal(15.f);
	LevelConfigurations[2].Move = MakeCleanse(15.f, 3.f);
	LevelConfigurations[2].AttackTimeline = LaserTimeline;
	LevelConfigurations[2].SkillTimeline = MakeTimeline(3.f, { MakeTimelineEvent(1.f, TEXT("Heal"), 1.f, 3) });
	LevelConfigurations[2].MoveTimeline = MakeTimeline(0.5f, { MakeTimelineEvent(0.05f, TEXT("Cleanse")) });

	//L1 镜像
	AttackConfiguration = LevelConfigurations[0].Attack;
	SkillConfiguration = LevelConfigurations[0].Skill;
	MoveConfiguration = LevelConfigurations[0].Move;

	//敌人开发：AI 行为标签（GDD 七标签：普攻 / 技能 / 位移）
	ApplyAITags({ FName(TEXT("Tags.AI.Ranged")) }, { FName(TEXT("Tags.AI.Heal")) }, TArray<FName>());
}

FGlyphConfigurationContext UC_Glyph_Soak::PreProcessContext_Implementation(EGlyphType BaseGlyphType, FGlyphConfigurationContext Context)
{
	//变位：伤害转水属性 +10/12/15%（按变位刻印自身等级，§5.3.4）
	static const float Rates[3] = { 1.10f, 1.12f, 1.15f };
	Context.DamageAttribute = EGlyphAttribute::Water;
	Context.SpawnActorContext.DamageAttribute = EGlyphAttribute::Water;
	Context.Damage *= Rates[FMath::Clamp(CurrentLevel, 1, 3) - 1];
	return Context;
}

void UC_Glyph_Soak::HandleTimelineEvent(const FGlyphTimelineEvent& Event)
{
	if (Event.EventName == FName(TEXT("LaserTick")))
	{
		DoLaserTick();
	}
	else if (Event.EventName == FName(TEXT("Heal")))
	{
		DoHeal();
	}
	else if (Event.EventName == FName(TEXT("Cleanse")))
	{
		DoCleanse();
	}
}

void UC_Glyph_Soak::DoLaserTick()
{
	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	if (!LevelParams.IsValidIndex(LevelIndex)) return;
	const int32 BeamCount = FMath::Max(1, LevelParams[LevelIndex].LaserCount);
	const float Range = RunningConfiguration.CollisionSize.X;

	//范围内自动索敌（按距离排序），多余激光随机分配到已有目标
	const TArray<AActor*> Candidates = FindHostilesInRange(GetOwnerLocation(), Range);
	if (Candidates.Num() == 0) return;
	const TArray<AActor*> Targets = DistributeTargets(Candidates, BeamCount);

	//同目标第 2/3/4 道按衰减率累积衰减（L1 无衰减）
	float Scale = 1.f;
	for (int32 BeamIndex = 0; BeamIndex < Targets.Num(); ++BeamIndex)
	{
		if (BeamIndex > 0 && BeamDecayRates.IsValidIndex(BeamIndex))
		{
			Scale *= (1.f - FMath::Clamp(BeamDecayRates[BeamIndex], 0.f, 1.f));
		}
		ApplyDamageToTarget(Targets[BeamIndex], RunningConfiguration.Damage * Scale, RunningConfiguration.DamageAttribute, DefaultDamageEffect);
	}

	//激光连线表现：从玩家位置到每个命中目标各一条线（不再画固定朝前的短线；无目标不画）
	const FLinearColor BeamColor = GreyVfx::GetGlyphColor(this);
	const FVector BeamFrom = GetOwnerLocation();
	for (AActor* Target : Targets)
	{
		if (!IsValid(Target)) continue;
		GreyVfx::SpawnBeamAt(GetWorld(), BeamFrom, Target->GetActorLocation(), BeamColor, 24.f, 0.6f, 0.2f);
	}
}

void UC_Glyph_Soak::OnSlotInputReleased(EGlyphType SlotType)
{
	//普攻为按住引导：松开按键立即结束引导（按住满 2s 则照常走完过载后自动结束）
	if (GlyphType != EGlyphType::AttackBase || SlotType != EGlyphType::AttackBase) return;
	if (!IsExecutionValid()) return;

	StopTimeline();
	EndAction();
}

void UC_Glyph_Soak::DoHeal()
{
	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	if (!LevelParams.IsValidIndex(LevelIndex)) return;
	const FSoakLevelParams& Params = LevelParams[LevelIndex];

	AC_BaseCharacter* OwnerCharacter = GetOwnerCharacter();
	if (!IsValid(OwnerCharacter)) return;
	const UC_AttributeSet* Attributes = Cast<UC_AttributeSet>(OwnerCharacter->GetAttributeSet());
	if (!IsValid(Attributes) || Attributes->GetMaxHealth() <= 0.f) return;

	//每秒恢复最大生命的 2/2.5/3%
	const float HealAmount = Attributes->GetMaxHealth() * Params.HealPercent;
	const float ActualHealed = HealTarget(OwnerCharacter, HealAmount);

	//L3：溢出治疗转护盾（上限 = 最大生命 × 15%，持续 3s）
	if (Params.bOverflowShield)
	{
		const float Overflow = HealAmount - ActualHealed;
		if (Overflow > 0.f)
		{
			GrantShield(OwnerCharacter, Overflow, ShieldDuration, Attributes->GetMaxHealth() * ShieldCapPercent);
		}
	}
}

void UC_Glyph_Soak::DoCleanse()
{
	//净化自身 debuff + 免疫 debuff（EffectTime = 2/2.5/3s）
	CleanseDebuffs(GetOwnerCharacter(), RunningConfiguration.EffectTime);
}
