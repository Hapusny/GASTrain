// Fill out your copyright notice in the Description page of Project Settings.


#include "Glyph/Glyphs/C_Glyph_Zephyr.h"
#include "Glyph/Actors/C_GlyphProjectile.h"
#include "Glyph/Actors/C_GlyphField.h"
#include "Character/C_BaseCharacter.h"

UC_Glyph_Zephyr::UC_Glyph_Zephyr()
{
	GlyphID = FName(TEXT("Zephyr"));
	GlyphName = FName(TEXT("Zephyr"));
	GlyphAttribute = EGlyphAttribute::Wind;
	MaxLevel = 3;

	//分级结构参数
	LevelParams.SetNum(3);
	LevelParams[0].DartCount = 1; LevelParams[0].bHoming = false; LevelParams[0].PullSpeed = 300.f; LevelParams[0].bExplodeOnEnd = false; LevelParams[0].FieldCenterDistance = 400.f;
	LevelParams[1].DartCount = 1; LevelParams[1].bHoming = false; LevelParams[1].PullSpeed = 500.f; LevelParams[1].bExplodeOnEnd = false; LevelParams[1].FieldCenterDistance = 450.f;
	LevelParams[2].DartCount = 3; LevelParams[2].bHoming = true;  LevelParams[2].PullSpeed = 500.f; LevelParams[2].bExplodeOnEnd = true;  LevelParams[2].FieldCenterDistance = 500.f;

	auto MakeAttack = [](float Damage)
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Damage = Damage;
		Ctx.DamageAttribute = EGlyphAttribute::Wind;
		Ctx.CollisionSize = FVector(200.f, 100.f, 100.f);
		return Ctx;
	};
	auto MakeHealDart = [](float Damage)
	{
		FGlyphSpawnActorContext Spawn;
		Spawn.Damage = Damage;
		Spawn.DamageAttribute = EGlyphAttribute::Wind;
		Spawn.FireSpeed = 2000.f;   //20m/s
		Spawn.Range = 1200.f;       //12m
		Spawn.Size = FVector(0.6f, 0.6f, 0.6f);
		return Spawn;
	};
	auto MakeSkill = [](float Cooldown, float EndDamage, float Duration, float FieldRadius)
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Cooldown = Cooldown;
		Ctx.Damage = EndDamage;     //仅 L3 爆散伤害
		Ctx.DamageAttribute = EGlyphAttribute::Wind;
		Ctx.CollisionSize = FVector(FieldRadius, FieldRadius, FieldRadius); //X = 风场半径（圆心距施法者 = FieldCenterDistance）
		Ctx.EffectTime = Duration;
		return Ctx;
	};
	auto MakeMove = [](float Cooldown, float Distance)
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Cooldown = Cooldown;
		Ctx.DamageAttribute = EGlyphAttribute::Wind;
		Ctx.CollisionSize = FVector(100.f, 100.f, 100.f);
		Ctx.MoveFactor = Distance;
		Ctx.EffectTime = 0.5f;
		return Ctx;
	};

	LevelConfigurations.SetNum(3);

	//L1：飞镖 1×10；风场 圆心前方 4m / 半径 3m / 2s / 牵引中（cd 8）；腾跃 3m（cd 6）
	LevelConfigurations[0].Attack = MakeAttack(10.f);
	LevelConfigurations[0].Attack.SpawnActorContext = MakeHealDart(10.f);
	LevelConfigurations[0].Skill = MakeSkill(8.f, 0.f, 2.f, 300.f);
	LevelConfigurations[0].Move = MakeMove(6.f, 300.f);
	LevelConfigurations[0].AttackTimeline = MakeTimeline(0.5f, {
		MakeTimelineEvent(0.f, TEXT("Begin")),
		MakeTimelineEvent(0.15f, TEXT("Throw")) });
	LevelConfigurations[0].SkillTimeline = MakeTimeline(0.5f, {
		MakeTimelineEvent(0.f, TEXT("Begin")),
		MakeTimelineEvent(0.1f, TEXT("Field")) });
	LevelConfigurations[0].MoveTimeline = MakeTimeline(0.5f, {
		MakeTimelineEvent(0.f, TEXT("Begin")),
		MakeTimelineEvent(0.05f, TEXT("Leap")) });

	//L2：连射 2×6；风场 圆心前方 4.5m / 半径 3.5m / 2.5s / 牵引强（cd 10）；腾跃 4m（cd 6）
	LevelConfigurations[1].Attack = MakeAttack(6.f);
	LevelConfigurations[1].Attack.SpawnActorContext = MakeHealDart(6.f);
	LevelConfigurations[1].Skill = MakeSkill(10.f, 0.f, 2.5f, 350.f);
	LevelConfigurations[1].Move = MakeMove(6.f, 400.f);
	LevelConfigurations[1].AttackTimeline = MakeTimeline(0.5f, {
		MakeTimelineEvent(0.f, TEXT("Begin")),
		MakeTimelineEvent(0.1f, TEXT("Throw")),
		MakeTimelineEvent(0.25f, TEXT("Throw")) });
	LevelConfigurations[1].SkillTimeline = MakeTimeline(0.5f, {
		MakeTimelineEvent(0.f, TEXT("Begin")),
		MakeTimelineEvent(0.1f, TEXT("Field")) });
	LevelConfigurations[1].MoveTimeline = MakeTimeline(0.5f, {
		MakeTimelineEvent(0.f, TEXT("Begin")),
		MakeTimelineEvent(0.05f, TEXT("Leap")) });

	//L3：扇形 3×5 追踪；风场 圆心前方 5m / 半径 4m / 3s / 牵引强 + 结束爆散 15 击飞（cd 12）；腾跃 5m（cd 8）
	LevelConfigurations[2].Attack = MakeAttack(5.f);
	LevelConfigurations[2].Attack.SpawnActorContext = MakeHealDart(5.f);
	LevelConfigurations[2].Skill = MakeSkill(12.f, 15.f, 3.f, 400.f);
	LevelConfigurations[2].Move = MakeMove(8.f, 500.f);
	LevelConfigurations[2].AttackTimeline = MakeTimeline(0.5f, {
		MakeTimelineEvent(0.f, TEXT("Begin")),
		MakeTimelineEvent(0.15f, TEXT("Throw")) });
	LevelConfigurations[2].SkillTimeline = MakeTimeline(0.5f, {
		MakeTimelineEvent(0.f, TEXT("Begin")),
		MakeTimelineEvent(0.1f, TEXT("Field")) });
	LevelConfigurations[2].MoveTimeline = MakeTimeline(0.5f, {
		MakeTimelineEvent(0.f, TEXT("Begin")),
		MakeTimelineEvent(0.05f, TEXT("Leap")) });

	//L1 镜像
	AttackConfiguration = LevelConfigurations[0].Attack;
	SkillConfiguration = LevelConfigurations[0].Skill;
	MoveConfiguration = LevelConfigurations[0].Move;

	//敌人开发：AI 行为标签（GDD 七标签：普攻 / 技能 / 位移）
	ApplyAITags({ FName(TEXT("Tags.AI.Ranged")) }, { FName(TEXT("Tags.AI.AOE")) }, { FName(TEXT("Tags.AI.Dash")) });
}

