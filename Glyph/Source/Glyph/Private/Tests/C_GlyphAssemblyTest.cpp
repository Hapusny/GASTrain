// D2-1：BuildRunningContext 装配自动化测试（等级/词条/顺序/钳制/变位写入保护）

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "UObject/Package.h"
#include "Glyph/C_GlyphBase.h"
#include "Glyph/C_GlyphAffixData.h"
#include "Tests/C_GlyphTestVariant.h"

namespace
{
	//已知数值的测试刻印：伤害 100 / 生成物伤害 20 / 效果时间 5 / 冷却 10 / 位移系数 100
	UC_GlyphBase* MakeTestGlyph()
	{
		UC_GlyphBase* Glyph = NewObject<UC_GlyphBase>(GetTransientPackage(), NAME_None, RF_Transient);
		Glyph->AttackConfiguration.Damage = 100.f;
		Glyph->AttackConfiguration.Cooldown = 10.f;
		Glyph->AttackConfiguration.EffectTime = 5.f;
		Glyph->AttackConfiguration.MoveFactor = 100.f;
		Glyph->AttackConfiguration.CollisionSize = FVector(100.f, 100.f, 100.f);
		Glyph->AttackConfiguration.SpawnActorContext.Damage = 20.f;
		Glyph->AttackConfiguration.SpawnActorContext.FireSpeed = 500.f;
		Glyph->AttackConfiguration.SpawnActorContext.Size = FVector(1.f, 1.f, 1.f);
		//位移槽用独立的 MoveConfiguration
		Glyph->MoveConfiguration.MoveFactor = 100.f;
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
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlyphAssemblyLevelTest, "Glyph.Assembly.LevelScaling", EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FGlyphAssemblyLevelTest::RunTest(const FString& Parameters)
{
	UC_GlyphBase* Glyph = MakeTestGlyph();
	const TArray<FGlyphAffix> NoAffixes;

	const FGlyphConfigurationContext Lv1 = BuildRunningContext(Glyph, nullptr, EGlyphType::AttackBase, 1, NoAffixes);
	TestEqual(TEXT("Lv1 Damage"), Lv1.Damage, 100.f);
	TestEqual(TEXT("Lv1 SpawnDamage"), Lv1.SpawnActorContext.Damage, 20.f);
	TestEqual(TEXT("Lv1 EffectTime"), Lv1.EffectTime, 5.f);

	const FGlyphConfigurationContext Lv2 = BuildRunningContext(Glyph, nullptr, EGlyphType::AttackBase, 2, NoAffixes);
	TestEqual(TEXT("Lv2 Damage"), Lv2.Damage, 125.f);
	TestEqual(TEXT("Lv2 SpawnDamage"), Lv2.SpawnActorContext.Damage, 25.f);
	TestEqual(TEXT("Lv2 EffectTime"), Lv2.EffectTime, 5.5f);

	const FGlyphConfigurationContext Lv3 = BuildRunningContext(Glyph, nullptr, EGlyphType::AttackBase, 3, NoAffixes);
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
	TestEqual(TEXT("Damage +10%"), BuildRunningContext(Glyph, nullptr, EGlyphType::AttackBase, 1, Affixes).Damage, 110.f);

	Affixes.Reset(); Affixes.Add(MakeAffix(EGlyphAffixType::CooldownReduction, 0.20f));
	TestEqual(TEXT("Cooldown -20%"), BuildRunningContext(Glyph, nullptr, EGlyphType::AttackBase, 1, Affixes).Cooldown, 8.f);

	Affixes.Reset(); Affixes.Add(MakeAffix(EGlyphAffixType::CollisionSize, 0.20f));
	TestEqual(TEXT("CollisionSize +20%"), BuildRunningContext(Glyph, nullptr, EGlyphType::AttackBase, 1, Affixes).CollisionSize, FVector(120.f, 120.f, 120.f));

	Affixes.Reset(); Affixes.Add(MakeAffix(EGlyphAffixType::SpawnActorDamage, 0.15f));
	TestEqual(TEXT("SpawnDamage +15%"), BuildRunningContext(Glyph, nullptr, EGlyphType::AttackBase, 1, Affixes).SpawnActorContext.Damage, 23.f);

	Affixes.Reset(); Affixes.Add(MakeAffix(EGlyphAffixType::EffectTime, 0.10f));
	TestEqual(TEXT("EffectTime +10%"), BuildRunningContext(Glyph, nullptr, EGlyphType::AttackBase, 1, Affixes).EffectTime, 5.5f);

	Affixes.Reset(); Affixes.Add(MakeAffix(EGlyphAffixType::MoveFactor, 0.25f));
	TestEqual(TEXT("MoveFactor +25%"), BuildRunningContext(Glyph, nullptr, EGlyphType::MoveBase, 1, Affixes).MoveFactor, 125.f);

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

	//顺序：基础 100 → Lv3 ×1.5 → 词条 ×1.1 → 变位 ×2 = 330
	TArray<FGlyphAffix> Affixes;
	Affixes.Add(MakeAffix(EGlyphAffixType::Damage, 0.10f));
	const FGlyphConfigurationContext Ordered = BuildRunningContext(Glyph, Variant, EGlyphType::AttackBase, 3, Affixes);
	TestEqual(TEXT("Order Level->Affix->Variant Damage"), Ordered.Damage, 330.f);

	//变位写入 Cooldown 仍被忽略；MontageRate 已解禁（§3.3 轻风/岩片变位需要）
	TestEqual(TEXT("Variant Cooldown write ignored"), Ordered.Cooldown, 10.f);
	TestEqual(TEXT("Variant MontageRate write allowed"), Ordered.MontageRate, 0.5f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlyphAssemblyClampTest, "Glyph.Assembly.Clamp", EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FGlyphAssemblyClampTest::RunTest(const FString& Parameters)
{
	UC_GlyphBase* Glyph = MakeTestGlyph();

	//负值/零值按 §1.2 钳制
	Glyph->AttackConfiguration.Damage = -10.f;
	Glyph->AttackConfiguration.Cooldown = 10.f;
	Glyph->AttackConfiguration.EffectTime = -2.f;
	Glyph->AttackConfiguration.MoveFactor = -1.f;
	Glyph->AttackConfiguration.CollisionSize = FVector(0.f, -1.f, 2.f);
	Glyph->AttackConfiguration.SpawnActorContext.Damage = -3.f;
	Glyph->AttackConfiguration.SpawnActorContext.FireSpeed = -4.f;
	Glyph->AttackConfiguration.SpawnActorContext.Size = FVector(0.f, 0.f, 0.f);

	const FGlyphConfigurationContext Clamped = BuildRunningContext(Glyph, nullptr, EGlyphType::AttackBase, 1, TArray<FGlyphAffix>());
	TestEqual(TEXT("Clamp Damage"), Clamped.Damage, 0.f);
	TestEqual(TEXT("Clamp EffectTime"), Clamped.EffectTime, 0.f);
	TestEqual(TEXT("Clamp MoveFactor"), Clamped.MoveFactor, 0.f);
	TestEqual(TEXT("Clamp SpawnDamage"), Clamped.SpawnActorContext.Damage, 0.f);
	TestEqual(TEXT("Clamp FireSpeed"), Clamped.SpawnActorContext.FireSpeed, 0.f);
	TestTrue(TEXT("Clamp CollisionSize > 0"), Clamped.CollisionSize.X > 0.f && Clamped.CollisionSize.Y > 0.f && Clamped.CollisionSize.Z > 0.f);
	TestTrue(TEXT("Clamp SpawnSize > 0"), Clamped.SpawnActorContext.Size.X > 0.f && Clamped.SpawnActorContext.Size.Y > 0.f && Clamped.SpawnActorContext.Size.Z > 0.f);

	//冷却缩减过度时钳到 0
	Glyph->AttackConfiguration.Cooldown = 10.f;
	TArray<FGlyphAffix> CooldownAffix;
	CooldownAffix.Add(MakeAffix(EGlyphAffixType::CooldownReduction, 2.f));
	TestEqual(TEXT("Clamp Cooldown >= 0"), BuildRunningContext(Glyph, nullptr, EGlyphType::AttackBase, 1, CooldownAffix).Cooldown, 0.f);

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
	TestEqual(TEXT("Multi-variant MontageRate write allowed"), Multi.MontageRate, 0.5f);

	//空的变位数组等同于无变位
	const FGlyphConfigurationContext None = BuildRunningContext(Glyph, TArray<UC_GlyphBase*>(), EGlyphType::AttackBase, 1, TArray<FGlyphAffix>());
	TestEqual(TEXT("Empty variant array keeps base damage"), None.Damage, 100.f);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
