// D2-5：预设/瞬切自动化测试（保存/应用、冷却、融合后引用失效）

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "UObject/Package.h"
#include "Glyph/C_FusedGlyph.h"
#include "Glyph/C_GlyphInventoryComponent.h"

namespace
{
	const TCHAR* const PresetGlyphPaths[] = {
		TEXT("/Game/Game/Glyph/FireScar/BP_C_G_FireScar.BP_C_G_FireScar_C"),
		TEXT("/Game/Game/Glyph/EmberShard/BP_C_G_EmberShard.BP_C_G_EmberShard_C"),
		TEXT("/Game/Game/Glyph/Dewdrop/BP_C_G_Dewdrop.BP_C_G_Dewdrop_C"),
	};

	UClass* LoadPresetGlyphClass(int32 Index)
	{
		return LoadClass<UC_GlyphBase>(nullptr, PresetGlyphPaths[Index]);
	}

	UC_GlyphInventoryComponent* MakePresetInventory()
	{
		return NewObject<UC_GlyphInventoryComponent>(GetTransientPackage(), NAME_None, RF_Transient);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlyphPresetSaveApplyTest, "Glyph.Preset.SaveApplyAndCooldown", EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FGlyphPresetSaveApplyTest::RunTest(const FString& Parameters)
{
	UClass* FireScarClass = LoadPresetGlyphClass(0);
	UClass* EmberShardClass = LoadPresetGlyphClass(1);
	UClass* DewdropClass = LoadPresetGlyphClass(2);
	if (!TestTrue(TEXT("glyph classes loaded"),
		IsValid(FireScarClass) && IsValid(EmberShardClass) && IsValid(DewdropClass)))return false;

	UC_GlyphInventoryComponent* Inventory = MakePresetInventory();
	if (!TestTrue(TEXT("inventory created"), IsValid(Inventory)))return false;

	UC_GlyphBase* FireScar = Inventory->AddGlyph(FireScarClass);
	UC_GlyphBase* EmberShard = Inventory->AddGlyph(EmberShardClass);
	UC_GlyphBase* Dewdrop = Inventory->AddGlyph(DewdropClass);
	if (!TestTrue(TEXT("glyphs added"),
		IsValid(FireScar) && IsValid(EmberShard) && IsValid(Dewdrop)))return false;

	Inventory->SetGlyphType(FireScar, EGlyphType::AttackBase);
	Inventory->SetGlyphType(EmberShard, EGlyphType::SkillBase);
	TestTrue(TEXT("initial attack slot"), Inventory->GetSlotContent(EGlyphType::AttackBase) == FireScar);
	TestTrue(TEXT("initial skill slot"), Inventory->GetSlotContent(EGlyphType::SkillBase) == EmberShard);

	//保存
	TestTrue(TEXT("preset saved"), Inventory->SavePreset());
	TestTrue(TEXT("has saved preset"), Inventory->HasSavedPreset());
	TestTrue(TEXT("preset attack slot"), Inventory->GetPresetSlotContent(EGlyphType::AttackBase) == FireScar);
	TestTrue(TEXT("preset skill slot"), Inventory->GetPresetSlotContent(EGlyphType::SkillBase) == EmberShard);
	TestNull(TEXT("preset move slot empty"), Inventory->GetPresetSlotContent(EGlyphType::MoveBase));

	//打乱配置：FireScar 与 EmberShard 交换槽位
	Inventory->SetGlyphType(FireScar, EGlyphType::SkillBase);
	TestTrue(TEXT("swapped attack slot"), Inventory->GetSlotContent(EGlyphType::AttackBase) == EmberShard);
	TestTrue(TEXT("swapped skill slot"), Inventory->GetSlotContent(EGlyphType::SkillBase) == FireScar);

	FString Reason;
	TestTrue(TEXT("preset applies"), Inventory->ApplyPreset(Reason));
	TestTrue(TEXT("apply reason cleared"), Reason.IsEmpty());
	TestTrue(TEXT("attack slot restored"), Inventory->GetSlotContent(EGlyphType::AttackBase) == FireScar);
	TestTrue(TEXT("skill slot restored"), Inventory->GetSlotContent(EGlyphType::SkillBase) == EmberShard);
	TestTrue(TEXT("unplaced glyph remains unplaced"), Dewdrop->GlyphType == EGlyphType::None);
	TestTrue(TEXT("cooldown started"), Inventory->GetPresetCooldownRemaining() > 0.f);

	//冷却中再次应用被拒绝，且配置不变
	const bool bSecondApply = Inventory->ApplyPreset(Reason);
	TestFalse(TEXT("second apply rejected by cooldown"), bSecondApply);
	TestFalse(TEXT("cooldown reason provided"), Reason.IsEmpty());
	TestTrue(TEXT("attack slot unchanged after cooldown reject"), Inventory->GetSlotContent(EGlyphType::AttackBase) == FireScar);
	TestTrue(TEXT("skill slot unchanged after cooldown reject"), Inventory->GetSlotContent(EGlyphType::SkillBase) == EmberShard);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlyphPresetInvalidRefsTest, "Glyph.Preset.FusedSourceRejected", EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FGlyphPresetInvalidRefsTest::RunTest(const FString& Parameters)
{
	UClass* FireScarClass = LoadPresetGlyphClass(0);
	UClass* EmberShardClass = LoadPresetGlyphClass(1);
	UClass* DewdropClass = LoadPresetGlyphClass(2);
	if (!TestTrue(TEXT("glyph classes loaded"),
		IsValid(FireScarClass) && IsValid(EmberShardClass) && IsValid(DewdropClass)))return false;

	UC_GlyphInventoryComponent* Inventory = MakePresetInventory();
	if (!TestTrue(TEXT("inventory created"), IsValid(Inventory)))return false;

	UC_GlyphBase* FireScar = Inventory->AddGlyph(FireScarClass);
	UC_GlyphBase* EmberShard = Inventory->AddGlyph(EmberShardClass);
	UC_GlyphBase* Dewdrop = Inventory->AddGlyph(DewdropClass);
	if (!TestTrue(TEXT("glyphs added"),
		IsValid(FireScar) && IsValid(EmberShard) && IsValid(Dewdrop)))return false;

	Inventory->SetGlyphType(FireScar, EGlyphType::AttackBase);
	Inventory->SetGlyphType(Dewdrop, EGlyphType::MoveBase);
	TestTrue(TEXT("preset saved"), Inventory->SavePreset());

	//融合后 FireScar 仍是有效对象（融合对象持有主源），但已不在库容
	UC_GlyphBase* FusedGlyph = Inventory->FuseGlyphs(FireScar, EmberShard);
	if (!TestTrue(TEXT("fusion succeeded"), IsValid(FusedGlyph)))return false;
	TestTrue(TEXT("fusion cleared attack slot"), Inventory->GetSlotContent(EGlyphType::AttackBase) == nullptr);

	Inventory->SetGlyphType(FusedGlyph, EGlyphType::SkillBase);
	TestTrue(TEXT("fused glyph placed"), Inventory->GetSlotContent(EGlyphType::SkillBase) == FusedGlyph);

	FString Reason;
	TestFalse(TEXT("preset with fused source rejected"), Inventory->ApplyPreset(Reason));
	TestFalse(TEXT("invalid ref reason provided"), Reason.IsEmpty());

	//当前配置保持不变
	TestTrue(TEXT("fused glyph still in skill slot"), Inventory->GetSlotContent(EGlyphType::SkillBase) == FusedGlyph);
	TestTrue(TEXT("Dewdrop still in move slot"), Inventory->GetSlotContent(EGlyphType::MoveBase) == Dewdrop);
	TestTrue(TEXT("attack slot stays empty"), Inventory->GetSlotContent(EGlyphType::AttackBase) == nullptr);

	//瞬切（Q）同样拒绝并保持当前配置（不把当前写回失效预设）
	TestFalse(TEXT("quick switch with fused source rejected"), Inventory->QuickSwitchPreset(Reason));
	TestFalse(TEXT("quick switch invalid reason provided"), Reason.IsEmpty());
	TestTrue(TEXT("fused glyph still in skill slot after quick switch reject"), Inventory->GetSlotContent(EGlyphType::SkillBase) == FusedGlyph);
	TestTrue(TEXT("Dewdrop still in move slot after quick switch reject"), Inventory->GetSlotContent(EGlyphType::MoveBase) == Dewdrop);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlyphPresetQuickSwitchTest, "Glyph.Preset.QuickSwitchSwap", EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FGlyphPresetQuickSwitchTest::RunTest(const FString& Parameters)
{
	UClass* FireScarClass = LoadPresetGlyphClass(0);
	UClass* EmberShardClass = LoadPresetGlyphClass(1);
	if (!TestTrue(TEXT("glyph classes loaded"), IsValid(FireScarClass) && IsValid(EmberShardClass)))return false;

	UC_GlyphInventoryComponent* Inventory = MakePresetInventory();
	if (!TestTrue(TEXT("inventory created"), IsValid(Inventory)))return false;

	UC_GlyphBase* FireScar = Inventory->AddGlyph(FireScarClass);
	UC_GlyphBase* EmberShard = Inventory->AddGlyph(EmberShardClass);
	if (!TestTrue(TEXT("glyphs added"), IsValid(FireScar) && IsValid(EmberShard)))return false;

	Inventory->SetGlyphType(FireScar, EGlyphType::AttackBase);
	Inventory->SetGlyphType(EmberShard, EGlyphType::SkillBase);

	//尚无预设：Q 只把当前搭配保存为预设（不切换、不触发冷却）
	FString Reason;
	TestTrue(TEXT("quick switch without preset succeeds"), Inventory->QuickSwitchPreset(Reason));
	TestTrue(TEXT("preset saved by first Q"), Inventory->HasSavedPreset());
	TestEqual(TEXT("no cooldown for save-only Q"), Inventory->GetPresetCooldownRemaining(), 0.f);
	TestTrue(TEXT("slots unchanged by save-only Q"), Inventory->GetSlotContent(EGlyphType::AttackBase) == FireScar
		&& Inventory->GetSlotContent(EGlyphType::SkillBase) == EmberShard);
	TestTrue(TEXT("preset captured current"), Inventory->GetPresetSlotContent(EGlyphType::AttackBase) == FireScar
		&& Inventory->GetPresetSlotContent(EGlyphType::SkillBase) == EmberShard);

	//把当前搭配改成另一套：两枚刻印交换槽位
	Inventory->SetGlyphType(FireScar, EGlyphType::SkillBase);
	TestTrue(TEXT("current swapped to variant loadout"), Inventory->GetSlotContent(EGlyphType::AttackBase) == EmberShard
		&& Inventory->GetSlotContent(EGlyphType::SkillBase) == FireScar);

	//Q：当前搭配写回预设，应用原预设（当前 ↔ 预设互换）
	Reason.Reset();
	TestTrue(TEXT("quick switch swaps current and preset"), Inventory->QuickSwitchPreset(Reason));
	TestTrue(TEXT("swap reason cleared"), Reason.IsEmpty());
	TestTrue(TEXT("current becomes old preset"), Inventory->GetSlotContent(EGlyphType::AttackBase) == FireScar
		&& Inventory->GetSlotContent(EGlyphType::SkillBase) == EmberShard);
	TestTrue(TEXT("preset becomes outgoing current"), Inventory->GetPresetSlotContent(EGlyphType::AttackBase) == EmberShard
		&& Inventory->GetPresetSlotContent(EGlyphType::SkillBase) == FireScar);
	TestTrue(TEXT("cooldown started after swap"), Inventory->GetPresetCooldownRemaining() > 0.f);

	//冷却中再次 Q 被拒绝，当前与预设都不变
	TestFalse(TEXT("second quick switch rejected by cooldown"), Inventory->QuickSwitchPreset(Reason));
	TestFalse(TEXT("cooldown reason provided"), Reason.IsEmpty());
	TestTrue(TEXT("current unchanged after cooldown reject"), Inventory->GetSlotContent(EGlyphType::AttackBase) == FireScar
		&& Inventory->GetSlotContent(EGlyphType::SkillBase) == EmberShard);
	TestTrue(TEXT("preset unchanged after cooldown reject"), Inventory->GetPresetSlotContent(EGlyphType::AttackBase) == EmberShard
		&& Inventory->GetPresetSlotContent(EGlyphType::SkillBase) == FireScar);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
