// Fill out your copyright notice in the Description page of Project Settings.


#include "Glyph/Glyphs/C_Glyph_Rift.h"

UC_Glyph_Rift::UC_Glyph_Rift()
{
	GlyphID = FName(TEXT("Rift"));
	GlyphName = FName(TEXT("Rift"));
	GlyphAttribute = EGlyphAttribute::Wind;
	MaxLevel = 3;

	//分级结构参数
	LevelParams.SetNum(3);
	LevelParams[0].bSweepAttack = false; LevelParams[0].bStrongAttackWindow = false; LevelParams[0].StageInterval = 0.33f;
	LevelParams[1].bSweepAttack = false; LevelParams[1].bStrongAttackWindow = false; LevelParams[1].StageInterval = 0.25f;
	LevelParams[2].bSweepAttack = true;  LevelParams[2].bStrongAttackWindow = true;  LevelParams[2].StageInterval = 0.2f;

	auto MakeAttack = [](float Damage, const FVector& Size)
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Damage = Damage;
		Ctx.DamageAttribute = EGlyphAttribute::Wind;
		Ctx.CollisionSize = Size;
		return Ctx;
	};
	auto MakeSkill = [](float Cooldown, float Damage, float Advance)
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Cooldown = Cooldown;
		Ctx.Damage = Damage;
		Ctx.DamageAttribute = EGlyphAttribute::Wind;
		Ctx.CollisionSize = FVector(300.f, 120.f, 120.f);  //前方 3m 突刺 / 强普 3m
		Ctx.MoveFactor = Advance;                           //每段前进 2/3/4m
		//L3 强普：伤害 10、距离取 CollisionSize.X（3m）
		Ctx.SpawnActorContext.Damage = 10.f;
		Ctx.SpawnActorContext.DamageAttribute = EGlyphAttribute::Wind;
		Ctx.SpawnActorContext.Range = 300.f;
		return Ctx;
	};
	auto MakeMove = [](float Cooldown, float Distance)
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Cooldown = Cooldown;
		Ctx.DamageAttribute = EGlyphAttribute::Wind;
		Ctx.CollisionSize = FVector(100.f, 100.f, 100.f);
		Ctx.MoveFactor = Distance;
		Ctx.EffectTime = 0.2f;
		return Ctx;
	};

	const FVector ThrustSize(300.f, 120.f, 120.f);
	const FVector SweepSize(300.f, 240.f, 150.f);

	LevelConfigurations.SetNum(3);

	//L1：突刺 10；3 段 ×8（间隔 0.33s，每段前进 2m，cd 6）；瞬身 2m（cd 5）
	LevelConfigurations[0].Attack = MakeAttack(10.f, ThrustSize);
	LevelConfigurations[0].Skill = MakeSkill(6.f, 8.f, 200.f);
	LevelConfigurations[0].Move = MakeMove(5.f, 200.f);
	LevelConfigurations[0].AttackTimeline = MakeTimeline(0.8f, { MakeTimelineEvent(0.3f, TEXT("Hit")) });
	LevelConfigurations[0].SkillTimeline = MakeTimeline(0.99f, { MakeTimelineEvent(0.05f, TEXT("Stage"), 0.33f, 3) });
	LevelConfigurations[0].MoveTimeline = MakeTimeline(0.2f, { MakeTimelineEvent(0.05f, TEXT("Blink")) });

	//L2：2 连 ×6；3 段 ×10（间隔 0.25s，每段前进 3m，cd 8）；瞬身 3m（cd 5）
	LevelConfigurations[1].Attack = MakeAttack(6.f, ThrustSize);
	LevelConfigurations[1].Skill = MakeSkill(8.f, 10.f, 300.f);
	LevelConfigurations[1].Move = MakeMove(5.f, 300.f);
	LevelConfigurations[1].AttackTimeline = MakeTimeline(0.8f, { MakeTimelineEvent(0.2f, TEXT("Hit")), MakeTimelineEvent(0.5f, TEXT("Hit")) });
	LevelConfigurations[1].SkillTimeline = MakeTimeline(0.75f, { MakeTimelineEvent(0.05f, TEXT("Stage"), 0.25f, 3) });
	LevelConfigurations[1].MoveTimeline = MakeTimeline(0.2f, { MakeTimelineEvent(0.05f, TEXT("Blink")) });

	//L3：横扫 15；3 段 ×12（间隔 0.2s，每段前进 4m，cd 10，每段后 0.4s 强普窗口）；瞬身 4m（cd 7）
	LevelConfigurations[2].Attack = MakeAttack(15.f, SweepSize);
	LevelConfigurations[2].Skill = MakeSkill(10.f, 12.f, 400.f);
	LevelConfigurations[2].Move = MakeMove(7.f, 400.f);
	LevelConfigurations[2].AttackTimeline = MakeTimeline(1.f, { MakeTimelineEvent(0.5f, TEXT("Hit")) });
	LevelConfigurations[2].SkillTimeline = MakeTimeline(0.6f, { MakeTimelineEvent(0.05f, TEXT("Stage"), 0.2f, 3) });
	LevelConfigurations[2].MoveTimeline = MakeTimeline(0.2f, { MakeTimelineEvent(0.05f, TEXT("Blink")) });

	//L1 镜像
	AttackConfiguration = LevelConfigurations[0].Attack;
	SkillConfiguration = LevelConfigurations[0].Skill;
	MoveConfiguration = LevelConfigurations[0].Move;
}

