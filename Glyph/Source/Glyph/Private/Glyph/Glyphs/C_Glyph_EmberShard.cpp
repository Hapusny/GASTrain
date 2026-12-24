// Fill out your copyright notice in the Description page of Project Settings.


#include "Glyph/Glyphs/C_Glyph_EmberShard.h"
#include "Glyph/Actors/C_GlyphDust.h"
#include "Character/C_BaseCharacter.h"

UC_Glyph_EmberShard::UC_Glyph_EmberShard()
{
	GlyphID = FName(TEXT("EmberShard"));
	GlyphName = FName(TEXT("EmberShard"));
	GlyphAttribute = EGlyphAttribute::Fire;
	MaxLevel = 3;

	//分级结构参数
	LevelParams.SetNum(3);
	LevelParams[0].DustCount = 3; LevelParams[0].DustPattern = 0; LevelParams[0].bBlast = false; LevelParams[0].VariantDustCount = 1;
	LevelParams[1].DustCount = 4; LevelParams[1].DustPattern = 1; LevelParams[1].bBlast = false; LevelParams[1].VariantDustCount = 1;
	LevelParams[2].DustCount = 5; LevelParams[2].DustPattern = 2; LevelParams[2].bBlast = true;  LevelParams[2].VariantDustCount = 2;

	auto MakeAttack = [](float Damage)
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Damage = Damage;
		Ctx.DamageAttribute = EGlyphAttribute::Fire;
		Ctx.CollisionSize = FVector(200.f, 120.f, 120.f);   //前方拳击
		return Ctx;
	};
	auto MakeSkill = [](float Cooldown, float BlastDamage)
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Cooldown = Cooldown;
		Ctx.Damage = BlastDamage;                            //仅 L3 炸气伤害 5
		Ctx.DamageAttribute = EGlyphAttribute::Fire;
		Ctx.CollisionSize = FVector(200.f, 200.f, 200.f);   //L3 炸气半径 2m（X = 半径）
		return Ctx;
	};
	auto MakeRoll = [](float Cooldown, float Distance)
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Cooldown = Cooldown;
		Ctx.DamageAttribute = EGlyphAttribute::Fire;
		Ctx.CollisionSize = FVector(100.f, 100.f, 100.f);
		Ctx.MoveFactor = Distance;
		Ctx.EffectTime = 0.5f;
		return Ctx;
	};

	LevelConfigurations.SetNum(3);

	//L1：拳 10；前方 3 颗粉尘（cd 7，1s）；翻滚 3m（cd 5）
	LevelConfigurations[0].Attack = MakeAttack(10.f);
	LevelConfigurations[0].Skill = MakeSkill(7.f, 0.f);
	LevelConfigurations[0].Move = MakeRoll(5.f, 300.f);
	LevelConfigurations[0].AttackTimeline = MakeTimeline(0.4f, { MakeTimelineEvent(0.2f, TEXT("Hit")) });
	LevelConfigurations[0].SkillTimeline = MakeTimeline(1.f, { MakeTimelineEvent(0.3f, TEXT("Spawn")) });
	LevelConfigurations[0].MoveTimeline = MakeTimeline(0.5f, { MakeTimelineEvent(0.05f, TEXT("Roll")) });

	//L2：2 连 ×6；周身 4 颗粉尘（cd 9，1s）；翻滚 4m（cd 5）
	LevelConfigurations[1].Attack = MakeAttack(6.f);
	LevelConfigurations[1].Skill = MakeSkill(9.f, 0.f);
	LevelConfigurations[1].Move = MakeRoll(5.f, 400.f);
	LevelConfigurations[1].AttackTimeline = MakeTimeline(0.5f, { MakeTimelineEvent(0.15f, TEXT("Hit")), MakeTimelineEvent(0.35f, TEXT("Hit")) });
	LevelConfigurations[1].SkillTimeline = MakeTimeline(1.f, { MakeTimelineEvent(0.3f, TEXT("Spawn")) });
	LevelConfigurations[1].MoveTimeline = MakeTimeline(0.5f, { MakeTimelineEvent(0.05f, TEXT("Roll")) });

	//L3：3 连 ×5；周身 5 颗粉尘 + 炸气 2m/8 点（cd 12，1.5s）；翻滚 5m（cd 6）
	LevelConfigurations[2].Attack = MakeAttack(5.f);
	LevelConfigurations[2].Skill = MakeSkill(12.f, 8.f);
	LevelConfigurations[2].Move = MakeRoll(6.f, 500.f);
	LevelConfigurations[2].AttackTimeline = MakeTimeline(0.6f, {
		MakeTimelineEvent(0.1f, TEXT("Hit")),
		MakeTimelineEvent(0.3f, TEXT("Hit")),
		MakeTimelineEvent(0.5f, TEXT("Hit")) });
	LevelConfigurations[2].SkillTimeline = MakeTimeline(1.5f, {
		MakeTimelineEvent(0.3f, TEXT("Spawn")),
		MakeTimelineEvent(0.8f, TEXT("Blast")) });
	LevelConfigurations[2].MoveTimeline = MakeTimeline(0.5f, { MakeTimelineEvent(0.05f, TEXT("Roll")) });

	//L1 镜像
	AttackConfiguration = LevelConfigurations[0].Attack;
	SkillConfiguration = LevelConfigurations[0].Skill;
	MoveConfiguration = LevelConfigurations[0].Move;

	//敌人开发：AI 行为标签（GDD 七标签：普攻 / 技能 / 位移）
	ApplyAITags({ FName(TEXT("Tags.AI.Melee")) }, { FName(TEXT("Tags.AI.AOE")) }, { FName(TEXT("Tags.AI.Escape")) });
}

