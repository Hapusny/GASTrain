// Fill out your copyright notice in the Description page of Project Settings.


#include "Glyph/Glyphs/C_Glyph_TideMist.h"
#include "Glyph/Actors/C_GlyphField.h"

UC_Glyph_TideMist::UC_Glyph_TideMist()
{
	GlyphID = FName(TEXT("TideMist"));
	GlyphName = FName(TEXT("TideMist"));
	GlyphAttribute = EGlyphAttribute::Water;
	MaxLevel = 3;

	//分级结构参数
	LevelParams.SetNum(3);
	LevelParams[0].ConeAngle = 60.f; LevelParams[0].WetPercent = 0.10f; LevelParams[0].bMist = false; LevelParams[0].bFogTrail = false;
	LevelParams[1].ConeAngle = 90.f; LevelParams[1].WetPercent = 0.12f; LevelParams[1].bMist = false; LevelParams[1].bFogTrail = false;
	LevelParams[2].ConeAngle = 90.f; LevelParams[2].WetPercent = 0.15f; LevelParams[2].bMist = true;  LevelParams[2].bFogTrail = true;

	auto MakeAttack = [](float Damage, float Range)
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Damage = Damage;                                  //10 / 12 / 15
		Ctx.DamageAttribute = EGlyphAttribute::Water;
		Ctx.CollisionSize = FVector(Range, 100.f, 100.f);    //X = 锥形射程 4/5/5m
		Ctx.EffectTime = 0.8f;
		return Ctx;
	};
	auto MakeFogDomain = [](float Cooldown, float Radius, float Duration)
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Cooldown = Cooldown;
		Ctx.DamageAttribute = EGlyphAttribute::Water;
		Ctx.CollisionSize = FVector(Radius, Radius, Radius); //X = 领域半径 3/3.5/4m
		Ctx.EffectTime = Duration;                           //3/4/4s
		return Ctx;
	};
	auto MakeGhost = [](float Cooldown, float Distance)
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Cooldown = Cooldown;
		Ctx.DamageAttribute = EGlyphAttribute::Water;
		Ctx.CollisionSize = FVector(100.f, 100.f, 100.f);
		Ctx.MoveFactor = Distance;                           //3/4/5m
		Ctx.EffectTime = 0.5f;
		return Ctx;
	};

	LevelConfigurations.SetNum(3);

	//L1：锥形 4m60° 11 + 潮湿 10%；领域 3m/3s（cd 10）；化雾 4m（cd 5）
	LevelConfigurations[0].Attack = MakeAttack(11.f, 400.f);
	LevelConfigurations[0].Skill = MakeFogDomain(10.f, 300.f, 3.f);
	LevelConfigurations[0].Move = MakeGhost(5.f, 400.f);
	LevelConfigurations[0].AttackTimeline = MakeTimeline(0.8f, { MakeTimelineEvent(0.3f, TEXT("Breath")) });
	LevelConfigurations[0].SkillTimeline = MakeTimeline(0.3f, { MakeTimelineEvent(0.05f, TEXT("Field")) });
	LevelConfigurations[0].MoveTimeline = MakeTimeline(0.5f, { MakeTimelineEvent(0.f, TEXT("Ghost")) });

	//L2：锥形 5m90° 13 + 潮湿 12%；领域 3.5m/4s（cd 12）；化雾 5m（cd 5）
	LevelConfigurations[1].Attack = MakeAttack(13.f, 500.f);
	LevelConfigurations[1].Skill = MakeFogDomain(12.f, 350.f, 4.f);
	LevelConfigurations[1].Move = MakeGhost(5.f, 500.f);
	LevelConfigurations[1].AttackTimeline = MakeTimeline(0.8f, { MakeTimelineEvent(0.3f, TEXT("Breath")) });
	LevelConfigurations[1].SkillTimeline = MakeTimeline(0.3f, { MakeTimelineEvent(0.05f, TEXT("Field")) });
	LevelConfigurations[1].MoveTimeline = MakeTimeline(0.5f, { MakeTimelineEvent(0.f, TEXT("Ghost")) });

	//L3：锥形 5m90° 16 + 潮湿 15% + 残留雾团 2m/3s；领域 4m/4s（cd 14）；化雾 6m + 雾带 1.5m/2.5s（cd 6）
	LevelConfigurations[2].Attack = MakeAttack(16.f, 500.f);
	LevelConfigurations[2].Skill = MakeFogDomain(14.f, 400.f, 4.f);
	LevelConfigurations[2].Move = MakeGhost(6.f, 600.f);
	LevelConfigurations[2].AttackTimeline = MakeTimeline(0.8f, {
		MakeTimelineEvent(0.3f, TEXT("Breath")),
		MakeTimelineEvent(0.3f, TEXT("Mist")) });
	LevelConfigurations[2].SkillTimeline = MakeTimeline(0.3f, { MakeTimelineEvent(0.05f, TEXT("Field")) });
	LevelConfigurations[2].MoveTimeline = MakeTimeline(0.5f, { MakeTimelineEvent(0.f, TEXT("Ghost")) });

	//L1 镜像
	AttackConfiguration = LevelConfigurations[0].Attack;
	SkillConfiguration = LevelConfigurations[0].Skill;
	MoveConfiguration = LevelConfigurations[0].Move;

	//敌人开发：AI 行为标签（GDD 七标签：普攻 / 技能 / 位移）
	ApplyAITags({ FName(TEXT("Tags.AI.Melee")) }, { FName(TEXT("Tags.AI.AOE")) }, { FName(TEXT("Tags.AI.Dash")) });
}

