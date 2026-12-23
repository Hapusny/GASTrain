// Fill out your copyright notice in the Description page of Project Settings.


#include "Glyph/Glyphs/C_Glyph_FireScar.h"
#include "Glyph/Actors/C_GlyphProjectile.h"
#include "Glyph/Actors/C_GlyphField.h"
#include "GameplayEffect.h"
#include "UObject/ConstructorHelpers.h"

UC_Glyph_FireScar::UC_Glyph_FireScar()
{
	GlyphID = FName(TEXT("FireScar"));
	GlyphName = FName(TEXT("FireScar"));
	GlyphAttribute = EGlyphAttribute::Fire;
	MaxLevel = 3;

	static ConstructorHelpers::FClassFinder<UGameplayEffect> FireDOTFinder(TEXT("/Game/Game/AbilitySystem/Effect/DOT/GE_FireDOT"));
	if (FireDOTFinder.Succeeded()) FireDOTEffect = FireDOTFinder.Class;

	//变位：火痕放入变位槽时的灼烧层数（按变位等级 1/2/4）
	VariantFireDOTStacks = { 1, 2, 4 };

	//分级结构参数
	LevelParams.SetNum(3);
	LevelParams[0].bRadialAttack = false; LevelParams[0].bCrossProjectile = false; LevelParams[0].bTrailField = false;
	LevelParams[1].bRadialAttack = false; LevelParams[1].bCrossProjectile = true;  LevelParams[1].bTrailField = false;
	LevelParams[2].bRadialAttack = true;  LevelParams[2].bCrossProjectile = false; LevelParams[2].bTrailField = true;

	auto MakeCtx = [](float Damage, const FVector& Size, float Cooldown = 0.f, float MoveFactor = 0.f, float EffectTime = 0.f)
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Cooldown = Cooldown;
		Ctx.Damage = Damage;
		Ctx.DamageAttribute = EGlyphAttribute::Fire;
		Ctx.CollisionSize = Size;
		Ctx.MoveFactor = MoveFactor;
		Ctx.EffectTime = EffectTime;
		return Ctx;
	};
	auto MakeQiSpawn = [](float Damage, const FVector& Size)
	{
		FGlyphSpawnActorContext Spawn;
		Spawn.Damage = Damage;
		Spawn.DamageAttribute = EGlyphAttribute::Fire;
		Spawn.FireSpeed = 1200.f;      //12m/s
		Spawn.Range = 800.f;           //8m
		Spawn.Size = Size;
		return Spawn;
	};

	const FVector AttackSize(300.f, 120.f, 120.f);
	const FVector RadialSize(300.f, 300.f, 300.f);
	const FVector SkillSize(300.f, 150.f, 150.f);
	const FVector MoveSize(300.f, 120.f, 120.f);
	const FVector SwordQiSize(0.8f, 0.8f, 0.8f);
	const FVector CrossSwordQiSize(0.35f, 0.35f, 0.35f);   //L2 十字剑气再收窄（0.8 → 0.5 → 0.35）

	LevelConfigurations.SetNum(3);

	//L1：前方斩 10；劈砍 10 + 剑气 10（cd 6）；突刺 2m / 10（cd 6）
	LevelConfigurations[0].Attack = MakeCtx(10.f, AttackSize);
	LevelConfigurations[0].Skill = MakeCtx(10.f, SkillSize, 6.f);
	LevelConfigurations[0].Skill.SpawnActorContext = MakeQiSpawn(10.f, SwordQiSize);
	LevelConfigurations[0].Move = MakeCtx(10.f, MoveSize, 6.f, 200.f);
	LevelConfigurations[0].AttackTimeline = MakeTimeline(1.f, { MakeTimelineEvent(0.4f, TEXT("Hit")) });
	LevelConfigurations[0].SkillTimeline = MakeTimeline(1.f, { MakeTimelineEvent(0.2f, TEXT("Strike")) });
	LevelConfigurations[0].MoveTimeline = MakeTimeline(1.f, { MakeTimelineEvent(0.05f, TEXT("Thrust")) });

	//L2：2 连 ×6；劈砍 12 + 十字剑气 12（cd 8）；突刺 3m / 12（cd 6）
	LevelConfigurations[1].Attack = MakeCtx(6.f, AttackSize);
	LevelConfigurations[1].Skill = MakeCtx(12.f, SkillSize, 8.f);
	LevelConfigurations[1].Skill.SpawnActorContext = MakeQiSpawn(12.f, CrossSwordQiSize);
	LevelConfigurations[1].Move = MakeCtx(12.f, MoveSize, 6.f, 300.f);
	LevelConfigurations[1].AttackTimeline = MakeTimeline(1.f, { MakeTimelineEvent(0.25f, TEXT("Hit")), MakeTimelineEvent(0.75f, TEXT("Hit")) });
	LevelConfigurations[1].SkillTimeline = MakeTimeline(1.f, { MakeTimelineEvent(0.2f, TEXT("Strike")) });
	LevelConfigurations[1].MoveTimeline = MakeTimeline(1.f, { MakeTimelineEvent(0.05f, TEXT("Thrust")) });

	//L3：周身斩 15；3 段横斩 ×5（3 道剑气，cd 10）；突刺 4m / 15 + 剑痕场 2s（cd 6）
	LevelConfigurations[2].Attack = MakeCtx(15.f, RadialSize);
	LevelConfigurations[2].Skill = MakeCtx(5.f, SkillSize, 10.f);
	LevelConfigurations[2].Skill.SpawnActorContext = MakeQiSpawn(5.f, SwordQiSize);
	LevelConfigurations[2].Move = MakeCtx(15.f, MoveSize, 6.f, 400.f, 2.f);
	LevelConfigurations[2].AttackTimeline = MakeTimeline(1.f, { MakeTimelineEvent(0.5f, TEXT("Hit")) });
	LevelConfigurations[2].SkillTimeline = MakeTimeline(1.f, {
		MakeTimelineEvent(0.15f, TEXT("Stage")),
		MakeTimelineEvent(0.5f, TEXT("Stage")),
		MakeTimelineEvent(0.85f, TEXT("Stage")) });
	LevelConfigurations[2].MoveTimeline = MakeTimeline(1.f, { MakeTimelineEvent(0.05f, TEXT("Thrust")) });

	//L1 镜像（Heal 门槛 / HUD 仍读旧三套配置）
	AttackConfiguration = LevelConfigurations[0].Attack;
	SkillConfiguration = LevelConfigurations[0].Skill;
	MoveConfiguration = LevelConfigurations[0].Move;

	//敌人开发：AI 行为标签（GDD 七标签：普攻 / 技能 / 位移）
	ApplyAITags({ FName(TEXT("Tags.AI.Melee")) }, { FName(TEXT("Tags.AI.Ranged")) }, { FName(TEXT("Tags.AI.Dash")) });
}

