// Fill out your copyright notice in the Description page of Project Settings.


#include "Glyph/Glyphs/C_Glyph_Echo.h"
#include "Glyph/Actors/C_GlyphProjectile.h"

UC_Glyph_Echo::UC_Glyph_Echo()
{
	GlyphID = FName(TEXT("Echo"));
	GlyphName = FName(TEXT("Echo"));
	GlyphAttribute = EGlyphAttribute::Wind;
	MaxLevel = 3;

	VariantDamageRatios = { 0.35f, 0.40f, 0.50f };

	//分级结构参数
	LevelParams.SetNum(3);
	LevelParams[0].BounceCount = 1; LevelParams[0].BounceDamage = 5.f; LevelParams[0].bBounceArea = false; LevelParams[0].KnockbackDistance = 150.f;
	LevelParams[1].BounceCount = 2; LevelParams[1].BounceDamage = 3.f; LevelParams[1].bBounceArea = false; LevelParams[1].KnockbackDistance = 200.f;
	LevelParams[2].BounceCount = 3; LevelParams[2].BounceDamage = 3.f; LevelParams[2].bBounceArea = true;  LevelParams[2].KnockbackDistance = 250.f;

	auto MakeThrow = [](float Damage, float Speed, float Range, float Size)
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Damage = Damage;
		Ctx.DamageAttribute = EGlyphAttribute::Wind;
		Ctx.CollisionSize = FVector(200.f, 100.f, 100.f);
		FGlyphSpawnActorContext Spawn;
		Spawn.Damage = Damage;
		Spawn.DamageAttribute = EGlyphAttribute::Wind;
		Spawn.FireSpeed = Speed;
		Spawn.Range = Range;
		Spawn.Size = FVector(Size, Size, Size);
		Ctx.SpawnActorContext = Spawn;
		return Ctx;
	};
	auto MakeWave = [](float Cooldown, float Damage)
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Cooldown = Cooldown;
		Ctx.Damage = Damage;                                   //初始音波伤害 10/12/15
		Ctx.DamageAttribute = EGlyphAttribute::Wind;
		Ctx.CollisionSize = FVector(1000.f, 100.f, 100.f);    //射程 10m
		FGlyphSpawnActorContext Spawn;
		Spawn.Damage = Damage;
		Spawn.DamageAttribute = EGlyphAttribute::Wind;
		Spawn.FireSpeed = 1600.f;                              //16m/s
		Spawn.Range = 1000.f;                                  //10m
		Spawn.Size = FVector(0.8f, 0.8f, 0.8f);
		Ctx.SpawnActorContext = Spawn;
		return Ctx;
	};
	auto MakeMove = [](float Cooldown, float BackflyDistance)
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Cooldown = Cooldown;
		Ctx.DamageAttribute = EGlyphAttribute::Wind;
		Ctx.CollisionSize = FVector(200.f, 200.f, 200.f);     //前方 2m 击退范围
		Ctx.MoveFactor = BackflyDistance;                     //后飞 3/4/5m
		Ctx.EffectTime = 0.3f;
		return Ctx;
	};

	LevelConfigurations.SetNum(3);

	//L1：回旋 5（12m/s、6m、×1.0）；音波 10 + 弹射 1×5（cd 8）；击退 1.5m + 后飞 4m（cd 5）
	LevelConfigurations[0].Attack = MakeThrow(5.f, 1200.f, 600.f, 1.0f);
	LevelConfigurations[0].Skill = MakeWave(8.f, 10.f);
	LevelConfigurations[0].Move = MakeMove(5.f, 400.f);
	LevelConfigurations[0].AttackTimeline = MakeTimeline(0.6f, { MakeTimelineEvent(0.2f, TEXT("Throw")) });
	LevelConfigurations[0].SkillTimeline = MakeTimeline(0.5f, { MakeTimelineEvent(0.15f, TEXT("Wave")) });
	LevelConfigurations[0].MoveTimeline = MakeTimeline(0.3f, {
		MakeTimelineEvent(0.05f, TEXT("Blast")),
		MakeTimelineEvent(0.05f, TEXT("Backfly")) });

	//L2：回旋 6（14m/s、8m、×1.3）；音波 12 + 弹射 2×3（cd 10）；击退 2m + 后飞 5m（cd 5）
	LevelConfigurations[1].Attack = MakeThrow(6.f, 1400.f, 800.f, 1.3f);
	LevelConfigurations[1].Skill = MakeWave(10.f, 12.f);
	LevelConfigurations[1].Move = MakeMove(5.f, 500.f);
	LevelConfigurations[1].AttackTimeline = MakeTimeline(0.6f, { MakeTimelineEvent(0.2f, TEXT("Throw")) });
	LevelConfigurations[1].SkillTimeline = MakeTimeline(0.5f, { MakeTimelineEvent(0.15f, TEXT("Wave")) });
	LevelConfigurations[1].MoveTimeline = MakeTimeline(0.3f, {
		MakeTimelineEvent(0.05f, TEXT("Blast")),
		MakeTimelineEvent(0.05f, TEXT("Backfly")) });

	//L3：回旋 7（16m/s、10m、×1.6）；音波 15 + 弹射 3×3 + 每次弹射范围伤害（cd 12）；击退 2.5m + 后飞 6m（cd 6）
	LevelConfigurations[2].Attack = MakeThrow(7.f, 1600.f, 1000.f, 1.6f);
	LevelConfigurations[2].Skill = MakeWave(12.f, 15.f);
	LevelConfigurations[2].Move = MakeMove(6.f, 600.f);
	LevelConfigurations[2].AttackTimeline = MakeTimeline(0.6f, { MakeTimelineEvent(0.2f, TEXT("Throw")) });
	LevelConfigurations[2].SkillTimeline = MakeTimeline(0.5f, { MakeTimelineEvent(0.15f, TEXT("Wave")) });
	LevelConfigurations[2].MoveTimeline = MakeTimeline(0.3f, {
		MakeTimelineEvent(0.05f, TEXT("Blast")),
		MakeTimelineEvent(0.05f, TEXT("Backfly")) });

	//L1 镜像
	AttackConfiguration = LevelConfigurations[0].Attack;
	SkillConfiguration = LevelConfigurations[0].Skill;
	MoveConfiguration = LevelConfigurations[0].Move;

	//敌人开发：AI 行为标签（GDD 七标签：普攻 / 技能 / 位移）
	ApplyAITags({ FName(TEXT("Tags.AI.Ranged")) }, { FName(TEXT("Tags.AI.Ranged")) }, { FName(TEXT("Tags.AI.Escape")) });
}

