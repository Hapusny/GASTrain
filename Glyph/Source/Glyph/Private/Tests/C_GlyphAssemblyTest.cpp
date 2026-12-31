// D2-1：BuildRunningContext 装配自动化测试（等级/词条/顺序/钳制/变位写入保护）

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "UObject/Package.h"
#include "Glyph/C_GlyphBase.h"
#include "Glyph/C_GlyphAffixData.h"
#include "Glyph/Glyphs/C_Glyph_Zephyr.h"
#include "Glyph/Glyphs/C_Glyph_Slab.h"
#include "Tests/C_GlyphTestVariant.h"

namespace
{
	//已知数值的三级测试刻印（LevelConfigurations 三档 = L1/L2/L3）
	UC_GlyphBase* MakeTestGlyph()
	{
		UC_GlyphBase* Glyph = NewObject<UC_GlyphBase>(GetTransientPackage(), NAME_None, RF_Transient);
		Glyph->LevelConfigurations.SetNum(3);

		const float Damages[3] = { 100.f, 125.f, 150.f };
		const float SpawnDamages[3] = { 20.f, 25.f, 30.f };
		const float EffectTimes[3] = { 5.f, 5.5f, 6.f };
		for (int32 LevelIndex = 0; LevelIndex < 3; ++LevelIndex)
		{
			FGlyphConfigurationContext& Attack = Glyph->LevelConfigurations[LevelIndex].Attack;
			Attack.Damage = Damages[LevelIndex];
			Attack.Cooldown = 10.f;
			Attack.EffectTime = EffectTimes[LevelIndex];
			Attack.MoveFactor = 100.f;
			Attack.CollisionSize = FVector(100.f, 100.f, 100.f);
			Attack.SpawnActorContext.Damage = SpawnDamages[LevelIndex];
			Attack.SpawnActorContext.FireSpeed = 500.f;
			Attack.SpawnActorContext.Size = FVector(1.f, 1.f, 1.f);
			//位移槽用独立的 Move 配置
			Glyph->LevelConfigurations[LevelIndex].Move.MoveFactor = 100.f;
		}
		return Glyph;
	}

	FGlyphAffix MakeAffix(EGlyphAffixType Type, float Value)
	{
		FGlyphAffix Affix;
		Affix.AffixType = Type;
		Affix.Value = Value;
		Affix.Tier = 1;
		return Affix;
	}

	TArray<UC_GlyphBase*> NoVariants()
	{
		return TArray<UC_GlyphBase*>();
	}