void UC_Glyph_FireScar::HandleTimelineEvent(const FGlyphTimelineEvent& Event)
{
	if (Event.EventName == FName(TEXT("Hit")))
	{
		DoAttackHit();
	}
	else if (Event.EventName == FName(TEXT("Strike")) || Event.EventName == FName(TEXT("Stage")))
	{
		DoSkillStrike();
	}
	else if (Event.EventName == FName(TEXT("Thrust")))
	{
		DoThrust();
	}
}

void UC_Glyph_FireScar::DoAttackHit()
{
	//普攻：L1/L2 前方盒判定；L3 以自身为圆心球判定（CollisionSize.X = 半径）
	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	const bool bRadial = LevelParams.IsValidIndex(LevelIndex) && LevelParams[LevelIndex].bRadialAttack;
	const TArray<AActor*> Targets = bRadial
		? HitCheckRadialSphere(RunningConfiguration, true)
		: HitCheckForwardBox(RunningConfiguration, true);
	ApplyDamageToTargets(Targets, RunningConfiguration.Damage, RunningConfiguration.DamageAttribute, DefaultDamageEffect);
}

void UC_Glyph_FireScar::DoSkillStrike()
{
	//前方劈砍命中
	const TArray<AActor*> Targets = HitCheckForwardBox(RunningConfiguration, true);
	ApplyDamageToTargets(Targets, RunningConfiguration.Damage, RunningConfiguration.DamageAttribute, DefaultDamageEffect);

	//剑气投射物（12m/s、8m；L2 十字判定）；L3 每段 1 道共 3 道
	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	const bool bCross = LevelParams.IsValidIndex(LevelIndex) && LevelParams[LevelIndex].bCrossProjectile;
	const FGlyphSpawnActorContext& SpawnConfig = RunningConfiguration.SpawnActorContext;

	FGlyphProjectileParams Params;
	Params.Motion = EGlyphProjectileMotion::Linear;
	Params.Origin = GetOwnerLocation()
		+ GetOwnerForward() * (RunningConfiguration.HitBoxForwardOffset + 50.f)
		+ FVector(0.f, 0.f, RunningConfiguration.HitBoxElevationOffset);
	Params.Direction = GetOwnerForward();
	Params.Speed = SpawnConfig.FireSpeed;
	Params.Range = SpawnConfig.Range;
	Params.Size = SpawnConfig.Size;
	Params.Damage = SpawnConfig.Damage;
	Params.Attribute = SpawnConfig.DamageAttribute != EGlyphAttribute::None ? SpawnConfig.DamageAttribute : RunningConfiguration.DamageAttribute;
	Params.DamageEffect = DefaultDamageEffect;
	Params.PenetrateCount = 0;
	Params.CollisionShape = bCross ? EGlyphProjectileShape::Cross : EGlyphProjectileShape::Sphere;
	Params.bIgnoreObstacle = RunningConfiguration.bIgnoreObstacle;
	SpawnProjectile(Params);
}

