// Fill out your copyright notice in the Description page of Project Settings.


#include "Glyph/Glyphs/C_Glyph_Slab.h"

UC_Glyph_Slab::UC_Glyph_Slab()
{
	GlyphID = FName(TEXT("Slab"));
	GlyphName = FName(TEXT("Slab"));
	GlyphAttribute = EGlyphAttribute::Soil;
	MaxLevel = 3;

	//松手 -> 盾击时间轴（Duration 0.5s、BashHit@0.15）
	ShieldBashTimeline = MakeTimeline(0.5f, { MakeTimelineEvent(0.15f, TEXT("BashHit")) });

	//分级结构参数
	LevelParams.SetNum(3);
	LevelParams[0].GuardPercent = 0.20f; LevelParams[0].bCounterShield = false; LevelParams[0].bBlockShield = false;
	LevelParams[1].GuardPercent = 0.25f; LevelParams[1].bCounterShield = false; LevelParams[1].bBlockShield = false;
	LevelParams[2].GuardPercent = 0.30f; LevelParams[2].bCounterShield = true;  LevelParams[2].bBlockShield = true;

	auto MakeAttack = [](float Damage)
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Damage = Damage;                                    //盾击伤害 10/12/15
		Ctx.DamageAttribute = EGlyphAttribute::Soil;
		Ctx.CollisionSize = FVector(300.f, 150.f, 150.f);      //前方盾击范围 3m（变位 +1/1.5/2m 改 X）
		Ctx.EffectTime = 0.5f;
		return Ctx;
	};
	auto MakeCounter = [](float Cooldown, float Damage, float Radius, float Window)
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Cooldown = Cooldown;
		Ctx.Damage = Damage;                                    //反击 15/18/22
		Ctx.DamageAttribute = EGlyphAttribute::Soil;
		Ctx.CollisionSize = FVector(Radius, Radius, Radius);   //盾反半径 2/2.5/3m（X = 半径）
		Ctx.EffectTime = Window;                                //盾反窗口 1.5/2/2.5s
		return Ctx;
	};
	auto MakeBlock = [](float Cooldown, float Window)
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Cooldown = Cooldown;
		Ctx.DamageAttribute = EGlyphAttribute::Soil;
		Ctx.CollisionSize = FVector(100.f, 100.f, 100.f);
		Ctx.EffectTime = Window;                                //格挡窗口 1.5/2/2.5s
		return Ctx;
	};

	LevelConfigurations.SetNum(3);

	//L1：持盾 20% + 盾击 10（2.3s 时间轴）；盾反 0.4s 前摇 + 1.5s（cd 10）；格挡 0.3s 前摇 + 1.5s（cd 6）
	LevelConfigurations[0].Attack = MakeAttack(10.f);
	LevelConfigurations[0].Skill = MakeCounter(10.f, 15.f, 200.f, 1.5f);
	LevelConfigurations[0].Move = MakeBlock(6.f, 1.5f);
	LevelConfigurations[0].AttackTimeline = MakeTimeline(2.3f, {
		MakeTimelineEvent(0.f, TEXT("Begin")),
		MakeTimelineEvent(0.3f, TEXT("Guard")),
		MakeTimelineEvent(2.3f, TEXT("Bash")) });
	LevelConfigurations[0].SkillTimeline = MakeTimeline(1.9f, {
		MakeTimelineEvent(0.f, TEXT("Begin")),
		MakeTimelineEvent(0.4f, TEXT("Counter")) });
	LevelConfigurations[0].MoveTimeline = MakeTimeline(1.8f, {
		MakeTimelineEvent(0.f, TEXT("Begin")),
		MakeTimelineEvent(0.3f, TEXT("Block")) });

	//L2：持盾 25% + 盾击 12；盾反 0.3s 前摇 + 2s（cd 12）；格挡 0.2s 前摇 + 2s（cd 6）
	LevelConfigurations[1].Attack = MakeAttack(12.f);
	LevelConfigurations[1].Skill = MakeCounter(12.f, 18.f, 250.f, 2.f);
	LevelConfigurations[1].Move = MakeBlock(6.f, 2.f);
	LevelConfigurations[1].AttackTimeline = MakeTimeline(2.3f, {
		MakeTimelineEvent(0.f, TEXT("Begin")),
		MakeTimelineEvent(0.3f, TEXT("Guard")),
		MakeTimelineEvent(2.3f, TEXT("Bash")) });
	LevelConfigurations[1].SkillTimeline = MakeTimeline(2.3f, {
		MakeTimelineEvent(0.f, TEXT("Begin")),
		MakeTimelineEvent(0.3f, TEXT("Counter")) });
	LevelConfigurations[1].MoveTimeline = MakeTimeline(2.2f, {
		MakeTimelineEvent(0.f, TEXT("Begin")),
		MakeTimelineEvent(0.2f, TEXT("Block")) });

	//L3：持盾 30% + 盾击 15；盾反 0.2s 前摇 + 2.5s 反击 22 / 3m + 护盾（cd 15）；格挡 0.1s 前摇 + 2.5s + 护盾（cd 8）
	LevelConfigurations[2].Attack = MakeAttack(15.f);
	LevelConfigurations[2].Skill = MakeCounter(15.f, 22.f, 300.f, 2.5f);
	LevelConfigurations[2].Move = MakeBlock(8.f, 2.5f);
	LevelConfigurations[2].AttackTimeline = MakeTimeline(2.3f, {
		MakeTimelineEvent(0.f, TEXT("Begin")),
		MakeTimelineEvent(0.3f, TEXT("Guard")),
		MakeTimelineEvent(2.3f, TEXT("Bash")) });
	LevelConfigurations[2].SkillTimeline = MakeTimeline(2.7f, {
		MakeTimelineEvent(0.f, TEXT("Begin")),
		MakeTimelineEvent(0.2f, TEXT("Counter")) });
	LevelConfigurations[2].MoveTimeline = MakeTimeline(2.6f, {
		MakeTimelineEvent(0.f, TEXT("Begin")),
		MakeTimelineEvent(0.1f, TEXT("Block")) });

	//L1 镜像
	AttackConfiguration = LevelConfigurations[0].Attack;
	SkillConfiguration = LevelConfigurations[0].Skill;
	MoveConfiguration = LevelConfigurations[0].Move;

	//敌人开发：AI 行为标签（GDD 七标签：普攻 / 技能 / 位移）
	ApplyAITags({ FName(TEXT("Tags.AI.Melee")) }, { FName(TEXT("Tags.AI.AOE")) }, TArray<FName>());
}

