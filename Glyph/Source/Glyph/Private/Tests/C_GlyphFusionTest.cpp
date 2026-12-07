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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlyphFusionSlotGuardTest, "Glyph.Fusion.SlotGuards", EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FGlyphFusionSlotGuardTest::RunTest(const FString& Parameters)
{
	UClass* FireScarClass = LoadFusionGlyphClass(0);
	UClass* EmberShardClass = LoadFusionGlyphClass(1);
	UClass* DewdropClass = LoadFusionGlyphClass(2);
	UClass* SlabClass = LoadFusionGlyphClass(3);
	if (!TestTrue(TEXT("glyph classes loaded"),
		IsValid(FireScarClass) && IsValid(EmberShardClass) && IsValid(DewdropClass) && IsValid(SlabClass)))
	{
		return false;
	}

	UC_GlyphInventoryComponent* Inventory = MakeFusionInventory();
	UC_GlyphBase* MainGlyph = Inventory->AddGlyph(FireScarClass);
	UC_GlyphBase* SecondaryGlyph = Inventory->AddGlyph(EmberShardClass);
	UC_GlyphBase* VariantGlyph = Inventory->AddGlyph(DewdropClass);
	if (!TestTrue(TEXT("glyphs added"),
		IsValid(MainGlyph) && IsValid(SecondaryGlyph) && IsValid(VariantGlyph)))
	{
		return false;
	}

	Inventory->UpgradeGlyph(MainGlyph);
	Inventory->UpgradeGlyph(SecondaryGlyph);
	UC_GlyphBase* FusedGlyph = Inventory->FuseGlyphs(MainGlyph, SecondaryGlyph);
	if (!TestTrue(TEXT("fused glyph created"), IsValid(FusedGlyph)))return false;

	//变位槽已占用时，融合对象不能放本位
	Inventory->SetGlyphType(VariantGlyph, EGlyphType::AttackVariant);
	TestTrue(TEXT("variant glyph placed"), Inventory->GetSlotContent(EGlyphType::AttackVariant) == VariantGlyph);
	Inventory->SetGlyphType(FusedGlyph, EGlyphType::AttackBase);
	TestTrue(TEXT("fused rejected while variant slot occupied"), FusedGlyph->GlyphType == EGlyphType::None);
	TestNull(TEXT("fused base slot not filled"), Inventory->GetSlotContent(EGlyphType::AttackBase));

	//本位为融合时，变位槽不能再放入
	Inventory->RemoveGlyph(VariantGlyph);
	Inventory->SetGlyphType(FusedGlyph, EGlyphType::AttackBase);
	TestTrue(TEXT("fused placed in base"), Inventory->GetSlotContent(EGlyphType::AttackBase) == FusedGlyph);

	UC_GlyphBase* LateVariant = Inventory->AddGlyph(SlabClass);
	TestTrue(TEXT("late variant added"), IsValid(LateVariant));
	Inventory->SetGlyphType(LateVariant, EGlyphType::AttackVariant);
	TestTrue(TEXT("variant rejected beside fused base"), LateVariant->GlyphType == EGlyphType::None);
	TestNull(TEXT("variant slot stays empty"), Inventory->GetSlotContent(EGlyphType::AttackVariant));

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