void UC_Glyph_TideMist::HandleTimelineEvent(const FGlyphTimelineEvent& Event)
{
	if (Event.EventName == FName(TEXT("Breath")))
	{
		DoBreath();
	}
	else if (Event.EventName == FName(TEXT("Mist")))
	{
		DoMist();
	}
	else if (Event.EventName == FName(TEXT("Field")))
	{
		DoField();
	}
	else if (Event.EventName == FName(TEXT("Ghost")))
	{
		DoGhost();
	}
}

void UC_Glyph_TideMist::DoBreath()
{
	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	if (!LevelParams.IsValidIndex(LevelIndex)) return;
	const FTideMistLevelParams& Params = LevelParams[LevelIndex];

	//锥形水雾：前方 CollisionSize.X 射程、Params.ConeAngle 角度
	const TArray<AActor*> Targets = FindHostilesInCone(GetOwnerLocation(), GetOwnerForward(),
		RunningConfiguration.CollisionSize.X, Params.ConeAngle);
	ApplyDamageToTargets(Targets, RunningConfiguration.Damage, RunningConfiguration.DamageAttribute, DefaultDamageEffect);
	for (AActor* Target : Targets)
	{
		ApplyWet(Target, Params.WetPercent, WetDuration);
	}
}

void UC_Glyph_TideMist::DoMist()
{
	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	if (!LevelParams.IsValidIndex(LevelIndex)) return;
	const FTideMistLevelParams& Params = LevelParams[LevelIndex];

	//L3 残留雾团：半径 2m、3s、每秒对范围内敌人 ApplyWet（无伤害）
	FGlyphFieldParams Field;
	Field.Shape = EGlyphFieldShape::Sphere;
	Field.Location = GetOwnerLocation() + GetOwnerForward() * (RunningConfiguration.CollisionSize.X * MistDistanceScale);
	Field.Radius = MistRadius;
	Field.Duration = MistDuration;
	Field.TickInterval = MistTickInterval;
	Field.Attribute = GlyphAttribute;
	Field.DamageEffect = DefaultDamageEffect;
	Field.WetPercent = Params.WetPercent;
	Field.WetDuration = WetDuration;
	SpawnField(Field);
}

void UC_Glyph_TideMist::DoField()
{
	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	if (!LevelParams.IsValidIndex(LevelIndex)) return;
	const FTideMistLevelParams& Params = LevelParams[LevelIndex];

	//雾霭领域：以自身为圆心，半径 = CollisionSize.X（3/3.5/4m），持续 = EffectTime（3/4/4s）
	//范围内敌人持续失去视野 + 潮湿；无伤害
	FGlyphFieldParams Field;
	Field.Shape = EGlyphFieldShape::Sphere;
	Field.Location = GetOwnerLocation();
	Field.Radius = FMath::Max(50.f, RunningConfiguration.CollisionSize.X);
	Field.Duration = RunningConfiguration.EffectTime > 0.f ? RunningConfiguration.EffectTime : 3.f;
	Field.TickInterval = FogTickInterval;
	Field.Attribute = GlyphAttribute;
	Field.DamageEffect = DefaultDamageEffect;
	Field.bBlind = true;
	Field.BlindDuration = BlindDuration;
	Field.WetPercent = Params.WetPercent;
	Field.WetDuration = WetDuration;
	SpawnField(Field);
}