EGlyphAttribute UC_Glyph_Echo::GetWaveAttribute() const
{
	return RunningConfiguration.DamageAttribute != EGlyphAttribute::None ? RunningConfiguration.DamageAttribute : GlyphAttribute;
}

void UC_Glyph_Echo::HandleTimelineEvent(const FGlyphTimelineEvent& Event)
{
	if (Event.EventName == FName(TEXT("Throw")))
	{
		DoThrow();
	}
	else if (Event.EventName == FName(TEXT("Wave")))
	{
		DoWave();
	}
	else if (Event.EventName == FName(TEXT("Blast")))
	{
		DoBlast();
	}
	else if (Event.EventName == FName(TEXT("Backfly")))
	{
		DoBackfly();
	}
}

void UC_Glyph_Echo::DoThrow()
{
	//回旋风刃：Boomerang——去/返程各可命中同目标 1 次（返程清空命中记录）
	const FGlyphSpawnActorContext& SpawnConfig = RunningConfiguration.SpawnActorContext;

	FGlyphProjectileParams Params;
	Params.Motion = EGlyphProjectileMotion::Boomerang;
	Params.Origin = GetOwnerLocation() + GetOwnerForward() * 50.f;
	Params.Direction = GetOwnerForward();
	Params.Speed = SpawnConfig.FireSpeed;
	Params.Range = SpawnConfig.Range;
	Params.Size = SpawnConfig.Size;
	Params.Damage = SpawnConfig.Damage;
	Params.Attribute = SpawnConfig.DamageAttribute != EGlyphAttribute::None ? SpawnConfig.DamageAttribute : GetWaveAttribute();
	Params.DamageEffect = DefaultDamageEffect;
	Params.PenetrateCount = -1;   // 去返程各自按命中记录每目标 1 次
	Params.bIgnoreObstacle = RunningConfiguration.bIgnoreObstacle;
	SpawnProjectile(Params);
}