void UC_Glyph_EmberShard::HandleTimelineEvent(const FGlyphTimelineEvent& Event)
{
	if (Event.EventName == FName(TEXT("Hit")))
	{
		DoAttackHit();
	}
	else if (Event.EventName == FName(TEXT("Spawn")))
	{
		DoSpawnDust();
	}
	else if (Event.EventName == FName(TEXT("Blast")))
	{
		DoBlast();
	}
	else if (Event.EventName == FName(TEXT("Roll")))
	{
		DoRoll();
	}
}

void UC_Glyph_EmberShard::DoAttackHit()
{
	//前方拳击（火属性命中判定附带粉尘球）
	const TArray<AActor*> Targets = HitCheckForwardBox(RunningConfiguration, true);
	ApplyDamageToTargets(Targets, RunningConfiguration.Damage, RunningConfiguration.DamageAttribute, DefaultDamageEffect);
}

void UC_Glyph_EmberShard::DoSpawnDust()
{
	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	if (!LevelParams.IsValidIndex(LevelIndex)) return;
	const FEmberShardLevelParams& Params = LevelParams[LevelIndex];

	const FVector Origin = GetOwnerLocation();
	const FVector Forward = GetOwnerForward();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward).GetSafeNormal();

	const int32 Count = FMath::Max(1, Params.DustCount);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FVector Location = Origin;
		if (Params.DustPattern == 0)
		{
			//L1：前方 2m 一簇（3 颗横向排列）
			Location = Origin + Forward * ForwardClusterDistance + Right * ((Index - (Count - 1) * 0.5f) * ClusterSpacing);
		}
		else
		{
			//L2：周身 2m 环 4 颗（45° 起每 90°）；L3：周身 2m 环 5 颗（每 72°）
			const float StepAngle = 360.f / static_cast<float>(Count);
			const float AngleDeg = Params.DustPattern == 1 ? 45.f + StepAngle * Index : StepAngle * Index;
			Location = Origin + Forward.RotateAngleAxis(AngleDeg, FVector::UpVector) * RingRadius;
		}
		SpawnDustAt(Location);
	}
}