	TArray<UC_GlyphBase*> SingleVariant(UC_GlyphBase* Variant)
	{
		TArray<UC_GlyphBase*> Variants;
		if (IsValid(Variant)) Variants.Add(Variant);
		return Variants;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlyphAssemblyLevelTest, "Glyph.Assembly.LevelSelection", EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FGlyphAssemblyLevelTest::RunTest(const FString& Parameters)
{
	UC_GlyphBase* Glyph = MakeTestGlyph();
	const TArray<FGlyphAffix> NoAffixes;

	const FGlyphConfigurationContext Lv1 = BuildRunningContext(Glyph, NoVariants(), EGlyphType::AttackBase, 1, NoAffixes);
	TestEqual(TEXT("Lv1 Damage"), Lv1.Damage, 100.f);
	TestEqual(TEXT("Lv1 SpawnDamage"), Lv1.SpawnActorContext.Damage, 20.f);
	TestEqual(TEXT("Lv1 EffectTime"), Lv1.EffectTime, 5.f);

	const FGlyphConfigurationContext Lv2 = BuildRunningContext(Glyph, NoVariants(), EGlyphType::AttackBase, 2, NoAffixes);
	TestEqual(TEXT("Lv2 Damage"), Lv2.Damage, 125.f);
	TestEqual(TEXT("Lv2 SpawnDamage"), Lv2.SpawnActorContext.Damage, 25.f);
	TestEqual(TEXT("Lv2 EffectTime"), Lv2.EffectTime, 5.5f);

	const FGlyphConfigurationContext Lv3 = BuildRunningContext(Glyph, NoVariants(), EGlyphType::AttackBase, 3, NoAffixes);
	TestEqual(TEXT("Lv3 Damage"), Lv3.Damage, 150.f);
	TestEqual(TEXT("Lv3 SpawnDamage"), Lv3.SpawnActorContext.Damage, 30.f);
	TestEqual(TEXT("Lv3 EffectTime"), Lv3.EffectTime, 6.f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlyphAssemblyAffixTest, "Glyph.Assembly.Affixes", EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FGlyphAssemblyAffixTest::RunTest(const FString& Parameters)
{
	UC_GlyphBase* Glyph = MakeTestGlyph();
	TArray<FGlyphAffix> Affixes;

	//每类词条单独验证 §1.2 应用公式
	Affixes.Reset(); Affixes.Add(MakeAffix(EGlyphAffixType::Damage, 0.10f));
	TestEqual(TEXT("Damage +10%"), BuildRunningContext(Glyph, NoVariants(), EGlyphType::AttackBase, 1, Affixes).Damage, 110.f);

	Affixes.Reset(); Affixes.Add(MakeAffix(EGlyphAffixType::CooldownReduction, 0.20f));
	TestEqual(TEXT("Cooldown -20%"), BuildRunningContext(Glyph, NoVariants(), EGlyphType::AttackBase, 1, Affixes).Cooldown, 8.f);

	Affixes.Reset(); Affixes.Add(MakeAffix(EGlyphAffixType::CollisionSize, 0.20f));
	TestEqual(TEXT("CollisionSize +20%"), BuildRunningContext(Glyph, NoVariants(), EGlyphType::AttackBase, 1, Affixes).CollisionSize, FVector(120.f, 120.f, 120.f));

	Affixes.Reset(); Affixes.Add(MakeAffix(EGlyphAffixType::SpawnActorDamage, 0.15f));
	TestEqual(TEXT("SpawnDamage +15%"), BuildRunningContext(Glyph, NoVariants(), EGlyphType::AttackBase, 1, Affixes).SpawnActorContext.Damage, 23.f);

	Affixes.Reset(); Affixes.Add(MakeAffix(EGlyphAffixType::EffectTime, 0.10f));
	TestEqual(TEXT("EffectTime +10%"), BuildRunningContext(Glyph, NoVariants(), EGlyphType::AttackBase, 1, Affixes).EffectTime, 5.5f);

	Affixes.Reset(); Affixes.Add(MakeAffix(EGlyphAffixType::MoveFactor, 0.25f));
	TestEqual(TEXT("MoveFactor +25%"), BuildRunningContext(Glyph, NoVariants(), EGlyphType::MoveBase, 1, Affixes).MoveFactor, 125.f);

	//层数 → Tier 映射（1~2 / 3~4 / 5+）
	TestEqual(TEXT("Tier for Layer 1"), GetAffixTierForLayer(1), 1);
	TestEqual(TEXT("Tier for Layer 2"), GetAffixTierForLayer(2), 1);
	TestEqual(TEXT("Tier for Layer 3"), GetAffixTierForLayer(3), 2);
	TestEqual(TEXT("Tier for Layer 4"), GetAffixTierForLayer(4), 2);
	TestEqual(TEXT("Tier for Layer 5"), GetAffixTierForLayer(5), 3);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlyphAssemblyOrderTest, "Glyph.Assembly.OrderAndVariantProtection", EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FGlyphAssemblyOrderTest::RunTest(const FString& Parameters)
{
	UC_GlyphBase* Glyph = MakeTestGlyph();
	UC_GlyphTestVariant* Variant = NewObject<UC_GlyphTestVariant>(GetTransientPackage(), NAME_None, RF_Transient);

	//顺序：基础 150（Lv3）→ 词条 ×1.1 → 变位 ×2 = 330
	TArray<FGlyphAffix> Affixes;
	Affixes.Add(MakeAffix(EGlyphAffixType::Damage, 0.10f));
	const FGlyphConfigurationContext Ordered = BuildRunningContext(Glyph, SingleVariant(Variant), EGlyphType::AttackBase, 3, Affixes);
	TestEqual(TEXT("Order Affix->Variant Damage"), Ordered.Damage, 330.f);

	//变位写入 Cooldown 仍被忽略
	TestEqual(TEXT("Variant Cooldown write ignored"), Ordered.Cooldown, 10.f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlyphAssemblyClampTest, "Glyph.Assembly.Clamp", EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FGlyphAssemblyClampTest::RunTest(const FString& Parameters)
{
	UC_GlyphBase* Glyph = MakeTestGlyph();
	FGlyphConfigurationContext& Attack = Glyph->LevelConfigurations[0].Attack;

	//负值/零值按 §1.2 钳制
	Attack.Damage = -10.f;
	Attack.Cooldown = 10.f;
	Attack.EffectTime = -2.f;
	Attack.MoveFactor = -1.f;
	Attack.CollisionSize = FVector(0.f, -1.f, 2.f);
	Attack.SpawnActorContext.Damage = -3.f;
	Attack.SpawnActorContext.FireSpeed = -4.f;
	Attack.SpawnActorContext.Size = FVector(0.f, 0.f, 0.f);

	const FGlyphConfigurationContext Clamped = BuildRunningContext(Glyph, NoVariants(), EGlyphType::AttackBase, 1, TArray<FGlyphAffix>());
	TestEqual(TEXT("Clamp Damage"), Clamped.Damage, 0.f);
	TestEqual(TEXT("Clamp EffectTime"), Clamped.EffectTime, 0.f);
	TestEqual(TEXT("Clamp MoveFactor"), Clamped.MoveFactor, 0.f);
	TestEqual(TEXT("Clamp SpawnDamage"), Clamped.SpawnActorContext.Damage, 0.f);
	TestEqual(TEXT("Clamp FireSpeed"), Clamped.SpawnActorContext.FireSpeed, 0.f);
	TestTrue(TEXT("Clamp CollisionSize > 0"), Clamped.CollisionSize.X > 0.f && Clamped.CollisionSize.Y > 0.f && Clamped.CollisionSize.Z > 0.f);
	TestTrue(TEXT("Clamp SpawnSize > 0"), Clamped.SpawnActorContext.Size.X > 0.f && Clamped.SpawnActorContext.Size.Y > 0.f && Clamped.SpawnActorContext.Size.Z > 0.f);

	//冷却缩减过度时钳到 0
	Attack.Cooldown = 10.f;
	TArray<FGlyphAffix> CooldownAffix;
	CooldownAffix.Add(MakeAffix(EGlyphAffixType::CooldownReduction, 2.f));
	TestEqual(TEXT("Clamp Cooldown >= 0"), BuildRunningContext(Glyph, NoVariants(), EGlyphType::AttackBase, 1, CooldownAffix).Cooldown, 0.f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlyphAssemblyMultiVariantTest, "Glyph.Assembly.MultipleVariants", EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FGlyphAssemblyMultiVariantTest::RunTest(const FString& Parameters)
{
	UC_GlyphBase* Glyph = MakeTestGlyph();
	UC_GlyphTestVariant* VariantA = NewObject<UC_GlyphTestVariant>(GetTransientPackage(), NAME_None, RF_Transient);
	UC_GlyphTestVariant* VariantB = NewObject<UC_GlyphTestVariant>(GetTransientPackage(), NAME_None, RF_Transient);

	//融合路由可产生多个变位来源：按数组顺序依次应用（每个 ×2 → 100 × 2 × 2 = 400）
	TArray<UC_GlyphBase*> Variants;
	Variants.Add(VariantA);
	Variants.Add(VariantB);
	const FGlyphConfigurationContext Multi = BuildRunningContext(Glyph, Variants, EGlyphType::AttackBase, 1, TArray<FGlyphAffix>());
	TestEqual(TEXT("Two variants both applied"), Multi.Damage, 400.f);
	TestEqual(TEXT("Multi-variant Cooldown write ignored"), Multi.Cooldown, 10.f);

	//空的变位数组等同于无变位
	const FGlyphConfigurationContext None = BuildRunningContext(Glyph, TArray<UC_GlyphBase*>(), EGlyphType::AttackBase, 1, TArray<FGlyphAffix>());
	TestEqual(TEXT("Empty variant array keeps base damage"), None.Damage, 100.f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlyphAssemblyChargeDamageTest, "Glyph.Assembly.ChargeSpawnDamage", EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FGlyphAssemblyChargeDamageTest::RunTest(const FString& Parameters)
{
	//沉砾蓄力箭：SpawnActorDamageRate 满蓄 ×1.5 作用于 SpawnActorContext.Damage（之前错用 DamageRate 导致未生效）
	UC_GlyphBase* Glyph = MakeTestGlyph();
	FGlyphConfigurationContext& Attack = Glyph->LevelConfigurations[0].Attack;
	Attack.SpawnActorContext.Damage = 10.f;
	Attack.SpawnActorContext.FireSpeed = 1800.f;
	Attack.SpawnActorContext.Range = 400.f;
	FGlyphChargeContext Charge;
	Charge.ChargeTime = 1.f;
	Charge.SpawnActorDamageRate = 1.5f;
	Charge.SpawnActorSpeedRate = 1.5f;
	Charge.SpawnActorRangeRate = 3.f;
	Attack.ChargeContexts.Add(Charge);

	const FGlyphConfigurationContext Built = BuildRunningContext(Glyph, NoVariants(), EGlyphType::AttackBase, 1, TArray<FGlyphAffix>());
	TestEqual(TEXT("Charge arrow base damage"), Built.SpawnActorContext.Damage, 10.f);

	FGlyphConfigurationContext Full = Built;
	SettleGlyphCharge(Full, 1.f);
	TestEqual(TEXT("Full charge damage x1.5"), Full.SpawnActorContext.Damage, 15.f);
	TestEqual(TEXT("Full charge speed x1.5"), Full.SpawnActorContext.FireSpeed, 2700.f);
	TestEqual(TEXT("Full charge range x3"), Full.SpawnActorContext.Range, 1200.f);

	FGlyphConfigurationContext Half = Built;
	SettleGlyphCharge(Half, 0.5f);
	TestEqual(TEXT("Half charge damage x1.25"), Half.SpawnActorContext.Damage, 12.5f);
	TestEqual(TEXT("Half charge speed x1.25"), Half.SpawnActorContext.FireSpeed, 2250.f);
	TestEqual(TEXT("Half charge range x2"), Half.SpawnActorContext.Range, 800.f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlyphAssemblyActionSpeedTest, "Glyph.Assembly.ActionSpeedTimelineRate", EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FGlyphAssemblyActionSpeedTest::RunTest(const FString& Parameters)
{
	//动作速度 = 时间轴播放速率：轻风变位加速 / 岩片变位减速写入 Context.TimelineRate
	UC_GlyphBase* Glyph = MakeTestGlyph();
	const TArray<FGlyphAffix> NoAffixes;

	const FGlyphConfigurationContext Plain = BuildRunningContext(Glyph, NoVariants(), EGlyphType::AttackBase, 1, NoAffixes);
	TestTrue(TEXT("default TimelineRate = 1"), FMath::IsNearlyEqual(Plain.TimelineRate, 1.f));

	const float ZephyrRates[3] = { 1.10f, 1.12f, 1.15f };
	for (int32 Level = 1; Level <= 3; ++Level)
	{
		UC_Glyph_Zephyr* Zephyr = NewObject<UC_Glyph_Zephyr>(GetTransientPackage(), NAME_None, RF_Transient);
		Zephyr->CurrentLevel = Level;
		const FGlyphConfigurationContext Context = BuildRunningContext(Glyph, SingleVariant(Zephyr), EGlyphType::AttackBase, 1, NoAffixes);
		TestTrue(FString::Printf(TEXT("Zephyr L%d TimelineRate"), Level), FMath::IsNearlyEqual(Context.TimelineRate, ZephyrRates[Level - 1], 0.001f));
	}

	const float SlabRates[3] = { 0.90f, 0.88f, 0.85f };
	for (int32 Level = 1; Level <= 3; ++Level)
	{
		UC_Glyph_Slab* Slab = NewObject<UC_Glyph_Slab>(GetTransientPackage(), NAME_None, RF_Transient);
		Slab->CurrentLevel = Level;
		const FGlyphConfigurationContext Context = BuildRunningContext(Glyph, SingleVariant(Slab), EGlyphType::AttackBase, 1, NoAffixes);
		TestTrue(FString::Printf(TEXT("Slab L%d TimelineRate"), Level), FMath::IsNearlyEqual(Context.TimelineRate, SlabRates[Level - 1], 0.001f));
	}

	//钳制：越界速率钳到 [0.25, 4]
	Glyph->LevelConfigurations[0].Attack.TimelineRate = 0.f;
	TestTrue(TEXT("TimelineRate clamp min 0.25"), FMath::IsNearlyEqual(BuildRunningContext(Glyph, NoVariants(), EGlyphType::AttackBase, 1, NoAffixes).TimelineRate, 0.25f));
	Glyph->LevelConfigurations[0].Attack.TimelineRate = 10.f;
	TestTrue(TEXT("TimelineRate clamp max 4"), FMath::IsNearlyEqual(BuildRunningContext(Glyph, NoVariants(), EGlyphType::AttackBase, 1, NoAffixes).TimelineRate, 4.f));

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