void UC_Glyph_TideMist::DoGhost()
{
	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	if (!LevelParams.IsValidIndex(LevelIndex)) return;
	const FTideMistLevelParams& Params = LevelParams[LevelIndex];

	const float Duration = FMath::Max(0.05f, RunningConfiguration.EffectTime);
	const FVector Start = GetOwnerLocation();
	const FVector Forward = GetOwnerForward();

	//穿行期间免疫伤害 + Ghost 位移（穿敌穿障碍，可提前结束）
	ApplyDamageImmune(GetOwnerCharacter(), Duration);

	FGlyphMoveRequest Move;
	Move.Direction = Forward;
	Move.Distance = RunningConfiguration.MoveFactor;
	Move.Duration = Duration;
	Move.Mode = EGlyphMoveMode::Ghost;
	TWeakObjectPtr<UC_Glyph_TideMist> WeakThis(this);
	const bool bFogTrail = Params.bFogTrail;
	Move.OnFinished = [WeakThis, Start, bFogTrail]()
	{
		//L3：穿行中穿过的敌人立即潮湿（按实际穿行路径）
		if (!bFogTrail) return;
		if (UC_Glyph_TideMist* Glyph = WeakThis.Get()) Glyph->ApplyWetAlongPath(Start, Glyph->GetOwnerLocation());
	};
	MoveOwner(Move);

	//再按位移键：提前结束化雾
	OpenInputWindow(EGlyphType::MoveBase, Duration, [WeakThis](int32)
	{
		UC_Glyph_TideMist* Glyph = WeakThis.Get();
		if (!IsValid(Glyph)) return;
		Glyph->StopMove();   //触发 OnFinished → 实际路径潮湿
		//灰盒美术（§8.1）：非时间轴触发的提前结束表现通知
		Glyph->OnTimelineNotify(FName(TEXT("EmergeEarly")));
		Glyph->EndAction();
	});

	//L3：沿路径生成 Segment 雾带（宽 1.5m、2s：带内 tick 失明 + 潮湿）
	if (bFogTrail)
	{
		FGlyphFieldParams Field;
		Field.Shape = EGlyphFieldShape::Segment;
		Field.SegmentStart = Start;
		Field.SegmentEnd = Start + Forward * RunningConfiguration.MoveFactor;
		Field.Width = FogTrailWidth;
		Field.Duration = FogTrailDuration;
		Field.TickInterval = FogTrailTickInterval;
		Field.Attribute = GlyphAttribute;
		Field.DamageEffect = DefaultDamageEffect;
		Field.bBlind = true;
		Field.BlindDuration = BlindDuration;
		Field.WetPercent = Params.WetPercent;
		Field.WetDuration = WetDuration;
		SpawnField(Field);
	}
}

void UC_Glyph_TideMist::ApplyWetAlongPath(const FVector& Start, const FVector& End)
{
	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	if (!LevelParams.IsValidIndex(LevelIndex)) return;

	const float WetPercent = LevelParams[LevelIndex].WetPercent;
	const FVector MidPoint = (Start + End) * 0.5f;
	const float HalfLength = FVector::Dist(Start, End) * 0.5f;
	const float HalfWidth = FMath::Max(1.f, FogTrailWidth * 0.5f);
	const FVector Segment = End - Start;
	const float LengthSq = Segment.SizeSquared();

	for (AActor* Hostile : FindHostilesInSphere(MidPoint, HalfLength + HalfWidth))
	{
		if (!IsValid(Hostile)) continue;
		const FVector Location = Hostile->GetActorLocation();
		const float T = LengthSq > KINDA_SMALL_NUMBER
			? FMath::Clamp(FVector::DotProduct(Location - Start, Segment) / LengthSq, 0.f, 1.f)
			: 0.f;
		const FVector Closest = Start + Segment * T;
		if (FVector::DistSquared(Location, Closest) <= HalfWidth * HalfWidth)
		{
			ApplyWet(Hostile, WetPercent, WetDuration);
		}
	}
}

void UC_Glyph_TideMist::BaseEventReceived_Implementation(EBaseEventType EventType, const FGlyphEventContext& Context)
{
	//变位：命中目标附加潮湿（易伤 +10/12/15%，3s；按变位刻印自身等级）
	if (EventType != EBaseEventType::OnHit || !IsValid(Context.HitActor)) return;
	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	if (!LevelParams.IsValidIndex(LevelIndex)) return;

	ApplyWet(Context.HitActor, LevelParams[LevelIndex].WetPercent, WetDuration);
}