void UC_Glyph_Echo::DoWave()
{
	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	if (!LevelParams.IsValidIndex(LevelIndex)) return;

	//初始音波：10m、16m/s、伤害 10/12/15；弹射次数 1/2/3
	SpawnWave(GetOwnerLocation() + GetOwnerForward() * 50.f, GetOwnerForward(),
		RunningConfiguration.SpawnActorContext.Range, RunningConfiguration.Damage, LevelParams[LevelIndex].BounceCount);
}

void UC_Glyph_Echo::SpawnWave(const FVector& Origin, const FVector& Direction, float Range, float Damage, int32 RemainingBounces)
{
	const FGlyphSpawnActorContext& SpawnConfig = RunningConfiguration.SpawnActorContext;
	TWeakObjectPtr<UC_Glyph_Echo> WeakThis(this);

	FGlyphProjectileParams Params;
	Params.Motion = EGlyphProjectileMotion::Linear;
	Params.Origin = Origin;
	Params.Direction = Direction;
	Params.Speed = SpawnConfig.FireSpeed;
	Params.Range = Range;
	Params.Size = SpawnConfig.Size;
	Params.Damage = Damage;
	Params.Attribute = GetWaveAttribute();
	Params.DamageEffect = DefaultDamageEffect;
	Params.PenetrateCount = 0;   //命中即停（弹射由命中回调生成下一段音波）
	Params.bIgnoreObstacle = RunningConfiguration.bIgnoreObstacle;
	Params.OnHit = [WeakThis, RemainingBounces](AActor* HitActor, FVector HitLocation)
	{
		if (UC_Glyph_Echo* Glyph = WeakThis.Get()) Glyph->HandleWaveHit(HitActor, HitLocation, RemainingBounces);
	};
	Params.OnExpired = [WeakThis, RemainingBounces](FVector ExpireLocation)
	{
		if (UC_Glyph_Echo* Glyph = WeakThis.Get()) Glyph->HandleWaveExpired(ExpireLocation, RemainingBounces);
	};
	SpawnProjectile(Params);
}

void UC_Glyph_Echo::HandleWaveHit(AActor* HitActor, const FVector& HitLocation, int32 RemainingBounces)
{
	if (!IsValid(HitActor) || RemainingBounces <= 0) return;

	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	if (!LevelParams.IsValidIndex(LevelIndex)) return;
	const FEchoLevelParams& Params = LevelParams[LevelIndex];
	const float BounceDamage = Params.BounceDamage;

	//还有弹射次数：命中点 4m 内最近的其他敌人 → 下一段音波（弹射伤害）
	TArray<AActor*> Exclude;
	Exclude.Add(HitActor);
	AActor* Next = FindNearestHostile(HitLocation, BounceRange, Exclude);
	if (IsValid(Next))
	{
		const int32 NextRemaining = RemainingBounces - 1;
		FVector Direction = Next->GetActorLocation() - HitLocation;
		Direction.Z = 0.f;
		if (!Direction.Normalize()) Direction = GetOwnerForward();

		//L3：每次弹射再在命中点造成 剩余次数 × 弹射伤害 的范围伤害（半径 2m）
		if (Params.bBounceArea && NextRemaining > 0)
		{
			ApplyAreaDamage(HitLocation, BoomRadius, NextRemaining * BounceDamage, GetWaveAttribute(), DefaultDamageEffect);
		}
		SpawnWave(HitLocation + Direction * BounceSpawnOffset, Direction, BounceRange, BounceDamage, NextRemaining);
		return;
	}

	//无弹射目标：原地音爆（半径 2m，剩余次数 × 弹射伤害）
	const float BoomDamage = RemainingBounces * BounceDamage;
	if (BoomDamage > 0.f)
	{
		ApplyAreaDamage(HitLocation, BoomRadius, BoomDamage, GetWaveAttribute(), DefaultDamageEffect);
	}
}

