// Fill out your copyright notice in the Description page of Project Settings.


#include "Glyph/Glyphs/C_Glyph_BeaconFire.h"
#include "Glyph/Actors/C_GlyphProjectile.h"
#include "Engine/World.h"
#include "GlyphLog.h"

UC_Glyph_BeaconFire::UC_Glyph_BeaconFire()
{
	GlyphID = FName(TEXT("BeaconFire"));
	GlyphName = FName(TEXT("BeaconFire"));
	GlyphAttribute = EGlyphAttribute::Fire;
	MaxLevel = 3;

	//分级结构参数
	LevelParams.SetNum(3);
	LevelParams[0].AttackBulletCount = 1; LevelParams[0].bSkillFan = false; LevelParams[0].LeapBulletCount = 2; LevelParams[0].VariantStacks = 1;
	LevelParams[1].AttackBulletCount = 1; LevelParams[1].bSkillFan = false; LevelParams[1].LeapBulletCount = 3; LevelParams[1].VariantStacks = 2;
	LevelParams[2].AttackBulletCount = 2; LevelParams[2].bSkillFan = true;  LevelParams[2].LeapBulletCount = 4; LevelParams[2].VariantStacks = 3;

	auto MakeAttack = [](float Damage)
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Damage = Damage;                                  //8 / 8 / 4
		Ctx.DamageAttribute = EGlyphAttribute::Fire;
		Ctx.CollisionSize = FVector(200.f, 100.f, 100.f);
		FGlyphSpawnActorContext Spawn;
		Spawn.Damage = Damage;
		Spawn.DamageAttribute = EGlyphAttribute::Fire;
		Spawn.FireSpeed = 2000.f;                            //20m/s
		Spawn.Range = 1200.f;                                //12m
		Spawn.Size = FVector(0.5f, 0.5f, 0.5f);
		Ctx.SpawnActorContext = Spawn;
		return Ctx;
	};
	auto MakeMachineGun = [](float Cooldown)
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Cooldown = Cooldown;
		Ctx.Damage = 2.f;                                    //单发 2
		Ctx.DamageAttribute = EGlyphAttribute::Fire;
		Ctx.CollisionSize = FVector(200.f, 100.f, 100.f);
		FGlyphSpawnActorContext Spawn;
		Spawn.Damage = 2.f;
		Spawn.DamageAttribute = EGlyphAttribute::Fire;
		Spawn.FireSpeed = 2400.f;                            //24m/s
		Spawn.Range = 1000.f;                                //10m
		Spawn.Size = FVector(0.5f, 0.5f, 0.5f);
		Ctx.SpawnActorContext = Spawn;
		return Ctx;
	};
	auto MakeLeap = [](float Cooldown, float BulletDamage)
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Cooldown = Cooldown;
		Ctx.DamageAttribute = EGlyphAttribute::Fire;
		Ctx.CollisionSize = FVector(100.f, 100.f, 100.f);
		Ctx.MoveFactor = 400.f;                              //后跃 4m
		Ctx.EffectTime = 0.4f;
		FGlyphSpawnActorContext Spawn;
		Spawn.Damage = BulletDamage;                         //5 / 4 / 4
		Spawn.DamageAttribute = EGlyphAttribute::Fire;
		Spawn.FireSpeed = 2000.f;                            //20m/s
		Spawn.Range = 800.f;                                 //8m
		Spawn.Size = FVector(0.5f, 0.5f, 0.5f);
		Ctx.SpawnActorContext = Spawn;
		return Ctx;
	};

	LevelConfigurations.SetNum(3);

	//L1：手枪 8（0.5s）；机枪 2s（每 0.25s 一发 ×8，cd 10）；后跃 4m + 2 发（单发 5，cd 5）
	LevelConfigurations[0].Attack = MakeAttack(8.f);
	LevelConfigurations[0].Skill = MakeMachineGun(10.f);
	LevelConfigurations[0].Move = MakeLeap(5.f, 5.f);
	LevelConfigurations[0].AttackTimeline = MakeTimeline(0.5f, { MakeTimelineEvent(0.1f, TEXT("Fire")) });
	LevelConfigurations[0].SkillTimeline = MakeTimeline(2.f, { MakeTimelineEvent(0.1f, TEXT("Shot"), 0.25f, 8) });
	LevelConfigurations[0].MoveTimeline = MakeTimeline(0.4f, {
		MakeTimelineEvent(0.05f, TEXT("Leap")),
		MakeTimelineEvent(0.1f, TEXT("Fire")) });

	//L2：手枪 8（0.4s）；机枪 2s（每 0.2s 一发 ×10，cd 12）；后跃 4m + 3 发（单发 4，cd 5）
	LevelConfigurations[1].Attack = MakeAttack(8.f);
	LevelConfigurations[1].Skill = MakeMachineGun(12.f);
	LevelConfigurations[1].Move = MakeLeap(5.f, 4.f);
	LevelConfigurations[1].AttackTimeline = MakeTimeline(0.4f, { MakeTimelineEvent(0.1f, TEXT("Fire")) });
	LevelConfigurations[1].SkillTimeline = MakeTimeline(2.f, { MakeTimelineEvent(0.1f, TEXT("Shot"), 0.2f, 10) });
	LevelConfigurations[1].MoveTimeline = MakeTimeline(0.4f, {
		MakeTimelineEvent(0.05f, TEXT("Leap")),
		MakeTimelineEvent(0.1f, TEXT("Fire")) });

	//L3：双枪左右各 1 发（各 4，0.4s）；机枪 2s（每 0.5s 扇形 3 发 ×4 次，cd 14）；后跃 4m + 4 发（单发 4，cd 6）
	LevelConfigurations[2].Attack = MakeAttack(4.f);
	LevelConfigurations[2].Skill = MakeMachineGun(14.f);
	LevelConfigurations[2].Move = MakeLeap(6.f, 4.f);
	LevelConfigurations[2].AttackTimeline = MakeTimeline(0.4f, { MakeTimelineEvent(0.1f, TEXT("Fire")) });
	LevelConfigurations[2].SkillTimeline = MakeTimeline(2.f, { MakeTimelineEvent(0.1f, TEXT("Shot"), 0.5f, 4) });
	LevelConfigurations[2].MoveTimeline = MakeTimeline(0.4f, {
		MakeTimelineEvent(0.05f, TEXT("Leap")),
		MakeTimelineEvent(0.1f, TEXT("Fire")) });

	//L1 镜像
	AttackConfiguration = LevelConfigurations[0].Attack;
	SkillConfiguration = LevelConfigurations[0].Skill;
	MoveConfiguration = LevelConfigurations[0].Move;

	//敌人开发：AI 行为标签（GDD 七标签：普攻 / 技能 / 位移）
	ApplyAITags({ FName(TEXT("Tags.AI.Ranged")) }, { FName(TEXT("Tags.AI.Ranged")) }, { FName(TEXT("Tags.AI.Escape")) });
}

