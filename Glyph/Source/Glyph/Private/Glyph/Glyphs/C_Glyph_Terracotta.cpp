// Fill out your copyright notice in the Description page of Project Settings.


#include "Glyph/Glyphs/C_Glyph_Terracotta.h"
#include "Glyph/Actors/C_GlyphSummonActor.h"

UC_Glyph_Terracotta::UC_Glyph_Terracotta()
{
	GlyphID = FName(TEXT("Terracotta"));
	GlyphName = FName(TEXT("Terracotta"));
	GlyphAttribute = EGlyphAttribute::Soil;
	MaxLevel = 3;

	//体型缩放：小 / 中 / 大（刻印表：L1 小、L2 中、L3 大；变位同表）
	BodyScales = { 0.6f, 0.8f, 1.0f };

	//分级结构参数
	LevelParams.SetNum(3);
	LevelParams[0].ChargeSearchRadius = 400.f; LevelParams[0].SplitCount = 0; LevelParams[0].SplitDamage = 3.f; LevelParams[0].Arms = 1; LevelParams[0].TauntMaxHealth = 20.f; LevelParams[0].bTauntExplode = false;
	LevelParams[1].ChargeSearchRadius = 500.f; LevelParams[1].SplitCount = 0; LevelParams[1].SplitDamage = 3.f; LevelParams[1].Arms = 2; LevelParams[1].TauntMaxHealth = 30.f; LevelParams[1].bTauntExplode = false;
	LevelParams[2].ChargeSearchRadius = 600.f; LevelParams[2].SplitCount = 2; LevelParams[2].SplitDamage = 3.f; LevelParams[2].Arms = 3; LevelParams[2].TauntMaxHealth = 40.f; LevelParams[2].bTauntExplode = true;

	//变位低配表（按变位等级 1/2/3）
	VariantChargeDamage = { 4.f, 5.f, 6.f };
	VariantChargeSearchRadius = { 400.f, 500.f, 500.f };
	VariantChargeSplitCount = { 0, 0, 2 };
	VariantTurretArms = { 1, 2, 3 };
	VariantTurretDamage = { 4.f, 3.f, 3.f };
	VariantTauntHealth = { 10.f, 15.f, 20.f };
	VariantTauntDuration = { 2.f, 3.f, 4.f };

	auto MakeAttack = [](float Damage)
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Damage = Damage;                                  //冲撞伤害 10 / 12 / 9
		Ctx.DamageAttribute = EGlyphAttribute::Soil;
		Ctx.CollisionSize = FVector(100.f, 100.f, 100.f);
		Ctx.EffectTime = 0.6f;
		return Ctx;
	};
	auto MakeTurret = [](float Cooldown, float Damage)
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Cooldown = Cooldown;
		Ctx.Damage = Damage;                                  //投石单发 10 / 6 / 5
		Ctx.DamageAttribute = EGlyphAttribute::Soil;
		Ctx.CollisionSize = FVector(100.f, 100.f, 100.f);
		Ctx.EffectTime = 4.f;                                 //持续 4s
		FGlyphSpawnActorContext Spawn;
		Spawn.Damage = Damage;
		Spawn.DamageAttribute = EGlyphAttribute::Soil;
		Spawn.FireSpeed = 1400.f;                             //14m/s
		Spawn.Range = 1000.f;                                 //10m
		Spawn.Size = FVector(0.6f, 0.6f, 0.6f);
		Ctx.SpawnActorContext = Spawn;
		return Ctx;
	};
	auto MakeTaunt = [](float Cooldown, float FlipDistance, float Duration)
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Cooldown = Cooldown;
		Ctx.DamageAttribute = EGlyphAttribute::Soil;
		Ctx.CollisionSize = FVector(100.f, 100.f, 100.f);
		Ctx.MoveFactor = FlipDistance;                        //后翻 2/3/4m
		Ctx.EffectTime = Duration;                            //嘲讽持续 3/4/5s
		return Ctx;
	};

	LevelConfigurations.SetNum(3);

	//L1：冲撞 10/索敌 4m；投石 1 臂 ×10（cd 8）；嘲讽 20 血 / 3s + 后翻 2m（cd 6）
	LevelConfigurations[0].Attack = MakeAttack(10.f);
	LevelConfigurations[0].Skill = MakeTurret(8.f, 10.f);
	LevelConfigurations[0].Move = MakeTaunt(6.f, 200.f, 3.f);
	LevelConfigurations[0].AttackTimeline = MakeTimeline(0.6f, { MakeTimelineEvent(0.15f, TEXT("Spawn")) });
	LevelConfigurations[0].SkillTimeline = MakeTimeline(0.8f, { MakeTimelineEvent(0.15f, TEXT("Spawn")) });
	LevelConfigurations[0].MoveTimeline = MakeTimeline(0.5f, {
		MakeTimelineEvent(0.05f, TEXT("Flip")) });

	//L2：冲撞 12/索敌 5m；投石 2 臂 ×6（cd 10）；嘲讽 30 血 / 4s + 后翻 3m（cd 6）
	LevelConfigurations[1].Attack = MakeAttack(12.f);
	LevelConfigurations[1].Skill = MakeTurret(10.f, 6.f);
	LevelConfigurations[1].Move = MakeTaunt(6.f, 300.f, 4.f);
	LevelConfigurations[1].AttackTimeline = MakeTimeline(0.6f, { MakeTimelineEvent(0.15f, TEXT("Spawn")) });
	LevelConfigurations[1].SkillTimeline = MakeTimeline(0.8f, { MakeTimelineEvent(0.15f, TEXT("Spawn")) });
	LevelConfigurations[1].MoveTimeline = MakeTimeline(0.5f, {
		MakeTimelineEvent(0.05f, TEXT("Flip")) });

	//L3：冲撞 9/索敌 6m + 分裂 2×3；投石 3 臂 ×5（cd 12）；嘲讽 40 血 / 5s + 被毁爆炸 2m/5 + 后翻 4m（cd 7）
	LevelConfigurations[2].Attack = MakeAttack(9.f);
	LevelConfigurations[2].Skill = MakeTurret(12.f, 5.f);
	LevelConfigurations[2].Move = MakeTaunt(7.f, 400.f, 5.f);
	LevelConfigurations[2].AttackTimeline = MakeTimeline(0.6f, { MakeTimelineEvent(0.15f, TEXT("Spawn")) });
	LevelConfigurations[2].SkillTimeline = MakeTimeline(0.8f, { MakeTimelineEvent(0.15f, TEXT("Spawn")) });
	LevelConfigurations[2].MoveTimeline = MakeTimeline(0.5f, {
		MakeTimelineEvent(0.05f, TEXT("Flip")) });

	//L1 镜像
	AttackConfiguration = LevelConfigurations[0].Attack;
	SkillConfiguration = LevelConfigurations[0].Skill;
	MoveConfiguration = LevelConfigurations[0].Move;

	//敌人开发：AI 行为标签（GDD 七标签：普攻 / 技能 / 位移）
	ApplyAITags({ FName(TEXT("Tags.AI.Ranged")) }, { FName(TEXT("Tags.AI.Summon")) }, { FName(TEXT("Tags.AI.Escape")) });
}