void UC_Glyph_FireScar::DoThrust()
{
	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	const FVector Forward = GetOwnerForward();
	const FVector StartLocation = GetOwnerLocation();

	//前方命中（位移配置）
	const TArray<AActor*> Targets = HitCheckForwardBox(RunningConfiguration, true);
	ApplyDamageToTargets(Targets, RunningConfiguration.Damage, RunningConfiguration.DamageAttribute, DefaultDamageEffect);

	//向前突刺（Sweep，距离 = MoveFactor）
	FGlyphMoveRequest Move;
	Move.Direction = Forward;
	Move.Distance = RunningConfiguration.MoveFactor;
	Move.Duration = ThrustDuration;
	Move.Mode = EGlyphMoveMode::Sweep;
	MoveOwner(Move);

	//L3：沿突刺路径生成剑痕场（宽 1.5m、2s、每秒 3 次、每次 2 点）
	if (LevelParams.IsValidIndex(LevelIndex) && LevelParams[LevelIndex].bTrailField)
	{
		FGlyphFieldParams Field;
		Field.Shape = EGlyphFieldShape::Segment;
		Field.SegmentStart = StartLocation;
		Field.SegmentEnd = StartLocation + Forward * RunningConfiguration.MoveFactor;
		Field.Width = TrailFieldWidth;
		Field.Duration = RunningConfiguration.EffectTime > 0.f ? RunningConfiguration.EffectTime : 2.f;
		Field.TickInterval = TrailFieldTickInterval;
		Field.DamagePerTick = TrailFieldDamagePerTick;
		Field.Attribute = RunningConfiguration.DamageAttribute;
		Field.DamageEffect = DefaultDamageEffect;
		SpawnField(Field);
	}
}

void UC_Glyph_FireScar::BaseEventReceived_Implementation(EBaseEventType EventType, const FGlyphEventContext& Context)
{
	//变位：命中目标附加火属性持续伤害（层数按变位刻印自身等级 1/2/4）
	if (EventType != EBaseEventType::OnHit || !IsValid(Context.HitActor)) return;

	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	const int32 Stacks = VariantFireDOTStacks.IsValidIndex(LevelIndex) ? VariantFireDOTStacks[LevelIndex] : 0;
	if (Stacks <= 0) return;

	ApplyStackedEffect(Context.HitActor, FireDOTEffect, Stacks, FireDOTDuration, FireDOTDamagePerStack);
}