void UC_Glyph_Slab::ActivateGlyph()
{
	//每次激活重置按次标记（早于 Super 的同步事件派发）
	bBashTriggered = false;
	bCounterSucceeded = false;
	bBlockSucceeded = false;
	Super::ActivateGlyph();
}

FGlyphConfigurationContext UC_Glyph_Slab::PreProcessContext_Implementation(EGlyphType BaseGlyphType, FGlyphConfigurationContext Context)
{
	//变位：动作 / 移速 −10/12/15%、伤害 +10/12/15%、范围 +1/1.5/2m；L3 额外减伤 15%（按变位自身等级，§5.3.8）
	//生成物同样受影响：速度 / 体积 ×(1+Rate)、射程 +1/1.5/2m
	static const float Rates[3] = { 0.10f, 0.12f, 0.15f };
	static const float RangeBonus[3] = { 100.f, 150.f, 200.f };
	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	const float Rate = Rates[LevelIndex];

	Context.MontageRate *= (1.f - Rate);
	Context.MoveSpeedRate *= (1.f - Rate);
	Context.Damage *= (1.f + Rate);
	Context.CollisionSize.X += RangeBonus[LevelIndex];
	Context.SpawnActorContext.FireSpeed *= (1.f + Rate);
	Context.SpawnActorContext.Size *= (1.f + Rate);
	Context.SpawnActorContext.Range += RangeBonus[LevelIndex];
	if (LevelIndex == 2)
	{
		Context.DamageReductionBonus += 0.15f;
	}
	return Context;
}

void UC_Glyph_Slab::HandleTimelineEvent(const FGlyphTimelineEvent& Event)
{
	if (Event.EventName == FName(TEXT("Begin")))
	{
		ApplyVariantMoveSpeed();
	}
	else if (Event.EventName == FName(TEXT("Guard")))
	{
		DoGuardStart();
	}
	else if (Event.EventName == FName(TEXT("Bash")) || Event.EventName == FName(TEXT("BashHit")))
	{
		DoShieldBash();
	}
	else if (Event.EventName == FName(TEXT("Counter")))
	{
		DoCounterStart();
	}
	else if (Event.EventName == FName(TEXT("Block")))
	{
		DoBlockStart();
	}
}

void UC_Glyph_Slab::ApplyVariantMoveSpeed()
{
	//变位改写的移速倍率：执行期间生效，执行结束由清理自动移除
	if (!FMath::IsNearlyEqual(RunningConfiguration.MoveSpeedRate, 1.f))
	{
		SetMoveSpeedRate(RunningConfiguration.MoveSpeedRate, 0.f);
	}
}

void UC_Glyph_Slab::ClearGuard()
{
	if (AC_BaseCharacter* OwnerCharacter = GetOwnerCharacter())
	{
		OwnerCharacter->ClearStatus(EGlyphStatusType::Guard);
	}
}

void UC_Glyph_Slab::DoGuardStart()
{
	AC_BaseCharacter* OwnerCharacter = GetOwnerCharacter();
	if (!IsValid(OwnerCharacter)) return;

	//持盾：减伤 = 分级比例 + 变位额外减伤（DamageReductionBonus）；最长 2s
	const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
	const float BasePercent = LevelParams.IsValidIndex(LevelIndex) ? LevelParams[LevelIndex].GuardPercent : 0.2f;
	const float TotalPercent = FMath::Clamp(BasePercent + RunningConfiguration.DamageReductionBonus, 0.f, 1.f);
	ApplyGuard(OwnerCharacter, TotalPercent, GuardMaxDuration);
}

