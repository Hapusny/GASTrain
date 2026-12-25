// 信息素击杀归因 + 近战判定自动化测试（元素/刻印/放置槽记录、吸收清空、吸血判定）

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "UObject/Package.h"
#include "Glyph/C_GlyphBase.h"
#include "Map/C_PheromoneData.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlyphPheromoneRecordsTest, "Glyph.Pheromone.KillRecords", EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FGlyphPheromoneRecordsTest::RunTest(const FString& Parameters)
{
	const FName BeaconFireID(TEXT("BeaconFire"));
	const FName FireScarID(TEXT("FireScar"));
	const FName EchoID(TEXT("Echo"));

	FPheromoneData Data;
	Data.AddKill(EGlyphAttribute::Fire, BeaconFireID, EGlyphType::AttackVariant, 1.f);
	Data.AddKill(EGlyphAttribute::Fire, BeaconFireID, EGlyphType::AttackVariant, 1.f);
	Data.AddKill(EGlyphAttribute::Fire, FireScarID, EGlyphType::AttackBase, 1.f);
	//同刻印同槽但不同元素（如变位转属性）→ 分开记录，元素都计入
	Data.AddKill(EGlyphAttribute::Water, BeaconFireID, EGlyphType::AttackVariant, 1.f);
	//无归因（GlyphID/Slot 为空）：只累计元素，不产生击杀记录
	Data.AddKill(EGlyphAttribute::Water, FName(), EGlyphType::None, 1.f);

	TestEqual(TEXT("total amount"), Data.TotalAmount, 5.f);
	TestEqual(TEXT("fire amount"), Data.GetAmount(EGlyphAttribute::Fire), 3.f);
	TestEqual(TEXT("water amount"), Data.GetAmount(EGlyphAttribute::Water), 2.f);
	TestEqual(TEXT("record count"), Data.KillRecords.Num(), 3);
	TestEqual(TEXT("BeaconFire AttackVariant kills across elements"), Data.GetKillCount(EGlyphType::AttackVariant, BeaconFireID), 3);
	TestEqual(TEXT("FireScar AttackBase kills"), Data.GetKillCount(EGlyphType::AttackBase, FireScarID), 1);
	TestEqual(TEXT("AttackVariant slot total"), Data.GetSlotKillTotal(EGlyphType::AttackVariant), 3);
	TestEqual(TEXT("SkillBase slot total"), Data.GetSlotKillTotal(EGlyphType::SkillBase), 0);

	//Absorb：快照保留元素与击杀记录，原账户清空
	const FPheromoneData Snapshot = Data.Absorb();
	TestEqual(TEXT("snapshot records"), Snapshot.KillRecords.Num(), 3);
	TestEqual(TEXT("snapshot slot kills"), Snapshot.GetKillCount(EGlyphType::AttackVariant, BeaconFireID), 3);
	TestEqual(TEXT("snapshot total"), Snapshot.TotalAmount, 5.f);
	TestTrue(TEXT("source cleared after absorb"), Data.IsEmpty());
	TestEqual(TEXT("source records cleared after absorb"), Data.KillRecords.Num(), 0);

	//Clear：元素与击杀记录一并清空
	Data.AddKill(EGlyphAttribute::Fire, EchoID, EGlyphType::MoveBase, 1.f);
	Data.Clear();
	TestEqual(TEXT("cleared total"), Data.TotalAmount, 0.f);
	TestEqual(TEXT("cleared records"), Data.KillRecords.Num(), 0);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlyphMeleeExecutionTest, "Glyph.Combat.MeleeDetection", EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FGlyphMeleeExecutionTest::RunTest(const FString& Parameters)
{
	UC_GlyphBase* Glyph = NewObject<UC_GlyphBase>(GetTransientPackage(), NAME_None, RF_Transient);
	if (!TestTrue(TEXT("glyph created"), IsValid(Glyph)))return false;

	TestFalse(TEXT("no tags -> not melee"), Glyph->IsMeleeExecution());

	const FGameplayTag MeleeTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Tags.AI.Melee")), false);
	if (!TestTrue(TEXT("Tags.AI.Melee tag is registered"), MeleeTag.IsValid()))return false;

	Glyph->RunningConfiguration.BaseTags.AddTag(MeleeTag);
	TestTrue(TEXT("Melee tag -> melee execution"), Glyph->IsMeleeExecution());

	Glyph->RunningConfiguration.BaseTags.Reset();
	TestFalse(TEXT("tags cleared -> not melee"), Glyph->IsMeleeExecution());

	TestEqual(TEXT("melee lifesteal ratio"), UC_GlyphBase::MeleeLifestealRatio, 0.15f);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