void UC_Glyph_Echo::HandleWaveExpired(const FVector& ExpireLocation, int32 RemainingBounces)
{
	//飞到射程上限：原地音爆（剩余次数 × 弹射伤害）
	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	if (!LevelParams.IsValidIndex(LevelIndex)) return;

	const float BoomDamage = RemainingBounces * LevelParams[LevelIndex].BounceDamage;
	if (BoomDamage > 0.f)
	{
		ApplyAreaDamage(ExpireLocation, BoomRadius, BoomDamage, GetWaveAttribute(), DefaultDamageEffect);
	}
}

void UC_Glyph_Echo::DoBlast()
{
	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	if (!LevelParams.IsValidIndex(LevelIndex)) return;

	//前方 2m 范围击退（无伤害）
	const FVector Forward = GetOwnerForward();
	const float KnockbackDistance = LevelParams[LevelIndex].KnockbackDistance;
	const TArray<AActor*> Targets = HitCheckForwardBox(RunningConfiguration);
	for (AActor* Target : Targets)
	{
		ApplyKnockback(Target, Forward, KnockbackDistance, 0.25f, 0.f);
	}
}

void UC_Glyph_Echo::DoBackfly()
{
	//借力后飞 3/4/5m（Sweep）
	FGlyphMoveRequest Move;
	Move.Direction = -GetOwnerForward();
	Move.Distance = RunningConfiguration.MoveFactor;
	Move.Duration = BackflyDuration;
	Move.Mode = EGlyphMoveMode::Sweep;
	MoveOwner(Move);
}

void UC_Glyph_Echo::BaseEventReceived_Implementation(EBaseEventType EventType, const FGlyphEventContext& Context)
{
	//变位：命中 → 对 4m 内最近的其他敌人生成直线弹射音刃（本次伤害 × 35/40/50%；只命中 1 次、不再弹射）
	if (EventType != EBaseEventType::OnHit || !IsValid(Context.HitActor)) return;

	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	if (!VariantDamageRatios.IsValidIndex(LevelIndex)) return;

	const float BladeDamage = Context.EventMagnitude * VariantDamageRatios[LevelIndex];
	if (BladeDamage <= 0.f) return;

	const FVector Origin = Context.EventLocation.IsNearlyZero()
		? Context.HitActor->GetActorLocation()
		: Context.EventLocation;

	TArray<AActor*> Exclude;
	Exclude.Add(Context.HitActor);
	AActor* Next = FindNearestHostile(Origin, VariantBounceRange, Exclude);
	if (!IsValid(Next)) return;

	FVector Direction = Next->GetActorLocation() - Origin;
	Direction.Z = 0.f;
	if (!Direction.Normalize()) return;

	FGlyphProjectileParams Params;
	Params.Motion = EGlyphProjectileMotion::Linear;
	Params.Origin = Origin + Direction * BounceSpawnOffset;
	Params.Direction = Direction;
	Params.Speed = VariantBladeSpeed;
	Params.Range = VariantBounceRange;
	Params.Size = FVector(VariantBladeSize, VariantBladeSize, VariantBladeSize);
	Params.Damage = BladeDamage;
	Params.Attribute = GlyphAttribute;
	Params.DamageEffect = DefaultDamageEffect;
	Params.PenetrateCount = 0;   //只命中 1 次
	SpawnProjectile(Params);
}
