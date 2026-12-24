// Fill out your copyright notice in the Description page of Project Settings.


#include "Glyph/Glyphs/C_Glyph_Gravel.h"
#include "Glyph/Actors/C_GlyphProjectile.h"
#include "Glyph/Actors/C_GlyphField.h"

UC_Glyph_Gravel::UC_Glyph_Gravel()
{
	GlyphID = FName(TEXT("Gravel"));
	GlyphName = FName(TEXT("Gravel"));
	GlyphAttribute = EGlyphAttribute::Soil;
	MaxLevel = 3;

	//分级结构参数
	LevelParams.SetNum(3);
	LevelParams[0].ArrowCount = 1; LevelParams[0].SlowPercent = 0.20f; LevelParams[0].RootDuration = 0.f; LevelParams[0].bEmergeDamage = false;
	LevelParams[1].ArrowCount = 2; LevelParams[1].SlowPercent = 0.25f; LevelParams[1].RootDuration = 0.f; LevelParams[1].bEmergeDamage = false;
	LevelParams[2].ArrowCount = 3; LevelParams[2].SlowPercent = 0.f;   LevelParams[2].RootDuration = 1.f; LevelParams[2].bEmergeDamage = true;

	auto MakeArrow = [this](float Damage)
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Damage = Damage;
		Ctx.DamageAttribute = EGlyphAttribute::Soil;
		Ctx.CollisionSize = FVector(200.f, 100.f, 100.f);
		FGlyphSpawnActorContext Spawn;
		Spawn.Damage = Damage;
		Spawn.DamageAttribute = EGlyphAttribute::Soil;
		Spawn.FireSpeed = 1800.f;   //18m/s
		Spawn.Range = 400.f;        //瞬发 4m；蓄满 ×3 → 12m（ChargeRangeRate 3.0，部分蓄力线性）
		Spawn.Size = FVector(0.6f, 0.6f, 0.6f);
		Ctx.SpawnActorContext = Spawn;

		//蓄力射箭：蓄满影响箭矢的伤害、速度和射程（部分蓄力线性）
		FGlyphChargeContext Charge;
		Charge.ChargeTime = AttackChargeTime;
		Charge.DamageRate = ChargeDamageRate;
		Charge.SpawnActorSpeedRate = ChargeSpeedRate;
		Charge.SpawnActorRangeRate = ChargeRangeRate;
		Ctx.ChargeContexts.Add(Charge);
		return Ctx;
	};
	auto MakeSlowField = []()
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Cooldown = 8.f;
		Ctx.DamageAttribute = EGlyphAttribute::Soil;
		Ctx.CollisionSize = FVector(300.f, 300.f, 300.f);   //半径 3m
		Ctx.EffectTime = 2.f;                                //持续 2s
		return Ctx;
	};
	auto MakeBurrow = [](float Duration, float Distance, float EmergeDamage = 0.f)
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Cooldown = 6.f;
		Ctx.Damage = EmergeDamage;                           //L3 破土伤害 10
		Ctx.DamageAttribute = EGlyphAttribute::Soil;
		Ctx.CollisionSize = FVector(100.f, 100.f, 100.f);
		Ctx.MoveFactor = Distance;                           //600 cm/s × 持续
		Ctx.EffectTime = Duration;
		return Ctx;
	};

	const FGlyphTimeline FireTimeline = MakeTimeline(0.8f, { MakeTimelineEvent(0.2f, TEXT("Fire")) });
	const FGlyphTimeline FieldTimeline = MakeTimeline(0.3f, { MakeTimelineEvent(0.05f, TEXT("Field")) });

	LevelConfigurations.SetNum(3);

	//L1：箭 1×10；减速场 3m/2s/20%（cd 8）；遁地 1.2s（cd 6）
	LevelConfigurations[0].Attack = MakeArrow(10.f);
	LevelConfigurations[0].Skill = MakeSlowField();
	LevelConfigurations[0].Move = MakeBurrow(1.2f, 600.f);
	LevelConfigurations[0].AttackTimeline = FireTimeline;
	LevelConfigurations[0].SkillTimeline = FieldTimeline;
	LevelConfigurations[0].MoveTimeline = MakeTimeline(1.2f, { MakeTimelineEvent(0.f, TEXT("Burrow")), MakeTimelineEvent(1.2f, TEXT("Emerge")) });

	//L2：上下错位 2×6；减速场 3m/2s/25%（cd 8）；遁地 1.4s（cd 6）
	LevelConfigurations[1].Attack = MakeArrow(6.f);
	LevelConfigurations[1].Skill = MakeSlowField();
	LevelConfigurations[1].Move = MakeBurrow(1.4f, 720.f);
	LevelConfigurations[1].AttackTimeline = FireTimeline;
	LevelConfigurations[1].SkillTimeline = FieldTimeline;
	LevelConfigurations[1].MoveTimeline = MakeTimeline(1.4f, { MakeTimelineEvent(0.f, TEXT("Burrow")), MakeTimelineEvent(1.4f, TEXT("Emerge")) });

	//L3：品字 3×5；禁锢场 3m/2s 禁锢 1s（cd 8）；遁地 1.6s + 破土 10 点/2m（cd 6）
	LevelConfigurations[2].Attack = MakeArrow(5.f);
	LevelConfigurations[2].Skill = MakeSlowField();
	LevelConfigurations[2].Move = MakeBurrow(1.6f, 900.f, 10.f);
	LevelConfigurations[2].AttackTimeline = FireTimeline;
	LevelConfigurations[2].SkillTimeline = FieldTimeline;
	LevelConfigurations[2].MoveTimeline = MakeTimeline(1.6f, { MakeTimelineEvent(0.f, TEXT("Burrow")), MakeTimelineEvent(1.6f, TEXT("Emerge")) });

	//L1 镜像
	AttackConfiguration = LevelConfigurations[0].Attack;
	SkillConfiguration = LevelConfigurations[0].Skill;
	MoveConfiguration = LevelConfigurations[0].Move;

	//敌人开发：AI 行为标签（GDD 七标签：普攻 / 技能 / 位移）
	ApplyAITags({ FName(TEXT("Tags.AI.Ranged")) }, { FName(TEXT("Tags.AI.AOE")) }, { FName(TEXT("Tags.AI.Dash")) });
}