void UC_Glyph_Terracotta::ActivateGlyph()
{
	//记录施法起点（位移槽后翻结束后在此处生成嘲讽泥偶）
	MoveStartLocation = GetOwnerLocation();
	Super::ActivateGlyph();
}

void UC_Glyph_Terracotta::HandleTimelineEvent(const FGlyphTimelineEvent& Event)
{
	if (Event.EventName == FName(TEXT("Spawn")))
	{
		DoSpawn();
	}
	else if (Event.EventName == FName(TEXT("Flip")))
	{
		DoFlip();
	}
}

void UC_Glyph_Terracotta::DoSpawn()
{
	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	if (!LevelParams.IsValidIndex(LevelIndex)) return;
	const FTerracottaLevelParams& Level = LevelParams[LevelIndex];

	const FVector OwnerLocation = GetOwnerLocation();
	const FVector Forward = GetOwnerForward();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward).GetSafeNormal();

	FGlyphSummonParams Summon;
	Summon.Forward = Forward;
	Summon.Attribute = EGlyphAttribute::Soil;
	Summon.DamageEffect = DefaultDamageEffect;
	Summon.BodyScale = BodyScales.IsValidIndex(LevelIndex) ? BodyScales[LevelIndex] : 1.f;

	switch (GlyphType)
	{
	case EGlyphType::AttackBase:
	{
		//冲撞泥偶：前方 6m 掷出，索敌 4/5/6m，冲撞 12m/s，伤害 10/12/9，无目标 2s 消失
		Summon.Mode = EGlyphSummonMode::Charge;
		Summon.Location = OwnerLocation + Forward * ChargeThrowDistance;
		Summon.TargetSearchRadius = Level.ChargeSearchRadius;
		Summon.Damage = RunningConfiguration.Damage;
		Summon.ChargeSpeed = ChargeSpeed;
		Summon.IdleExpire = ChargeIdleExpire;
		Summon.MaxHealth = ChargeMaxHealth;
		//L3：首次撞击分裂 2 只小撞击（各 3 点、索敌 3m、待机 1.5s）
		Summon.SplitCount = Level.SplitCount;
		Summon.SplitDamage = Level.SplitDamage;
		Summon.SplitSearchRadius = SplitSearchRadius;
		Summon.SplitIdleExpire = SplitIdleExpire;
		break;
	}
	case EGlyphType::SkillBase:
	{
		//投石泥偶：身旁 1m，持续 4s，手臂 1/2/3，每 2s 齐射一轮，单发 10/6/5（14m/s、10m），索敌 10m
		const FGlyphSpawnActorContext& SpawnConfig = RunningConfiguration.SpawnActorContext;
		Summon.Mode = EGlyphSummonMode::Turret;
		Summon.Location = OwnerLocation + Right * SideOffset;
		Summon.TargetSearchRadius = TurretSearchRadius;
		Summon.Damage = SpawnConfig.Damage;
		Summon.Arms = FMath::Max(1, Level.Arms);
		Summon.Duration = RunningConfiguration.EffectTime > 0.f ? RunningConfiguration.EffectTime : 4.f;
		Summon.VolleyInterval = TurretVolleyInterval;
		Summon.ProjectileSpeed = SpawnConfig.FireSpeed > 0.f ? SpawnConfig.FireSpeed : TurretProjectileSpeed;
		Summon.ProjectileRange = SpawnConfig.Range > 0.f ? SpawnConfig.Range : TurretProjectileRange;
		Summon.MaxHealth = TurretMaxHealth;
		break;
	}
	case EGlyphType::MoveBase:
	{
		//嘲讽泥偶：生成在记录的施法起点（后翻结束后才生成，不卡玩家），生命 20/30/40，持续 3/4/5s，嘲讽半径 4m；L3 被摧毁爆炸 2m/5 点
		Summon.Mode = EGlyphSummonMode::Taunt;
		Summon.Location = MoveStartLocation;
		Summon.MaxHealth = Level.TauntMaxHealth;
		Summon.Duration = RunningConfiguration.EffectTime > 0.f ? RunningConfiguration.EffectTime : 3.f;
		Summon.TauntRadius = TauntRadius;
		if (Level.bTauntExplode)
		{
			Summon.ExplodeOnDeathRadius = TauntExplodeRadius;
			Summon.ExplodeOnDeathDamage = TauntExplodeDamage;
		}
		break;
	}
	default:
		return;
	}

	SpawnSummon(Summon);
}

