// Fill out your copyright notice in the Description page of Project Settings.


#include "Glyph/Glyphs/C_Glyph_Dewdrop.h"
#include "Glyph/Actors/C_GlyphProjectile.h"

UC_Glyph_Dewdrop::UC_Glyph_Dewdrop()
{
	GlyphID = FName(TEXT("Dewdrop"));
	GlyphName = FName(TEXT("Dewdrop"));
	GlyphAttribute = EGlyphAttribute::Water;
	MaxLevel = 3;

	//分级结构参数
	LevelParams.SetNum(3);
	LevelParams[0].OrbCount = 1; LevelParams[0].bCanMerge = false;
	LevelParams[1].OrbCount = 2; LevelParams[1].bCanMerge = false;
	LevelParams[2].OrbCount = 3; LevelParams[2].bCanMerge = true;

	auto MakeAttack = [](float Damage, float ChargeTime)
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Damage = Damage;                                    //蓄力水球伤害 10/12/15（蓄满 ×2）
		Ctx.DamageAttribute = EGlyphAttribute::Water;
		Ctx.CollisionSize = FVector(100.f, 100.f, 100.f);
		Ctx.EffectTime = 0.8f;
		FGlyphSpawnActorContext Spawn;
		Spawn.Damage = Damage;
		Spawn.DamageAttribute = EGlyphAttribute::Water;
		Spawn.FireSpeed = 1000.f;                               //10m/s
		Spawn.Range = 800.f;                                    //8m
		Spawn.Size = FVector(1.f, 1.f, 1.f);
		Ctx.SpawnActorContext = Spawn;
		//1 段蓄力：蓄满伤害 ×2、体积 ×1.5
		FGlyphChargeContext Charge;
		Charge.ChargeTime = ChargeTime;
		Charge.DamageRate = 2.f;
		Charge.SpawnActorSizeRate = 1.5f;
		Ctx.ChargeContexts.Add(Charge);
		return Ctx;
	};
	auto MakeOrbitSkill = [](float Cooldown, float Damage, float Duration)
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Cooldown = Cooldown;
		Ctx.Damage = Damage;
		Ctx.DamageAttribute = EGlyphAttribute::Water;
		Ctx.CollisionSize = FVector(100.f, 100.f, 100.f);
		Ctx.EffectTime = Duration;                              //环绕持续 2/2.5/3s
		FGlyphSpawnActorContext Spawn;
		Spawn.Damage = Damage;
		Spawn.DamageAttribute = EGlyphAttribute::Water;
		Spawn.Size = FVector(1.f, 1.f, 1.f);
		Ctx.SpawnActorContext = Spawn;
		return Ctx;
	};
	auto MakeStealth = [](float Cooldown, float InvisibleDuration)
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Cooldown = Cooldown;
		Ctx.DamageAttribute = EGlyphAttribute::Water;
		Ctx.CollisionSize = FVector(100.f, 100.f, 100.f);
		Ctx.EffectTime = InvisibleDuration;                     //隐身 2/2.5/3s
		return Ctx;
	};

	LevelConfigurations.SetNum(3);

	//L1：蓄力 1.2s（10→20）；环绕 1 颗 ×10 / 4s（cd 5）；隐身 2.5s（cd 5）
	LevelConfigurations[0].Attack = MakeAttack(10.f, 1.2f);
	LevelConfigurations[0].Skill = MakeOrbitSkill(5.f, 10.f, 4.f);
	LevelConfigurations[0].Move = MakeStealth(5.f, 2.5f);
	LevelConfigurations[0].AttackTimeline = MakeTimeline(0.8f, { MakeTimelineEvent(0.1f, TEXT("Fire")) });
	LevelConfigurations[0].SkillTimeline = MakeTimeline(0.5f, { MakeTimelineEvent(0.1f, TEXT("Spawn")) });
	LevelConfigurations[0].MoveTimeline = MakeTimeline(0.5f, { MakeTimelineEvent(0.05f, TEXT("Stealth")) });

	//L2：蓄力 0.9s（12→24）；环绕 2 颗 ×6 / 5s（cd 7）；隐身 3s（cd 5）
	LevelConfigurations[1].Attack = MakeAttack(12.f, 0.9f);
	LevelConfigurations[1].Skill = MakeOrbitSkill(7.f, 6.f, 5.f);
	LevelConfigurations[1].Move = MakeStealth(5.f, 3.f);
	LevelConfigurations[1].AttackTimeline = MakeTimeline(0.8f, { MakeTimelineEvent(0.1f, TEXT("Fire")) });
	LevelConfigurations[1].SkillTimeline = MakeTimeline(0.5f, { MakeTimelineEvent(0.1f, TEXT("Spawn")) });
	LevelConfigurations[1].MoveTimeline = MakeTimeline(0.5f, { MakeTimelineEvent(0.05f, TEXT("Stealth")) });

	//L3：蓄力 0.6s（15→30）；环绕 3 颗 ×5 / 6s + 连段合体（cd 9）；隐身 3.5s（cd 6）
	LevelConfigurations[2].Attack = MakeAttack(15.f, 0.6f);
	LevelConfigurations[2].Skill = MakeOrbitSkill(9.f, 5.f, 6.f);
	LevelConfigurations[2].Move = MakeStealth(6.f, 3.5f);
	LevelConfigurations[2].AttackTimeline = MakeTimeline(0.8f, { MakeTimelineEvent(0.1f, TEXT("Fire")) });
	LevelConfigurations[2].SkillTimeline = MakeTimeline(6.f, { MakeTimelineEvent(0.1f, TEXT("Spawn")) });
	LevelConfigurations[2].MoveTimeline = MakeTimeline(0.5f, { MakeTimelineEvent(0.05f, TEXT("Stealth")) });
	//L3 技能连段窗口（§3.4.1 / §8-8）：Spawn@0.1 后 6s 内（与环绕持续一致）可再按技能 → 合体
	LevelConfigurations[2].SkillComboWindows = { 6.f };

	//L1 镜像
	AttackConfiguration = LevelConfigurations[0].Attack;
	SkillConfiguration = LevelConfigurations[0].Skill;
	MoveConfiguration = LevelConfigurations[0].Move;

	//敌人开发：AI 行为标签（GDD 七标签：普攻 / 技能 / 位移）
	ApplyAITags({ FName(TEXT("Tags.AI.Ranged")) }, { FName(TEXT("Tags.AI.AOE")) }, { FName(TEXT("Tags.AI.Escape")) });
}