void UC_Glyph_Gravel::ActivateGlyph()
{
	//每次激活重置破土标记（早于 Super 的同步事件派发）
	bEmerged = false;
	Super::ActivateGlyph();
}

void UC_Glyph_Gravel::HandleTimelineEvent(const FGlyphTimelineEvent& Event)
{
	if (Event.EventName == FName(TEXT("Fire")))
	{
		DoFire();
	}
	else if (Event.EventName == FName(TEXT("Field")))
	{
		DoField();
	}
	else if (Event.EventName == FName(TEXT("Burrow")))
	{
		DoBurrow();
	}
	else if (Event.EventName == FName(TEXT("Emerge")))
	{
		DoEmerge();
	}
}

void UC_Glyph_Gravel::DoFire()
{
	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	if (!LevelParams.IsValidIndex(LevelIndex)) return;
	const FGravelLevelParams& Params = LevelParams[LevelIndex];
	const FGlyphSpawnActorContext& SpawnConfig = RunningConfiguration.SpawnActorContext;

	const FVector Forward = GetOwnerForward();
	const FVector BaseOrigin = GetOwnerLocation()
		+ Forward * (RunningConfiguration.HitBoxForwardOffset + 50.f)
		+ FVector(0.f, 0.f, RunningConfiguration.HitBoxElevationOffset);

	//箭矢偏移：L1 单支；L2 上下错位 2 支；L3 品字 3 支
	TArray<FVector> Offsets;
	switch (FMath::Clamp(Params.ArrowCount, 1, 3))
	{
	case 2:
		Offsets.Add(FVector(0.f, 0.f, VerticalSpread));
		Offsets.Add(FVector(0.f, 0.f, -VerticalSpread));
		break;
	case 3:
		Offsets.Add(FVector(0.f, -LateralSpread, VerticalSpread));
		Offsets.Add(FVector(0.f, LateralSpread, VerticalSpread));
		Offsets.Add(FVector(0.f, 0.f, -VerticalSpread));
		break;
	default:
		Offsets.Add(FVector::ZeroVector);
		break;
	}

	for (const FVector& Offset : Offsets)
	{
		FGlyphProjectileParams Projectile;
		Projectile.Motion = EGlyphProjectileMotion::Linear;
		Projectile.Origin = BaseOrigin + Offset;
		Projectile.Direction = Forward;
		Projectile.Speed = SpawnConfig.FireSpeed;
		Projectile.Range = SpawnConfig.Range;
		Projectile.Size = SpawnConfig.Size;
		Projectile.Damage = SpawnConfig.Damage;
		Projectile.Attribute = SpawnConfig.DamageAttribute != EGlyphAttribute::None ? SpawnConfig.DamageAttribute : RunningConfiguration.DamageAttribute;
		Projectile.DamageEffect = DefaultDamageEffect;
		Projectile.PenetrateCount = 0;
		Projectile.bIgnoreObstacle = RunningConfiguration.bIgnoreObstacle;
		SpawnProjectile(Projectile);
	}
}