void UC_Glyph_Terracotta::DoFlip()
{
	//后翻 2/3/4m（Sweep）；后翻结束（OnFinished）才在记录的起点生成嘲讽泥偶，避免生成在玩家脚下卡住玩家
	FGlyphMoveRequest Move;
	Move.Direction = -GetOwnerForward();
	Move.Distance = RunningConfiguration.MoveFactor;
	Move.Duration = FlipDuration;
	Move.Mode = EGlyphMoveMode::Sweep;
	TWeakObjectPtr<UC_Glyph_Terracotta> WeakThis(this);
	Move.OnFinished = [WeakThis]()
	{
		if (UC_Glyph_Terracotta* Glyph = WeakThis.Get()) Glyph->DoSpawn();
	};
	MoveOwner(Move);
}

void UC_Glyph_Terracotta::BaseEventReceived_Implementation(EBaseEventType EventType, const FGlyphEventContext& Context)
{
	//变位：OnCast 时按本位槽召唤对应泥偶（数值取变位自身等级的低配表）
	if (EventType != EBaseEventType::OnCast) return;

	//本位槽：优先取事件来源本位刻印（融合主源也适用），回退用自身变位槽位
	EGlyphType BaseSlot = EGlyphType::None;
	if (IsValid(Context.BaseGlyph) && (Context.BaseGlyph->GlyphType == EGlyphType::AttackBase
		|| Context.BaseGlyph->GlyphType == EGlyphType::SkillBase
		|| Context.BaseGlyph->GlyphType == EGlyphType::MoveBase))
	{
		BaseSlot = Context.BaseGlyph->GlyphType;
	}
	else
	{
		switch (GlyphType)
		{
		case EGlyphType::AttackVariant: BaseSlot = EGlyphType::AttackBase; break;
		case EGlyphType::SkillVariant:  BaseSlot = EGlyphType::SkillBase; break;
		case EGlyphType::MoveVariant:   BaseSlot = EGlyphType::MoveBase; break;
		default: return;
		}
	}

	SpawnVariantSummon(BaseSlot, Context);
}

