// D2-3：升级/融合自动化测试（资格、继承、源清理、槽位守卫）

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "UObject/Package.h"
#include "Glyph/C_FusedGlyph.h"
#include "Glyph/C_GlyphInventoryComponent.h"

namespace
{
	const TCHAR* const FusionGlyphPaths[] = {
		TEXT("/Game/Game/Glyph/FireScar/BP_C_G_FireScar.BP_C_G_FireScar_C"),
		TEXT("/Game/Game/Glyph/EmberShard/BP_C_G_EmberShard.BP_C_G_EmberShard_C"),
		TEXT("/Game/Game/Glyph/Dewdrop/BP_C_G_Dewdrop.BP_C_G_Dewdrop_C"),
		TEXT("/Game/Game/Glyph/Slab/BP_C_G_Slab.BP_C_G_Slab_C"),
		TEXT("/Game/Game/Glyph/Zephyr/BP_C_G_Zephyr.BP_C_G_Zephyr_C"),
	};

	UClass* LoadFusionGlyphClass(int32 Index)
	{
		return LoadClass<UC_GlyphBase>(nullptr, FusionGlyphPaths[Index]);
	}

	UC_GlyphInventoryComponent* MakeFusionInventory()
	{
		return NewObject<UC_GlyphInventoryComponent>(GetTransientPackage(), NAME_None, RF_Transient);
	}