void UC_Glyph_BeaconFire::HandleTimelineEvent(const FGlyphTimelineEvent& Event)
{
	if (Event.EventName == FName(TEXT("Fire")))
	{
		//普攻与位移共用 Fire 事件名，按当前执行槽区分
		if (GlyphType == EGlyphType::MoveBase) DoLeapFire();
		else DoAttackFire();
	}
	else if (Event.EventName == FName(TEXT("Shot")))
	{
		DoSkillShot();
	}
	else if (Event.EventName == FName(TEXT("Leap")))
	{
		DoLeap();
	}
}

FGlyphProjectileParams UC_Glyph_BeaconFire::MakeBulletParams(const FGlyphSpawnActorContext& SpawnConfig) const
{
	FGlyphProjectileParams Params;
	Params.Motion = EGlyphProjectileMotion::Linear;
	Params.Direction = GetOwnerForward();
	Params.Speed = SpawnConfig.FireSpeed;
	Params.Range = SpawnConfig.Range;
	Params.Size = SpawnConfig.Size;
	Params.Damage = SpawnConfig.Damage;
	Params.Attribute = SpawnConfig.DamageAttribute != EGlyphAttribute::None ? SpawnConfig.DamageAttribute : RunningConfiguration.DamageAttribute;
	Params.DamageEffect = DefaultDamageEffect;
	Params.PenetrateCount = 0;
	Params.bIgnoreObstacle = RunningConfiguration.bIgnoreObstacle;

	//每发命中 → 烽火 +1 层（本体固定 1 层）
	TWeakObjectPtr<UC_Glyph_BeaconFire> WeakThis(const_cast<UC_Glyph_BeaconFire*>(this));
	Params.OnHit = [WeakThis](AActor* HitActor, FVector HitLocation)
	{
		if (UC_Glyph_BeaconFire* Glyph = WeakThis.Get()) Glyph->AddBeaconStack(1);
	};
	return Params;
}