void UC_Glyph_Terracotta::SpawnVariantSummon(EGlyphType BaseSlot, const FGlyphEventContext& Context)
{
	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	const FVector OwnerLocation = IsValid(Context.BaseGlyph) ? Context.BaseGlyph->GetOwnerLocation() : GetOwnerLocation();
	const FVector Forward = IsValid(Context.BaseGlyph) ? Context.BaseGlyph->GetOwnerForward() : GetOwnerForward();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward).GetSafeNormal();

	FGlyphSummonParams Summon;
	Summon.Forward = Forward;
	Summon.Attribute = EGlyphAttribute::Soil;
	Summon.DamageEffect = DefaultDamageEffect;
	Summon.BodyScale = BodyScales.IsValidIndex(LevelIndex) ? BodyScales[LevelIndex] : 1.f;

	if (BaseSlot == EGlyphType::AttackBase)
	{
		//变位·撞击：施放本位时身侧 1m；伤害 4/5/6、索敌 4/5/5m；L3 分裂 2×1（索敌 3m）
		Summon.Mode = EGlyphSummonMode::Charge;
		Summon.Location = OwnerLocation + Right * SideOffset;
		Summon.TargetSearchRadius = VariantChargeSearchRadius.IsValidIndex(LevelIndex) ? VariantChargeSearchRadius[LevelIndex] : 400.f;
		Summon.Damage = VariantChargeDamage.IsValidIndex(LevelIndex) ? VariantChargeDamage[LevelIndex] : 4.f;
		Summon.ChargeSpeed = ChargeSpeed;
		Summon.IdleExpire = ChargeIdleExpire;
		Summon.MaxHealth = ChargeMaxHealth;
		Summon.SplitCount = VariantChargeSplitCount.IsValidIndex(LevelIndex) ? VariantChargeSplitCount[LevelIndex] : 0;
		Summon.SplitDamage = VariantChargeSplitDamage;
		Summon.SplitSearchRadius = SplitSearchRadius;
		Summon.SplitIdleExpire = SplitIdleExpire;
	}
	else if (BaseSlot == EGlyphType::SkillBase)
	{
		//变位·投石：身旁 1m；手臂 1/2/3、单发 4/3/3、4s、2s 一轮、10m
		Summon.Mode = EGlyphSummonMode::Turret;
		Summon.Location = OwnerLocation + Right * SideOffset;
		Summon.TargetSearchRadius = TurretSearchRadius;
		Summon.Damage = VariantTurretDamage.IsValidIndex(LevelIndex) ? VariantTurretDamage[LevelIndex] : 4.f;
		Summon.Arms = VariantTurretArms.IsValidIndex(LevelIndex) ? FMath::Max(1, VariantTurretArms[LevelIndex]) : 1;
		Summon.Duration = 4.f;
		Summon.VolleyInterval = TurretVolleyInterval;
		Summon.ProjectileSpeed = TurretProjectileSpeed;
		Summon.ProjectileRange = TurretProjectileRange;
		Summon.MaxHealth = TurretMaxHealth;
	}
	else if (BaseSlot == EGlyphType::MoveBase)
	{
		//变位·嘲讽：原点；生命 10/15/20、持续 2/3/4s、范围 3m；L3 被毁爆炸 2m/3 点
		Summon.Mode = EGlyphSummonMode::Taunt;
		Summon.Location = OwnerLocation;
		Summon.MaxHealth = VariantTauntHealth.IsValidIndex(LevelIndex) ? VariantTauntHealth[LevelIndex] : 10.f;
		Summon.Duration = VariantTauntDuration.IsValidIndex(LevelIndex) ? VariantTauntDuration[LevelIndex] : 2.f;
		Summon.TauntRadius = VariantTauntRadius;
		if (LevelIndex == 2)
		{
			Summon.ExplodeOnDeathRadius = TauntExplodeRadius;
			Summon.ExplodeOnDeathDamage = VariantTauntExplodeDamage;
		}
	}
	else
	{
		return;
	}

	SpawnSummon(Summon);
}