void UC_Glyph_Gravel::DoField()
{
	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	if (!LevelParams.IsValidIndex(LevelIndex)) return;
	const FGravelLevelParams& Params = LevelParams[LevelIndex];

	//周身球形场：半径 = CollisionSize.X（3m）；持续 = EffectTime（2s）
	FGlyphFieldParams Field;
	Field.Shape = EGlyphFieldShape::Sphere;
	Field.Location = GetOwnerLocation();
	Field.Radius = FMath::Max(50.f, RunningConfiguration.CollisionSize.X);
	Field.Duration = RunningConfiguration.EffectTime > 0.f ? RunningConfiguration.EffectTime : 2.f;
	Field.TickInterval = FieldTickInterval;
	Field.Attribute = GlyphAttribute;
	Field.DamageEffect = DefaultDamageEffect;
	Field.SlowPercent = Params.SlowPercent;
	Field.RootDuration = Params.RootDuration;
	SpawnField(Field);
}

void UC_Glyph_Gravel::DoBurrow()
{
	const float Duration = FMath::Max(0.05f, RunningConfiguration.EffectTime);

	//不再强制位移：原地遁地（时长 = EffectTime；时间轴末 Emerge 事件结算破土并结束）
	//再按位移键：提前破土并结束（窗口随执行结束自动关闭）
	TWeakObjectPtr<UC_Glyph_Gravel> WeakThis(this);
	OpenInputWindow(EGlyphType::MoveBase, Duration, [WeakThis](int32)
	{
		UC_Glyph_Gravel* Glyph = WeakThis.Get();
		if (!IsValid(Glyph)) return;
		Glyph->DoEmerge();
		//灰盒美术（§8.1）：非时间轴触发的提前破土表现通知
		Glyph->OnTimelineNotify(FName(TEXT("EmergeEarly")));
		Glyph->EndAction();
	});
}

void UC_Glyph_Gravel::DoEmerge()
{
	if (bEmerged) return;
	bEmerged = true;

	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	if (!LevelParams.IsValidIndex(LevelIndex) || !LevelParams[LevelIndex].bEmergeDamage) return;

	//L3 破土：以自身为中心 2m 范围、Config.Damage（10 点）
	ApplyAreaDamage(GetOwnerLocation(), EmergeRadius, RunningConfiguration.Damage, RunningConfiguration.DamageAttribute, DefaultDamageEffect);
}

void UC_Glyph_Gravel::BaseEventReceived_Implementation(EBaseEventType EventType, const FGlyphEventContext& EventContext)
{
	//变位：在命中位置生成减速 / 流沙场（半径 2m、2s；按变位等级取数值）
	if (EventType != EBaseEventType::OnHit) return;

	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	if (!LevelParams.IsValidIndex(LevelIndex)) return;
	const FGravelLevelParams& Params = LevelParams[LevelIndex];

	FVector Location = EventContext.EventLocation;
	if (Location.IsNearlyZero() && IsValid(EventContext.HitActor))
	{
		Location = EventContext.HitActor->GetActorLocation();
	}
	if (Location.IsNearlyZero()) return;

	FGlyphFieldParams Field;
	Field.Shape = EGlyphFieldShape::Sphere;
	Field.Location = Location;
	Field.Radius = VariantFieldRadius;
	Field.Duration = VariantFieldDuration;
	Field.TickInterval = FieldTickInterval;
	Field.Attribute = GlyphAttribute;
	Field.DamageEffect = DefaultDamageEffect;
	Field.SlowPercent = Params.SlowPercent;
	Field.RootDuration = Params.RootDuration;
	SpawnField(Field);
}