void UC_Glyph_Dewdrop::ActivateGlyph()
{
	//每次激活清理上一轮失效环绕物
	ActiveOrbiters.RemoveAll([](const TWeakObjectPtr<AC_GlyphProjectile>& Orbiter) { return !IsValid(Orbiter.Get()); });
	Super::ActivateGlyph();
}

FGlyphConfigurationContext UC_Glyph_Dewdrop::PreProcessContext_Implementation(EGlyphType BaseGlyphType, FGlyphConfigurationContext Context)
{
	//变位：为本位追加蓄力段（按变位刻印自身等级，§5.3.3 / §8-9）
	// L1：1 段 DamageRate 1.5（+50%）
	// L2：1 段 DamageRate 1.6（+60%）+ 范围扩大（CollisionSizeRate / SpawnActorSizeRate = 1.25）
	// L3：2 段 —— 第一段 DamageRate 1.25 + 体积 ×1.2，第二段 DamageRate 1.4（1.25 × 1.4 = 1.75 合计 +75%）+ 体积 ×1.25（合计 ×1.5）+ 蓄满击退 300
	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	if (LevelIndex == 0)
	{
		FGlyphChargeContext Stage;
		Stage.ChargeTime = VariantStageChargeTime;
		Stage.DamageRate = 1.5f;
		Context.ChargeContexts.Add(Stage);
	}
	else if (LevelIndex == 1)
	{
		FGlyphChargeContext Stage;
		Stage.ChargeTime = VariantStageChargeTime;
		Stage.DamageRate = 1.6f;
		Stage.CollisionSizeRate = VariantRangeExpandRate;
		Stage.SpawnActorSizeRate = VariantRangeExpandRate;
		Context.ChargeContexts.Add(Stage);
	}
	else
	{
		FGlyphChargeContext Stage1;
		Stage1.ChargeTime = VariantStageChargeTime;
		Stage1.DamageRate = 1.25f;
		Stage1.SpawnActorSizeRate = 1.2f;
		Context.ChargeContexts.Add(Stage1);

		FGlyphChargeContext Stage2;
		Stage2.ChargeTime = VariantStageChargeTime;
		Stage2.DamageRate = 1.4f;
		Stage2.SpawnActorSizeRate = 1.25f;
		Stage2.KnockbackDistance = 300.f;
		Context.ChargeContexts.Add(Stage2);
	}
	return Context;
}

void UC_Glyph_Dewdrop::HandleTimelineEvent(const FGlyphTimelineEvent& Event)
{
	if (Event.EventName == FName(TEXT("Fire")))
	{
		DoFire();
	}
	else if (Event.EventName == FName(TEXT("Spawn")))
	{
		DoSpawnOrbiters();
	}
	else if (Event.EventName == FName(TEXT("Stealth")))
	{
		DoStealth();
	}
}

void UC_Glyph_Dewdrop::DoFire()
{
	//直线水球：伤害 = Context.Damage（蓄力后 10→20 线性）；体积 = SpawnActorContext.Size（×1.0→1.5）
	const FGlyphSpawnActorContext& SpawnConfig = RunningConfiguration.SpawnActorContext;

	FGlyphProjectileParams Params;
	Params.Motion = EGlyphProjectileMotion::Linear;
	Params.Origin = GetOwnerLocation() + GetOwnerForward() * 50.f;
	Params.Direction = GetOwnerForward();
	Params.Speed = SpawnConfig.FireSpeed;
	Params.Range = SpawnConfig.Range;
	Params.Size = SpawnConfig.Size;
	Params.Damage = RunningConfiguration.Damage;
	Params.Attribute = RunningConfiguration.DamageAttribute != EGlyphAttribute::None ? RunningConfiguration.DamageAttribute : GlyphAttribute;
	Params.DamageEffect = DefaultDamageEffect;
	Params.PenetrateCount = 0;
	Params.KnockbackDistance = SpawnConfig.KnockbackDistance;   //变位 L3 蓄满叠加的击退
	Params.bIgnoreObstacle = RunningConfiguration.bIgnoreObstacle;
	SpawnProjectile(Params);
}