FGlyphConfigurationContext UC_Glyph_Zephyr::PreProcessContext_Implementation(EGlyphType BaseGlyphType, FGlyphConfigurationContext Context)
{
	//变位：动作 / 移速加快 +10/12/15%（按变位刻印自身等级，§5.3.5）
	static const float Rates[3] = { 1.10f, 1.12f, 1.15f };
	const float Rate = Rates[FMath::Clamp(CurrentLevel, 1, 3) - 1];
	Context.MontageRate *= Rate;
	Context.MoveSpeedRate *= Rate;
	return Context;
}

void UC_Glyph_Zephyr::HandleTimelineEvent(const FGlyphTimelineEvent& Event)
{
	if (Event.EventName == FName(TEXT("Begin")))
	{
		ApplyVariantMoveSpeed();
	}
	else if (Event.EventName == FName(TEXT("Throw")))
	{
		DoThrow();
	}
	else if (Event.EventName == FName(TEXT("Field")))
	{
		DoField();
	}
	else if (Event.EventName == FName(TEXT("Leap")))
	{
		DoLeap();
	}
}

void UC_Glyph_Zephyr::ApplyVariantMoveSpeed()
{
	//变位改写的移速倍率：施放后持续 VariantMoveSpeedDuration 秒（独立来源，不随执行结束移除；重复施放刷新；刻印被替换后自动失效）
	const float Rate = RunningConfiguration.MoveSpeedRate;
	if (FMath::IsNearlyEqual(Rate, 1.f)) return;
	AC_BaseCharacter* OwnerCharacter = GetOwnerCharacter();
	if (!IsValid(OwnerCharacter)) return;

	if (!IsValid(VariantBuffSource)) VariantBuffSource = NewObject<UC_ZephyrSpeedBuffSource>(this);
	OwnerCharacter->AddMoveSpeedModifier(VariantBuffSource, Rate, VariantMoveSpeedDuration);
}