void UC_Glyph_Slab::DoShieldBash()
{
	if (bBashTriggered) return;
	bBashTriggered = true;

	//取消持盾减伤 -> 前方盾击命中（Damage 10/12/15；范围 = CollisionSize）
	ClearGuard();
	const TArray<AActor*> Targets = HitCheckForwardBox(RunningConfiguration);
	ApplyDamageToTargets(Targets, RunningConfiguration.Damage, RunningConfiguration.DamageAttribute, DefaultDamageEffect);
}

void UC_Glyph_Slab::OnSlotInputReleased(EGlyphType SlotType)
{
	//普攻（按住持盾）松开 -> 盾击：停止持盾时间轴，改播盾击时间轴（0.5s 后自动结束）
	if (GlyphType != EGlyphType::AttackBase || SlotType != EGlyphType::AttackBase) return;
	if (!IsExecutionValid() || bBashTriggered) return;

	StopTimeline();
	StartTimeline(ShieldBashTimeline);
}

void UC_Glyph_Slab::DoCounterStart()
{
	AC_BaseCharacter* OwnerCharacter = GetOwnerCharacter();
	if (!IsValid(OwnerCharacter)) return;

	bCounterSucceeded = false;
	const float Window = FMath::Max(0.05f, RunningConfiguration.EffectTime);
	//盾反窗口：免伤 + 受击回调（窗口内 RawDamage > 0 即成功，即使被免伤）
	ApplyDamageImmune(OwnerCharacter, Window);

	TWeakObjectPtr<UC_Glyph_Slab> WeakThis(this);
	BindOwnerDamaged([WeakThis](float RawDamage, float FinalDamage)
	{
		UC_Glyph_Slab* Glyph = WeakThis.Get();
		if (!IsValid(Glyph) || RawDamage <= 0.f || Glyph->bCounterSucceeded) return;
		Glyph->bCounterSucceeded = true;

		AC_BaseCharacter* Owner = Glyph->GetOwnerCharacter();
		if (!IsValid(Owner)) return;

		//成功：立即以自身为圆心反击（半径 = CollisionSize.X 2/2.5/3m；伤害 = Config.Damage 15/18/22）
		Glyph->ApplyAreaDamage(Owner->GetActorLocation(), Glyph->RunningConfiguration.CollisionSize.X,
			Glyph->RunningConfiguration.Damage, Glyph->RunningConfiguration.DamageAttribute, Glyph->DefaultDamageEffect);

		//灰盒美术（§8.1）：盾反成功（非时间轴触发）表现通知
		Glyph->OnTimelineNotify(FName(TEXT("CounterSuccess")));

		//L3：成功获得护盾 20 / 3s
		const int32 LevelIndex = FMath::Clamp(Glyph->CurrentLevel, 1, 3) - 1;
		if (Glyph->LevelParams.IsValidIndex(LevelIndex) && Glyph->LevelParams[LevelIndex].bCounterShield)
		{
			Glyph->GrantShield(Owner, Glyph->SuccessShieldAmount, Glyph->SuccessShieldDuration);
		}
	});
}

void UC_Glyph_Slab::DoBlockStart()
{
	AC_BaseCharacter* OwnerCharacter = GetOwnerCharacter();
	if (!IsValid(OwnerCharacter)) return;

	bBlockSucceeded = false;
	const float Window = FMath::Max(0.05f, RunningConfiguration.EffectTime);
	//格挡窗口：免伤 + 受击监听
	ApplyDamageImmune(OwnerCharacter, Window);

	TWeakObjectPtr<UC_Glyph_Slab> WeakThis(this);
	BindOwnerDamaged([WeakThis](float RawDamage, float FinalDamage)
	{
		UC_Glyph_Slab* Glyph = WeakThis.Get();
		if (!IsValid(Glyph) || RawDamage <= 0.f || Glyph->bBlockSucceeded) return;
		Glyph->bBlockSucceeded = true;

		//灰盒美术（§8.1）：格挡成功（非时间轴触发）表现通知
		Glyph->OnTimelineNotify(FName(TEXT("BlockSuccess")));

		//L3：格挡成功获得护盾 20 / 3s
		const int32 LevelIndex = FMath::Clamp(Glyph->CurrentLevel, 1, 3) - 1;
		if (Glyph->LevelParams.IsValidIndex(LevelIndex) && Glyph->LevelParams[LevelIndex].bBlockShield)
		{
			if (AC_BaseCharacter* Owner = Glyph->GetOwnerCharacter())
			{
				Glyph->GrantShield(Owner, Glyph->SuccessShieldAmount, Glyph->SuccessShieldDuration);
			}
		}
	});
}
