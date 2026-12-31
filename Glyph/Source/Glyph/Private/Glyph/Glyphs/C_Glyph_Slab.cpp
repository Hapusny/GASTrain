// Fill out your copyright notice in the Description page of Project Settings.


#include "Glyph/Glyphs/C_Glyph_Slab.h"
#include "Character/C_BaseCharacter.h"
#include "GlyphLog.h"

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
	LevelParams[0].GuardPercent = 0.25f; LevelParams[0].bCounterShield = false; LevelParams[0].bBlockShield = false;
	LevelParams[0].VariantMoveSpeedRate = 0.90f; LevelParams[0].VariantDamageReduction = 0.f;  LevelParams[0].VariantDamageBonus = 0.10f; LevelParams[0].VariantRangeBonus = 100.f; LevelParams[0].VariantActionSpeedRate = 0.90f;
	LevelParams[1].GuardPercent = 0.30f; LevelParams[1].bCounterShield = false; LevelParams[1].bBlockShield = false;
	LevelParams[1].VariantMoveSpeedRate = 0.88f; LevelParams[1].VariantDamageReduction = 0.f;  LevelParams[1].VariantDamageBonus = 0.12f; LevelParams[1].VariantRangeBonus = 150.f; LevelParams[1].VariantActionSpeedRate = 0.88f;
	LevelParams[2].GuardPercent = 0.35f; LevelParams[2].bCounterShield = true;  LevelParams[2].bBlockShield = true;
	LevelParams[2].VariantMoveSpeedRate = 0.85f; LevelParams[2].VariantDamageReduction = 0.15f; LevelParams[2].VariantDamageBonus = 0.15f; LevelParams[2].VariantRangeBonus = 200.f; LevelParams[2].VariantActionSpeedRate = 0.85f;

	auto MakeAttack = [](float Damage)
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Damage = Damage;                                    //盾击伤害 12/14/18
		Ctx.DamageAttribute = EGlyphAttribute::Soil;
		Ctx.CollisionSize = FVector(300.f, 150.f, 150.f);      //前方盾击范围 3m（变位 +1/1.5/2m 改 X）
		return Ctx;
	};
	auto MakeCounter = [](float Cooldown, float Damage, float Radius, float Window)
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Cooldown = Cooldown;
		Ctx.Damage = Damage;                                    //反击 18/21/26
		Ctx.DamageAttribute = EGlyphAttribute::Soil;
		Ctx.CollisionSize = FVector(Radius, Radius, Radius);   //盾反半径 2/2.5/3m（X = 半径）
		Ctx.EffectTime = Window;                                //盾反窗口 1.5/2/2.5s
		return Ctx;
	};
	auto MakeBlock = [](float Cooldown, float Window)
	{
		FGlyphConfigurationContext Ctx;
		Ctx.Cooldown = Cooldown;
		Ctx.EffectTime = Window;                                //格挡窗口 2/2.5/3s
		return Ctx;
	};

	LevelConfigurations.SetNum(3);

	//L1：持盾 25% + 盾击 12（2.3s 时间轴）；盾反 0.4s 前摇 + 1.5s（cd 10）；格挡 0.3s 前摇 + 2s（cd 5）
	LevelConfigurations[0].Attack = MakeAttack(12.f);
	LevelConfigurations[0].Skill = MakeCounter(10.f, 18.f, 200.f, 1.5f);
	LevelConfigurations[0].Move = MakeBlock(5.f, 2.f);
	LevelConfigurations[0].AttackTimeline = MakeTimeline(2.3f, {
		MakeTimelineEvent(0.f, TEXT("Begin")),
		MakeTimelineEvent(0.3f, TEXT("Guard")),
		MakeTimelineEvent(2.3f, TEXT("Bash")) });
	LevelConfigurations[0].SkillTimeline = MakeTimeline(1.9f, {
		MakeTimelineEvent(0.f, TEXT("Begin")),
		MakeTimelineEvent(0.4f, TEXT("Counter")) });
	LevelConfigurations[0].MoveTimeline = MakeTimeline(2.3f, {
		MakeTimelineEvent(0.f, TEXT("Begin")),
		MakeTimelineEvent(0.3f, TEXT("Block")) });

	//L2：持盾 30% + 盾击 14；盾反 0.3s 前摇 + 2s（cd 12）；格挡 0.2s 前摇 + 2.5s（cd 5）
	LevelConfigurations[1].Attack = MakeAttack(14.f);
	LevelConfigurations[1].Skill = MakeCounter(12.f, 21.f, 250.f, 2.f);
	LevelConfigurations[1].Move = MakeBlock(5.f, 2.5f);
	LevelConfigurations[1].AttackTimeline = MakeTimeline(2.3f, {
		MakeTimelineEvent(0.f, TEXT("Begin")),
		MakeTimelineEvent(0.3f, TEXT("Guard")),
		MakeTimelineEvent(2.3f, TEXT("Bash")) });
	LevelConfigurations[1].SkillTimeline = MakeTimeline(2.3f, {
		MakeTimelineEvent(0.f, TEXT("Begin")),
		MakeTimelineEvent(0.3f, TEXT("Counter")) });
	LevelConfigurations[1].MoveTimeline = MakeTimeline(2.7f, {
		MakeTimelineEvent(0.f, TEXT("Begin")),
		MakeTimelineEvent(0.2f, TEXT("Block")) });

	//L3：持盾 35% + 盾击 18；盾反 0.2s 前摇 + 2.5s 反击 26 / 3m + 护盾（cd 15）；格挡 0.1s 前摇 + 3s + 护盾（cd 6）
	LevelConfigurations[2].Attack = MakeAttack(18.f);
	LevelConfigurations[2].Skill = MakeCounter(15.f, 26.f, 300.f, 2.5f);
	LevelConfigurations[2].Move = MakeBlock(6.f, 3.f);
	LevelConfigurations[2].AttackTimeline = MakeTimeline(2.3f, {
		MakeTimelineEvent(0.f, TEXT("Begin")),
		MakeTimelineEvent(0.3f, TEXT("Guard")),
		MakeTimelineEvent(2.3f, TEXT("Bash")) });
	LevelConfigurations[2].SkillTimeline = MakeTimeline(2.7f, {
		MakeTimelineEvent(0.f, TEXT("Begin")),
		MakeTimelineEvent(0.2f, TEXT("Counter")) });
	LevelConfigurations[2].MoveTimeline = MakeTimeline(3.1f, {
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
	//变位：执行期配置修正——伤害 +10/12/15%、范围 +1/1.5/2m（生成物同步：速度 / 体积 ×(1+Rate)、射程 +RangeBonus）
	//动作速度 −10/12/15%：本位时间轴播放速率变慢
	//移速降低与 L3 额外减伤属于常驻槽位效果，见 ApplySlotEffect（不随执行结束移除）
	const FSlabLevelParams* Params = GetLevelParams(LevelParams);
	if (!Params) return Context;

	const float Rate = Params->VariantDamageBonus;
	Context.Damage *= (1.f + Rate);
	Context.CollisionSize.X += Params->VariantRangeBonus;
	Context.SpawnActorContext.FireSpeed *= (1.f + Rate);
	Context.SpawnActorContext.Size *= (1.f + Rate);
	Context.SpawnActorContext.Range += Params->VariantRangeBonus;
	Context.TimelineRate *= Params->VariantActionSpeedRate;
	return Context;
}

void UC_Glyph_Slab::ApplySlotEffect(EGlyphType SlotType, AC_BaseCharacter* OwnerCharacter)
{
	//变位槽效果：位于任意变位槽期间移速 ×0.90/0.88/0.85；L3 额外常驻减伤 15%
	const bool bVariantSlot = SlotType == EGlyphType::AttackVariant || SlotType == EGlyphType::SkillVariant || SlotType == EGlyphType::MoveVariant;
	if (!bVariantSlot || !IsValid(OwnerCharacter)) return;
	const FSlabLevelParams* Params = GetLevelParams(LevelParams);
	if (!Params) return;

	OwnerCharacter->AddMoveSpeedModifier(this, Params->VariantMoveSpeedRate, 0.f);
	if (Params->VariantDamageReduction > 0.f)
	{
		OwnerCharacter->AddDamageReductionModifier(this, Params->VariantDamageReduction);
	}
	UE_LOG(LogGlyph, Log, TEXT("Slot effect: Slab (%s) MoveSpeed x%.2f Reduction +%.2f"),
		*GetGlyphID().ToString(), Params->VariantMoveSpeedRate, Params->VariantDamageReduction);
}

void UC_Glyph_Slab::RemoveSlotEffect(EGlyphType SlotType, AC_BaseCharacter* OwnerCharacter)
{
	if (!IsValid(OwnerCharacter)) return;
	OwnerCharacter->RemoveMoveSpeedModifiers(this);
	OwnerCharacter->RemoveDamageReductionModifiers(this);
}

void UC_Glyph_Slab::HandleTimelineEvent(const FGlyphTimelineEvent& Event)
{
	if (Event.EventName == FName(TEXT("Guard")))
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

	//持盾：减伤 = 分级比例；最长 2s
	const FSlabLevelParams* Params = GetLevelParams(LevelParams);
	const float TotalPercent = FMath::Clamp(Params ? Params->GuardPercent : 0.2f, 0.f, 1.f);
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