void UC_Glyph_Rift::ActivateGlyph()
{
	//激活时记录技能原点（早于 Super 派发时间轴同步事件）
	SkillOrigin = GetOwnerLocation();
	Super::ActivateGlyph();
}

FGlyphConfigurationContext UC_Glyph_Rift::PreProcessContext_Implementation(EGlyphType BaseGlyphType, FGlyphConfigurationContext Context)
{
	//变位：攻击穿透障碍 + 无视抗性概率 10/12/15%（按变位刻印自身等级，§5.3.6）
	static const float Chances[3] = { 0.10f, 0.12f, 0.15f };
	Context.bIgnoreObstacle = true;
	Context.IgnoreResistanceChance = Chances[FMath::Clamp(CurrentLevel, 1, 3) - 1];
	return Context;
}

void UC_Glyph_Rift::HandleTimelineEvent(const FGlyphTimelineEvent& Event)
{
	if (Event.EventName == FName(TEXT("Hit")))
	{
		DoAttackHit();
	}
	else if (Event.EventName == FName(TEXT("Stage")))
	{
		DoSkillStage();
	}
	else if (Event.EventName == FName(TEXT("Blink")))
	{
		DoBlink();
	}
}

void UC_Glyph_Rift::DoAttackHit()
{
	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	const bool bSweep = LevelParams.IsValidIndex(LevelIndex) && LevelParams[LevelIndex].bSweepAttack;

	//L1/L2 前方直线突刺（受障碍阻挡；变位 bIgnoreObstacle 忽略）；L3 前方横扫（盒判定）
	const TArray<AActor*> Targets = bSweep
		? HitCheckForwardBox(RunningConfiguration)
		: HitCheckForwardLine(RunningConfiguration);
	ApplyDamageToTargets(Targets, RunningConfiguration.Damage, RunningConfiguration.DamageAttribute, DefaultDamageEffect);
}

void UC_Glyph_Rift::DoSkillStage()
{
	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	const FRiftLevelParams* Params = LevelParams.IsValidIndex(LevelIndex) ? &LevelParams[LevelIndex] : nullptr;

	//每段前方命中（8/10/12）
	const TArray<AActor*> Targets = HitCheckForwardLine(RunningConfiguration);
	ApplyDamageToTargets(Targets, RunningConfiguration.Damage, RunningConfiguration.DamageAttribute, DefaultDamageEffect);

	//每段 Sweep 前进 2/3/4m（MoveFactor）
	FGlyphMoveRequest Move;
	Move.Direction = GetOwnerForward();
	Move.Distance = RunningConfiguration.MoveFactor;
	Move.Duration = FMath::Max(0.05f, (Params ? Params->StageInterval : 0.25f) * StageMoveDurationScale);
	Move.Mode = EGlyphMoveMode::Sweep;
	MoveOwner(Move);

	//L3：每段后开 0.4s 强普窗口（按普攻键触发；不打断技能段继续）
	if (Params && Params->bStrongAttackWindow)
	{
		TWeakObjectPtr<UC_Glyph_Rift> WeakThis(this);
		OpenInputWindow(EGlyphType::AttackBase, StrongAttackWindow, [WeakThis](int32)
		{
			if (UC_Glyph_Rift* Glyph = WeakThis.Get()) Glyph->DoStrongAttack();
		});
	}
}

void UC_Glyph_Rift::DoStrongAttack()
{
	//强普：瞬移回技能原点 + 前方 3m 命中 10 伤（SpawnActorContext.Damage）
	TeleportOwner(SkillOrigin);

	//灰盒美术（§8.1）：非时间轴触发的强普表现通知（瞬移回原点后再通知，BP 读施法者位置）
	OnTimelineNotify(FName(TEXT("StrongAttack")));

	const TArray<AActor*> Targets = HitCheckForwardLine(RunningConfiguration);
	const float StrongDamage = RunningConfiguration.SpawnActorContext.Damage > 0.f
		? RunningConfiguration.SpawnActorContext.Damage
		: RunningConfiguration.Damage;
	ApplyDamageToTargets(Targets, StrongDamage, RunningConfiguration.DamageAttribute, DefaultDamageEffect);
}

void UC_Glyph_Rift::DoBlink()
{
	//瞬身（Blink 立即位移，距离 = MoveFactor 2/3/4m）
	FGlyphMoveRequest Move;
	Move.Direction = GetOwnerForward();
	Move.Distance = RunningConfiguration.MoveFactor;
	Move.Duration = 0.f;
	Move.Mode = EGlyphMoveMode::Blink;
	MoveOwner(Move);
}