	FGlyphAffix MakeFusionAffix(EGlyphAffixType Type, float Value)
	{
		FGlyphAffix Affix;
		Affix.AffixType = Type;
		Affix.Value = Value;
		Affix.Tier = 1;
		return Affix;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlyphFusionUpgradeTest, "Glyph.Fusion.UpgradeAndEligibility", EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FGlyphFusionUpgradeTest::RunTest(const FString& Parameters)
{
	UClass* FireScarClass = LoadFusionGlyphClass(0);
	UClass* EmberShardClass = LoadFusionGlyphClass(1);
	if (!TestTrue(TEXT("glyph classes loaded"), IsValid(FireScarClass) && IsValid(EmberShardClass)))return false;

	UC_GlyphInventoryComponent* Inventory = MakeFusionInventory();
	if (!TestTrue(TEXT("inventory created"), IsValid(Inventory)))return false;

	UC_GlyphBase* FireScar = Inventory->AddGlyph(FireScarClass);
	UC_GlyphBase* EmberShard = Inventory->AddGlyph(EmberShardClass);
	if (!TestTrue(TEXT("glyphs added"), IsValid(FireScar) && IsValid(EmberShard)))return false;

	//升级：1 → 2 → 3，满级拒绝
	TestTrue(TEXT("upgrade 1->2"), Inventory->UpgradeGlyph(FireScar));
	TestEqual(TEXT("level after first upgrade"), FireScar->CurrentLevel, 2);
	TestTrue(TEXT("upgrade 2->3"), Inventory->UpgradeGlyph(FireScar));
	TestEqual(TEXT("level after second upgrade"), FireScar->CurrentLevel, 3);
	TestFalse(TEXT("max level not upgradable"), Inventory->CanUpgradeGlyph(FireScar));
	TestFalse(TEXT("upgrade at max rejected"), Inventory->UpgradeGlyph(FireScar));

	//等级不同不能融合
	FString Reason;
	TestFalse(TEXT("different levels rejected"), Inventory->CanFuseGlyphs(FireScar, EmberShard, Reason));
	TestFalse(TEXT("reason provided"), Reason.IsEmpty());

	//同级后可以融合
	TestTrue(TEXT("upgrade EmberShard to 3"), Inventory->UpgradeGlyph(EmberShard));
	TestTrue(TEXT("upgrade EmberShard to 3 again"), Inventory->UpgradeGlyph(EmberShard));
	TestEqual(TEXT("both at level 3"), EmberShard->CurrentLevel, 3);
	TestTrue(TEXT("same-level originals fusable"), Inventory->CanFuseGlyphs(FireScar, EmberShard, Reason));

	//同一枚不能融合
	TestFalse(TEXT("same glyph rejected"), Inventory->CanFuseGlyphs(FireScar, FireScar, Reason));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlyphFusionResultTest, "Glyph.Fusion.ResultAndSources", EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FGlyphFusionResultTest::RunTest(const FString& Parameters)
{
	UClass* FireScarClass = LoadFusionGlyphClass(0);
	UClass* EmberShardClass = LoadFusionGlyphClass(1);
	if (!TestTrue(TEXT("glyph classes loaded"), IsValid(FireScarClass) && IsValid(EmberShardClass)))return false;

	UC_GlyphInventoryComponent* Inventory = MakeFusionInventory();
	UC_GlyphBase* MainGlyph = Inventory->AddGlyph(FireScarClass);
	UC_GlyphBase* SecondaryGlyph = Inventory->AddGlyph(EmberShardClass);
	if (!TestTrue(TEXT("glyphs added"), IsValid(MainGlyph) && IsValid(SecondaryGlyph)))return false;

	Inventory->UpgradeGlyph(MainGlyph);
	Inventory->UpgradeGlyph(SecondaryGlyph);
	MainGlyph->Affixes.Add(MakeFusionAffix(EGlyphAffixType::Damage, 0.1f));
	Inventory->SetGlyphType(MainGlyph, EGlyphType::AttackBase);
	TestTrue(TEXT("main glyph placed"), Inventory->GetSlotContent(EGlyphType::AttackBase) == MainGlyph);

	FString Reason;
	if (!TestTrue(TEXT("fusion allowed"), Inventory->CanFuseGlyphs(MainGlyph, SecondaryGlyph, Reason)))return false;

	UC_GlyphBase* FusedGlyph = Inventory->FuseGlyphs(MainGlyph, SecondaryGlyph);
	if (!TestTrue(TEXT("fused glyph created"), IsValid(FusedGlyph)))return false;

	//库容：两枚源移除，融合对象占 1 格
	TestEqual(TEXT("inventory count after fusion"), Inventory->GetGlyphCount(), 1);
	TestTrue(TEXT("fused glyph in inventory"), Inventory->GetGlyph(0) == FusedGlyph);
	TestNull(TEXT("main slot cleared"), Inventory->GetSlotContent(EGlyphType::AttackBase));

	//继承：等级/词条/主源配置
	TestEqual(TEXT("fused level inherits main"), FusedGlyph->CurrentLevel, 2);
	TestEqual(TEXT("fused affix count inherits main"), FusedGlyph->Affixes.Num(), 1);
	TestEqual(TEXT("fused max level locks to current"), FusedGlyph->MaxLevel, 2);
	TestTrue(TEXT("fused composite ID"), FusedGlyph->GetGlyphID() == FName(TEXT("FireScar+EmberShard")));
	TestTrue(TEXT("fused type unplaced"), FusedGlyph->GlyphType == EGlyphType::None);

	UC_FusedGlyph* Fused = Cast<UC_FusedGlyph>(FusedGlyph);
	TestTrue(TEXT("fused class"), IsValid(Fused));
	TestTrue(TEXT("fused keeps main source"), IsValid(Fused->MainGlyph) && Fused->MainGlyph == MainGlyph);
	TestTrue(TEXT("fused keeps secondary source"), IsValid(Fused->SecondaryGlyph) && Fused->SecondaryGlyph == SecondaryGlyph);

	//融合对象不可再融合/升级
	TestFalse(TEXT("fused not upgradable"), Inventory->CanUpgradeGlyph(FusedGlyph));
	TestFalse(TEXT("upgrade fused rejected"), Inventory->UpgradeGlyph(FusedGlyph));
	TestFalse(TEXT("fused cannot be fused again"), Inventory->CanFuseGlyphs(FusedGlyph, SecondaryGlyph, Reason));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlyphFusionSlotCoexistenceTest, "Glyph.Fusion.SlotCoexistence", EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FGlyphFusionSlotCoexistenceTest::RunTest(const FString& Parameters)
{
	UClass* FireScarClass = LoadFusionGlyphClass(0);
	UClass* EmberShardClass = LoadFusionGlyphClass(1);
	UClass* DewdropClass = LoadFusionGlyphClass(2);
	UClass* SlabClass = LoadFusionGlyphClass(3);
	UClass* ZephyrClass = LoadFusionGlyphClass(4);
	if (!TestTrue(TEXT("glyph classes loaded"),
		IsValid(FireScarClass) && IsValid(EmberShardClass) && IsValid(DewdropClass)
		&& IsValid(SlabClass) && IsValid(ZephyrClass)))
	{
		return false;
	}

	UC_GlyphInventoryComponent* Inventory = MakeFusionInventory();
	UC_GlyphBase* FireScar = Inventory->AddGlyph(FireScarClass);
	UC_GlyphBase* EmberShard = Inventory->AddGlyph(EmberShardClass);
	UC_GlyphBase* Dewdrop = Inventory->AddGlyph(DewdropClass);
	UC_GlyphBase* Slab = Inventory->AddGlyph(SlabClass);
	UC_GlyphBase* Zephyr = Inventory->AddGlyph(ZephyrClass);
	if (!TestTrue(TEXT("glyphs added"),
		IsValid(FireScar) && IsValid(EmberShard) && IsValid(Dewdrop) && IsValid(Slab) && IsValid(Zephyr)))
	{
		return false;
	}

	//融合对象可放本位/变位，也可与同槽另一枚刻印共存
	UC_GlyphBase* Fused1 = Inventory->FuseGlyphs(FireScar, EmberShard);
	UC_GlyphBase* Fused2 = Inventory->FuseGlyphs(Dewdrop, Slab);
	if (!TestTrue(TEXT("two fused glyphs created"), IsValid(Fused1) && IsValid(Fused2)))return false;

	//显示名：两个刻印名字拼接（中文名）；GlyphID 仍是合成 ID
	TestTrue(TEXT("fused display name concatenated"), Fused1->GetDisplayName() == TEXT("火痕+燃屑"));
	TestTrue(TEXT("fused ID unchanged"), Fused1->GetGlyphID() == FName(TEXT("FireScar+EmberShard")));

	//融合放本位 + 普通刻印放变位：允许（不再要求变位位为空）
	Inventory->SetGlyphType(Zephyr, EGlyphType::AttackVariant);
	TestTrue(TEXT("variant placed"), Inventory->GetSlotContent(EGlyphType::AttackVariant) == Zephyr);
	Inventory->SetGlyphType(Fused1, EGlyphType::AttackBase);
	TestTrue(TEXT("fused base accepted beside occupied variant"), Inventory->GetSlotContent(EGlyphType::AttackBase) == Fused1);
	TestTrue(TEXT("variant stays in slot"), Inventory->GetSlotContent(EGlyphType::AttackVariant) == Zephyr);

	//融合放变位 + 融合放本位（同时）：允许
	Inventory->SetGlyphType(Fused2, EGlyphType::AttackVariant);
	TestTrue(TEXT("fused variant replaces normal variant"), Inventory->GetSlotContent(EGlyphType::AttackVariant) == Fused2);
	TestTrue(TEXT("fused base still placed"), Inventory->GetSlotContent(EGlyphType::AttackBase) == Fused1);
	TestTrue(TEXT("displaced glyph becomes unplaced"), Zephyr->GlyphType == EGlyphType::None);

	//普通本位 + 融合变位
	Inventory->SetGlyphType(Fused2, EGlyphType::MoveVariant);
	Inventory->SetGlyphType(Zephyr, EGlyphType::MoveBase);
	TestTrue(TEXT("normal base placed"), Inventory->GetSlotContent(EGlyphType::MoveBase) == Zephyr);
	TestTrue(TEXT("fused variant placed"), Inventory->GetSlotContent(EGlyphType::MoveVariant) == Fused2);
	TestTrue(TEXT("attack slots untouched"), Inventory->GetSlotContent(EGlyphType::AttackBase) == Fused1);

	//卸下：槽位清空，刻印保留在库容并回到未放置
	Inventory->UnequipSlot(EGlyphType::MoveBase);
	TestNull(TEXT("move base unequipped"), Inventory->GetSlotContent(EGlyphType::MoveBase));
	TestTrue(TEXT("glyph still in inventory"), Zephyr->GlyphType == EGlyphType::None);
	TestTrue(TEXT("inventory count unchanged"), Inventory->GetGlyphCount() == 3);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