void UC_Glyph_Dewdrop::DoSpawnOrbiters()
{
	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	if (!LevelParams.IsValidIndex(LevelIndex)) return;
	const FDewdropLevelParams& Params = LevelParams[LevelIndex];
	const FGlyphSpawnActorContext& SpawnConfig = RunningConfiguration.SpawnActorContext;

	//清除已失效记录
	ActiveOrbiters.RemoveAll([](const TWeakObjectPtr<AC_GlyphProjectile>& Orbiter) { return !IsValid(Orbiter.Get()); });

	const int32 Count = FMath::Max(1, Params.OrbCount);
	const float Duration = RunningConfiguration.EffectTime > 0.f ? RunningConfiguration.EffectTime : 2.f;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FGlyphProjectileParams Projectile;
		Projectile.Motion = EGlyphProjectileMotion::Orbit;
		Projectile.Origin = GetOwnerLocation();
		Projectile.OrbitRadius = OrbitRadius;
		Projectile.OrbitAngleSpeed = OrbitAngleSpeed;
		Projectile.OrbitAngle = 360.f / static_cast<float>(Count) * Index;
		Projectile.Duration = Duration;
		Projectile.Size = SpawnConfig.Size;
		Projectile.Damage = SpawnConfig.Damage;
		Projectile.Attribute = SpawnConfig.DamageAttribute != EGlyphAttribute::None ? SpawnConfig.DamageAttribute : GlyphAttribute;
		Projectile.DamageEffect = DefaultDamageEffect;
		Projectile.PenetrateCount = 0;   //命中消耗（命中销毁）
		Projectile.bConsumeOnHit = true;
		Projectile.bIgnoreObstacle = RunningConfiguration.bIgnoreObstacle;

		if (AC_GlyphProjectile* Orbiter = SpawnProjectile(Projectile))
		{
			ActiveOrbiters.Add(Orbiter);
		}
	}

	//L3：开连段窗口（3s 内再次按技能 → ExecuteComboStage(1) 合体；过期则结算冷却并结束）
	if (Params.bCanMerge)
	{
		OpenComboWindow(0);
	}
}

void UC_Glyph_Dewdrop::ExecuteComboStage(int32 StageIndex)
{
	if (StageIndex != 1) return;
	DoMerge();
}

void UC_Glyph_Dewdrop::DoMerge()
{
	//灰盒美术（§8.1）：连段合体（非时间轴触发）表现通知
	OnTimelineNotify(FName(TEXT("Merge")));

	//合体：消耗剩余环绕水球 → 发射巨型水球（伤害 = 每颗 SpawnActorContext.Damage × 剩余颗数，最多 3 颗）
	int32 Remaining = 0;
	for (const TWeakObjectPtr<AC_GlyphProjectile>& OrbiterWeak : ActiveOrbiters)
	{
		AC_GlyphProjectile* Orbiter = OrbiterWeak.Get();
		if (IsValid(Orbiter))
		{
			Orbiter->Destroy();
			++Remaining;
		}
	}
	ActiveOrbiters.Reset();

	if (Remaining > 0)
	{
		const FGlyphSpawnActorContext& SpawnConfig = RunningConfiguration.SpawnActorContext;
		FGlyphProjectileParams Params;
		Params.Motion = EGlyphProjectileMotion::Linear;
		Params.Origin = GetOwnerLocation() + GetOwnerForward() * 50.f;
		Params.Direction = GetOwnerForward();
		Params.Speed = MergeSpeed;
		Params.Range = MergeRange;
		Params.Size = FVector(MergeSize, MergeSize, MergeSize);
		Params.Damage = SpawnConfig.Damage * FMath::Min(Remaining, 3);
		Params.Attribute = SpawnConfig.DamageAttribute != EGlyphAttribute::None ? SpawnConfig.DamageAttribute : GlyphAttribute;
		Params.DamageEffect = DefaultDamageEffect;
		Params.PenetrateCount = 0;             //无穿透
		Params.KnockbackDistance = MergeKnockback;
		Params.bIgnoreObstacle = RunningConfiguration.bIgnoreObstacle;
		SpawnProjectile(Params);
	}

	//合体段收尾：0.5s 后结束能力（冷却已由连段框架在段执行后结算）
	EndActionAfter(MergeActionTime);
}

void UC_Glyph_Dewdrop::DoStealth()
{
	//进入隐身（2/2.5/3s = EffectTime）；攻击或受击解除；L3 解隐攻击 ×1.5（ApplyDamageToTarget 按来源刻印等级判定）
	ApplyInvisible(GetOwnerCharacter(), RunningConfiguration.EffectTime);
}