void UC_Glyph_BeaconFire::DoAttackFire()
{
	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	if (!LevelParams.IsValidIndex(LevelIndex)) return;
	const FBeaconFireLevelParams& Level = LevelParams[LevelIndex];

	const FVector Forward = GetOwnerForward();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward).GetSafeNormal();
	const FVector BaseOrigin = GetOwnerLocation()
		+ Forward * (RunningConfiguration.HitBoxForwardOffset + 50.f)
		+ FVector(0.f, 0.f, RunningConfiguration.HitBoxElevationOffset);

	const FGlyphSpawnActorContext& SpawnConfig = RunningConfiguration.SpawnActorContext;
	const int32 Count = FMath::Max(1, Level.AttackBulletCount);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		//L3 双枪左右各 1 发（沿侧向错位）
		const float LateralOffset = Count > 1
			? (Index - (Count - 1) * 0.5f) * DoubleGunSpread * 2.f
			: 0.f;
		FGlyphProjectileParams Params = MakeBulletParams(SpawnConfig);
		Params.Origin = BaseOrigin + Right * LateralOffset;
		Params.Direction = Forward;
		SpawnProjectile(Params);
	}
}

void UC_Glyph_BeaconFire::DoSkillShot()
{
	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	if (!LevelParams.IsValidIndex(LevelIndex)) return;

	const FVector Forward = GetOwnerForward();
	const FVector BaseOrigin = GetOwnerLocation()
		+ Forward * (RunningConfiguration.HitBoxForwardOffset + 50.f)
		+ FVector(0.f, 0.f, RunningConfiguration.HitBoxElevationOffset);

	const FGlyphSpawnActorContext& SpawnConfig = RunningConfiguration.SpawnActorContext;
	FGlyphProjectileParams BaseParams = MakeBulletParams(SpawnConfig);
	BaseParams.Origin = BaseOrigin;

	//L3：每次扇形 3 发（每发间隔 SkillFanAngle）；否则 1 发
	const int32 Count = LevelParams[LevelIndex].bSkillFan ? 3 : 1;
	TArray<FVector> Directions;
	Directions.Reserve(Count);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const float AngleDeg = Count > 1 ? SkillFanAngle * (Index - (Count - 1) * 0.5f) : 0.f;
		Directions.Add(Forward.RotateAngleAxis(AngleDeg, FVector::UpVector));
	}
	FireProjectileVolley(BaseParams, Directions, 0.f);
}

void UC_Glyph_BeaconFire::DoLeap()
{
	//后跃 3m（Sweep）
	FGlyphMoveRequest Move;
	Move.Direction = -GetOwnerForward();
	Move.Distance = RunningConfiguration.MoveFactor;
	Move.Duration = LeapDuration;
	Move.Mode = EGlyphMoveMode::Sweep;
	MoveOwner(Move);
}