void UC_Glyph_EmberShard::DoBlast()
{
	//L3 近身炸气：以自身为圆心，半径 = CollisionSize.X（2m），伤害 = Config.Damage（5）
	//火属性范围伤害：同时把范围内粉尘纳入引爆（自然连锁）
	ApplyAreaDamage(GetOwnerLocation(), RunningConfiguration.CollisionSize.X, RunningConfiguration.Damage,
		RunningConfiguration.DamageAttribute, DefaultDamageEffect);
}

void UC_Glyph_EmberShard::DoRoll()
{
	//向当前移动方向翻滚（无移动输入时回退面朝方向）；Sweep 无伤害；沿途广播 OnTravel（变位生成粉尘）
	FVector Direction = FVector::ZeroVector;
	if (const AC_BaseCharacter* OwnerCharacter = GetOwnerCharacter())
	{
		Direction = OwnerCharacter->GetLastMovementInputVector();
		Direction.Z = 0.f;
	}
	if (!Direction.Normalize()) Direction = GetOwnerForward();

	FGlyphMoveRequest Move;
	Move.Direction = Direction;
	Move.Distance = RunningConfiguration.MoveFactor;
	Move.Duration = RollDuration;
	Move.Mode = EGlyphMoveMode::Sweep;
	Move.bEmitTravelEvents = true;
	MoveOwner(Move);
}

void UC_Glyph_EmberShard::SpawnDustAt(const FVector& Location, float Radius)
{
	FGlyphDustParams DustParams;
	DustParams.Location = Location;
	DustParams.Radius = Radius > 0.f ? Radius : DustRadius;
	DustParams.Duration = DustDuration;
	DustParams.SmallDamage = DustSmallDamage;
	DustParams.BigDamage = DustBigDamage;
	DustParams.Knockback = DustKnockback;
	DustParams.DamageEffect = DefaultDamageEffect;
	SpawnDust(DustParams);
}

void UC_Glyph_EmberShard::BaseEventReceived_Implementation(EBaseEventType EventType, const FGlyphEventContext& Context)
{
	//变位：只在「轨迹」上生成粉尘（不再命中生成）
	// - OnTravel：位移路径（每 1m）与投射物弹道（每 1m）
	// - OnCast：近战攻击无弹道 → 沿前方到攻击距离 CollisionSize.X 的路径等距生成（位移变位不额外生成，靠 OnTravel）
	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	if (!LevelParams.IsValidIndex(LevelIndex)) return;
	const int32 Count = FMath::Max(1, LevelParams[LevelIndex].VariantDustCount);

	if (EventType == EBaseEventType::OnTravel)
	{
		const FVector Location = Context.EventLocation;
		if (Location.IsNearlyZero()) return;

		//多颗：沿事件朝向的横向两侧错位
		FVector Toward = Context.EventToward.GetSafeNormal();
		if (Toward.IsNearlyZero()) Toward = GetOwnerForward();
		const FVector Right = FVector::CrossProduct(FVector::UpVector, Toward).GetSafeNormal();
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const float Sign = (Index % 2 == 0) ? -1.f : 1.f;
			const FVector Offset = Count > 1 ? Right * Sign * VariantDustSpacing : FVector::ZeroVector;
			SpawnDustAt(Location + Offset, VariantDustRadius);
		}
		return;
	}

	if (EventType == EBaseEventType::OnCast && GlyphType != EGlyphType::MoveVariant)
	{
		//近战攻击轨迹：从施法者沿前方到攻击距离（CollisionSize.X）等距生成
		const FVector Origin = Context.EventLocation.IsNearlyZero() ? GetOwnerLocation() : Context.EventLocation;
		FVector Toward = Context.EventToward.GetSafeNormal();
		if (Toward.IsNearlyZero()) Toward = GetOwnerForward();
		const float Reach = FMath::Max(100.f, RunningConfiguration.CollisionSize.X);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const float Distance = Reach * static_cast<float>(Index + 1) / static_cast<float>(Count + 1);
			SpawnDustAt(Origin + Toward * Distance, VariantDustRadius);
		}
	}
}
