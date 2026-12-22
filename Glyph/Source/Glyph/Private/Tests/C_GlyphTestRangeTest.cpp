// 测试关卡：沙盒直放槽位（SetSlotGlyphDirect / ClearSlotDirect）自动化测试

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Glyph/C_GlyphInventoryComponent.h"
#include "Glyph/Glyphs/C_Glyph_BeaconFire.h"
#include "Glyph/Glyphs/C_Glyph_Dewdrop.h"
#include "Glyph/Glyphs/C_Glyph_FireScar.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlyphTestRangeDirectSlotTest, "Glyph.TestRange.DirectSlotPlacement", EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FGlyphTestRangeDirectSlotTest::RunTest(const FString& Parameters)
{
	UC_GlyphInventoryComponent* Inventory = NewObject<UC_GlyphInventoryComponent>(GetTransientPackage(), NAME_None, RF_Transient);
	if (!TestTrue(TEXT("inventory created"), IsValid(Inventory)))return false;

	//1. 直放不占 8 格库容；实例写入槽位并带等级
	UC_GlyphBase* FireScarA = Inventory->SetSlotGlyphDirect(EGlyphType::AttackBase, UC_Glyph_FireScar::StaticClass(), 2);
	if (!TestTrue(TEXT("direct-place FireScar into AttackBase"), IsValid(FireScarA)))return false;
	TestEqual(TEXT("inventory remains empty"), Inventory->GetGlyphCount(), 0);
	TestTrue(TEXT("AttackBase content is the placed glyph"), Inventory->GetSlotContent(EGlyphType::AttackBase) == FireScarA);
	TestEqual(TEXT("placed level = 2"), FireScarA->CurrentLevel, 2);
	TestEqual(TEXT("placed glyph type = AttackBase"), static_cast<int32>(FireScarA->GlyphType), static_cast<int32>(EGlyphType::AttackBase));

	//2. 同一枚刻印可放多格：各自独立实例、独立等级；超上限等级被钳制
	UC_GlyphBase* FireScarB = Inventory->SetSlotGlyphDirect(EGlyphType::SkillBase, UC_Glyph_FireScar::StaticClass(), 99);
	if (!TestTrue(TEXT("direct-place same class into SkillBase"), IsValid(FireScarB)))return false;
	TestTrue(TEXT("separate instances per slot"), FireScarA != FireScarB);
	TestTrue(TEXT("SkillBase content is second instance"), Inventory->GetSlotContent(EGlyphType::SkillBase) == FireScarB);
	TestEqual(TEXT("over-max level clamped to MaxLevel"), FireScarB->CurrentLevel, FMath::Max(1, FireScarB->MaxLevel));
	TestEqual(TEXT("first instance level untouched"), FireScarA->CurrentLevel, 2);
	TestEqual(TEXT("inventory still empty"), Inventory->GetGlyphCount(), 0);

	//3. 覆盖替换：旧实例解除占用，槽位指向新实例
	UC_GlyphBase* Dewdrop = Inventory->SetSlotGlyphDirect(EGlyphType::AttackBase, UC_Glyph_Dewdrop::StaticClass(), 3);
	if (!TestTrue(TEXT("replace AttackBase with Dewdrop"), IsValid(Dewdrop)))return false;
	TestTrue(TEXT("AttackBase now Dewdrop"), Inventory->GetSlotContent(EGlyphType::AttackBase) == Dewdrop);
	TestEqual(TEXT("old instance glyph type cleared"), static_cast<int32>(FireScarA->GlyphType), static_cast<int32>(EGlyphType::None));
	TestEqual(TEXT("replaced instance disconnected from slot"), static_cast<int32>(Dewdrop->GlyphType), static_cast<int32>(EGlyphType::AttackBase));

	//4. 低等级钳制到 1
	UC_GlyphBase* Beacon = Inventory->SetSlotGlyphDirect(EGlyphType::MoveBase, UC_Glyph_BeaconFire::StaticClass(), 0);
	if (TestTrue(TEXT("direct-place with level 0"), IsValid(Beacon)))
	{
		TestEqual(TEXT("level clamped to 1"), Beacon->CurrentLevel, 1);
	}

	//5. 非法槽位 / 空类拒绝（原槽位内容不受影响）
	TestNull(TEXT("None slot rejected"), Inventory->SetSlotGlyphDirect(EGlyphType::None, UC_Glyph_FireScar::StaticClass(), 1));
	TSubclassOf<UC_GlyphBase> NullClass;
	TestNull(TEXT("null class rejected"), Inventory->SetSlotGlyphDirect(EGlyphType::MoveVariant, NullClass, 1));
	TestTrue(TEXT("SkillBase untouched by rejected calls"), Inventory->GetSlotContent(EGlyphType::SkillBase) == FireScarB);

	//6. 清空单格：只清目标格，其余格不受影响
	Inventory->ClearSlotDirect(EGlyphType::AttackBase);
	TestNull(TEXT("AttackBase cleared"), Inventory->GetSlotContent(EGlyphType::AttackBase));
	TestTrue(TEXT("SkillBase untouched by clear"), Inventory->GetSlotContent(EGlyphType::SkillBase) == FireScarB);
	TestTrue(TEXT("MoveBase untouched by clear"), Inventory->GetSlotContent(EGlyphType::MoveBase) == Beacon);

	//7. RemoveAllGlyph 连带清空直放槽
	Inventory->RemoveAllGlyph();
	for (int32 Index = static_cast<int32>(EGlyphType::AttackBase); Index <= static_cast<int32>(EGlyphType::MoveVariant); ++Index)
	{
		TestNull(FString::Printf(TEXT("slot %d cleared by RemoveAllGlyph"), Index),
			Inventory->GetSlotContent(static_cast<EGlyphType>(Index)));
	}
	TestEqual(TEXT("inventory stays empty"), Inventory->GetGlyphCount(), 0);

	//8. 忽略冷却开关（无 owner 时 ClearCooldownEffects 为空操作）
	TestFalse(TEXT("ignore cooldown defaults off"), Inventory->IsIgnoringCooldown());
	Inventory->SetIgnoreCooldown(true);
	TestTrue(TEXT("ignore cooldown on"), Inventory->IsIgnoringCooldown());
	Inventory->SetIgnoreCooldown(false);
	TestFalse(TEXT("ignore cooldown off"), Inventory->IsIgnoringCooldown());

	return true;
}

#endif