void UC_Glyph_BeaconFire::DoLeapFire()
{
	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	if (!LevelParams.IsValidIndex(LevelIndex)) return;

	const FVector Forward = GetOwnerForward();
	const FVector BaseOrigin = GetOwnerLocation()
		+ Forward * (RunningConfiguration.HitBoxForwardOffset + 50.f)
		+ FVector(0.f, 0.f, RunningConfiguration.HitBoxElevationOffset);

	const FGlyphSpawnActorContext& SpawnConfig = RunningConfiguration.SpawnActorContext;
	FGlyphProjectileParams BaseParams = MakeBulletParams(SpawnConfig);
	BaseParams.Origin = BaseOrigin;

	//朝前 2/3/4 发（扇形展开）
	const int32 Count = FMath::Max(1, LevelParams[LevelIndex].LeapBulletCount);
	TArray<FVector> Directions;
	Directions.Reserve(Count);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const float AngleDeg = Count > 1 ? LeapFanStepDeg * (Index - (Count - 1) * 0.5f) : 0.f;
		Directions.Add(Forward.RotateAngleAxis(AngleDeg, FVector::UpVector));
	}
	FireProjectileVolley(BaseParams, Directions, 0.f);
}

int32 UC_Glyph_BeaconFire::GetBeaconStacks() const
{
	const UWorld* World = GetWorld();
	const double Now = IsValid(World) ? World->GetTimeSeconds() : 0.0;
	if (BeaconStackExpireTime > 0.0 && Now > BeaconStackExpireTime) return 0;
	return BeaconStacks;
}

void UC_Glyph_BeaconFire::AddBeaconStack(int32 Count)
{
	if (Count <= 0) return;

	const UWorld* World = GetWorld();
	const double Now = IsValid(World) ? World->GetTimeSeconds() : 0.0;
	//5s 过期（每次获得刷新）
	if (BeaconStackExpireTime > 0.0 && Now > BeaconStackExpireTime) BeaconStacks = 0;

	BeaconStacks += Count;
	BeaconStackExpireTime = Now + BeaconStackDuration;

	//达到 5 层：扣 5（溢出保留）→ 发射追踪导弹；若仍 ≥ 5 继续触发
	while (BeaconStacks >= MaxBeaconStacks && MaxBeaconStacks > 0)
	{
		BeaconStacks -= MaxBeaconStacks;
		FireBeaconMissile();
	}
}

void UC_Glyph_BeaconFire::FireBeaconMissile()
{
	//全图索敌最近敌人：单体追踪导弹（10 点、15m/s、火属性）
	const FVector Origin = GetOwnerLocation() + GetOwnerForward() * 50.f;
	AActor* Target = FindNearestHostile(Origin, MissileSearchRadius);
	if (!IsValid(Target))
	{
		UE_LOG(LogGlyph, Verbose, TEXT("BeaconFire: 5 stacks reached but no hostile target for missile (Glyph=%s)"), *GetNameSafe(this));
		return;
	}

	FVector Direction = Target->GetActorLocation() - Origin;
	Direction.Z = 0.f;
	if (!Direction.Normalize()) Direction = GetOwnerForward();

	FGlyphProjectileParams Params;
	Params.Motion = EGlyphProjectileMotion::Homing;
	Params.Origin = Origin;
	Params.Direction = Direction;
	Params.TargetActor = Target;
	Params.Speed = MissileSpeed;
	Params.Range = MissileSearchRadius;
	Params.Duration = MissileMaxDuration;
	Params.Size = FVector(MissileSize, MissileSize, MissileSize);
	Params.Damage = MissileDamage;
	Params.Attribute = EGlyphAttribute::Fire;
	Params.DamageEffect = DefaultDamageEffect;
	Params.PenetrateCount = 0;   //单体命中
	Params.bIgnoreObstacle = true;
	if (IsValid(SpawnProjectile(Params)))
	{
		//灰盒美术（§8.1）：满层导弹发射表现通知
		OnTimelineNotify(FName(TEXT("Missile")));
	}
}

void UC_Glyph_BeaconFire::BaseEventReceived_Implementation(EBaseEventType EventType, const FGlyphEventContext& Context)
{
	//变位：命中目标叠加烽火（1/2/3 层；按变位刻印自身等级）
	if (EventType != EBaseEventType::OnHit) return;
	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	if (!LevelParams.IsValidIndex(LevelIndex)) return;
	AddBeaconStack(LevelParams[LevelIndex].VariantStacks);
}