void UC_Glyph_Zephyr::DoThrow()
{
	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	if (!LevelParams.IsValidIndex(LevelIndex)) return;
	const FZephyrLevelParams& Params = LevelParams[LevelIndex];
	const FGlyphSpawnActorContext& SpawnConfig = RunningConfiguration.SpawnActorContext;

	const FVector Forward = GetOwnerForward();
	const FVector Origin = GetOwnerLocation()
		+ Forward * (RunningConfiguration.HitBoxForwardOffset + 50.f)
		+ FVector(0.f, 0.f, RunningConfiguration.HitBoxElevationOffset);

	//L3 扇形：每发间隔 FanAngleDeg，对称展开
	const int32 Count = FMath::Max(1, Params.DartCount);
	TArray<FVector> Directions;
	Directions.Reserve(Count);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const float AngleDeg = Count > 1 ? FanAngleDeg * (Index - (Count - 1) * 0.5f) : 0.f;
		Directions.Add(Forward.RotateAngleAxis(AngleDeg, FVector::UpVector));
	}

	FGlyphProjectileParams BaseParams;
	BaseParams.Motion = Params.bHoming ? EGlyphProjectileMotion::Homing : EGlyphProjectileMotion::Linear;
	BaseParams.Origin = Origin;
	BaseParams.Speed = SpawnConfig.FireSpeed;
	BaseParams.Range = SpawnConfig.Range;
	BaseParams.Size = SpawnConfig.Size;
	BaseParams.Damage = SpawnConfig.Damage;
	BaseParams.Attribute = SpawnConfig.DamageAttribute != EGlyphAttribute::None ? SpawnConfig.DamageAttribute : RunningConfiguration.DamageAttribute;
	BaseParams.DamageEffect = DefaultDamageEffect;
	BaseParams.PenetrateCount = 0;
	BaseParams.bIgnoreObstacle = RunningConfiguration.bIgnoreObstacle;
	FireProjectileVolley(BaseParams, Directions, 0.f);
}

void UC_Glyph_Zephyr::DoField()
{
	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	if (!LevelParams.IsValidIndex(LevelIndex)) return;
	const FZephyrLevelParams& Params = LevelParams[LevelIndex];

	//风场：半径 = CollisionSize.X（3/3.5/4m），圆心在正前方 FieldCenterDistance（4/4.5/5m）
	const float FieldRadius = FMath::Max(50.f, RunningConfiguration.CollisionSize.X);
	const FVector Center = GetOwnerLocation() + GetOwnerForward() * Params.FieldCenterDistance;

	FGlyphFieldParams Field;
	Field.Shape = EGlyphFieldShape::Sphere;
	Field.Location = Center;
	Field.Radius = FieldRadius;
	Field.Duration = RunningConfiguration.EffectTime > 0.f ? RunningConfiguration.EffectTime : 2.f;
	Field.TickInterval = 0.f;   //无周期伤害 / 状态，仅牵引与结束爆散
	Field.Attribute = RunningConfiguration.DamageAttribute;
	Field.DamageEffect = DefaultDamageEffect;
	Field.PullSpeed = Params.PullSpeed;
	Field.bExplodeOnEnd = Params.bExplodeOnEnd;
	Field.EndDamage = RunningConfiguration.Damage;   //L3 = 15
	Field.EndKnockback = ExplodeKnockback;
	Field.EndLaunchZ = ExplodeLaunchZ;
	SpawnField(Field);
}

void UC_Glyph_Zephyr::DoLeap()
{
	//向前腾跃（Sweep，距离 = MoveFactor = 3/4/5m）+ Z 轴抛物线（LeapArcHeight）
	FGlyphMoveRequest Move;
	Move.Direction = GetOwnerForward();
	Move.Distance = RunningConfiguration.MoveFactor;
	Move.Duration = LeapDuration;
	Move.Mode = EGlyphMoveMode::Sweep;
	Move.ArcHeight = LeapArcHeight;
	MoveOwner(Move);
}
