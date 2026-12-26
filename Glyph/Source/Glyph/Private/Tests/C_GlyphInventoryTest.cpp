// D2-2：库容/唯一/重复 pending/满库流程自动化测试

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "UObject/Package.h"
#include "Glyph/C_GlyphInventoryComponent.h"
#include "Tests/C_GlyphInventoryTestListener.h"
#include "Tests/C_GlyphTestVariant.h"
#include "Tests/C_GlyphTestFixtures.h"

namespace
{
	UC_GlyphInventoryComponent* MakeTestInventory(UC_GlyphInventoryTestListener*& OutListener)
	{
		UC_GlyphInventoryComponent* Inventory = NewObject<UC_GlyphInventoryComponent>(
			GetTransientPackage(), NAME_None, RF_Transient);
		OutListener = NewObject<UC_GlyphInventoryTestListener>(
			GetTransientPackage(), NAME_None, RF_Transient);

		if (IsValid(Inventory) && IsValid(OutListener))
		{
			Inventory->OnGlyphResonance.AddDynamic(OutListener, &UC_GlyphInventoryTestListener::HandleResonance);
			Inventory->OnGlyphAcquired.AddDynamic(OutListener, &UC_GlyphInventoryTestListener::HandleAcquired);
			Inventory->OnGlyphAcquirePending.AddDynamic(OutListener, &UC_GlyphInventoryTestListener::HandlePending);
		}
		return Inventory;
	}

	UC_GlyphInventoryComponent* MakeTestInventoryNoListener()
	{
		return NewObject<UC_GlyphInventoryComponent>(GetTransientPackage(), NAME_None, RF_Transient);
	}

	FGlyphAffix MakeTestAffix(EGlyphAffixType Type, float Value, int32 Tier = 2)
	{
		FGlyphAffix Affix;
		Affix.AffixType = Type;
		Affix.Value = Value;
		Affix.Tier = Tier;
		return Affix;
	}

	bool LoadAllTestClasses(FAutomationTestBase& Test, TArray<UClass*>& OutClasses)
	{
		for (UClass* GlyphClass : GlyphTestFixtures::AllGlyphClasses())
		{
			if (!Test.TestTrue(FString::Printf(TEXT("resolve glyph class %s"), *GetNameSafe(GlyphClass)), IsValid(GlyphClass)))
			{
				return false;
			}
			OutClasses.Add(GlyphClass);
		}
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlyphInventoryCapacityTest, "Glyph.Inventory.CapacityAndUnique", EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FGlyphInventoryCapacityTest::RunTest(const FString& Parameters)
{
	TArray<UClass*> Classes;
	if (!LoadAllTestClasses(*this, Classes))return false;

	UC_GlyphInventoryTestListener* Listener = nullptr;
	UC_GlyphInventoryComponent* Inventory = MakeTestInventory(Listener);
	if (!TestTrue(TEXT("inventory created"), IsValid(Inventory)))return false;

	const int32 Capacity = UC_GlyphInventoryComponent::MaxGlyphInventorySize;
	for (int32 Index = 0; Index < Capacity && Index < Classes.Num(); ++Index)
	{
		UClass* GlyphClass = Classes[Index];
		TestTrue(FString::Printf(TEXT("add %s"), *GetNameSafe(GlyphClass)),
			IsValid(Inventory->AddGlyph(GlyphClass)));
	}
	TestEqual(TEXT("count after capacity adds"), Inventory->GetGlyphCount(), Capacity);

	TestNull(TEXT("next distinct glyph rejected"), Inventory->AddGlyph(Classes.IsValidIndex(Capacity) ? Classes[Capacity] : UC_GlyphTestVariant::StaticClass()));
	TestNull(TEXT("duplicate GlyphID rejected"), Inventory->AddGlyph(Classes[0]));
	TestEqual(TEXT("count unchanged after rejections"), Inventory->GetGlyphCount(), Capacity);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlyphInventoryDuplicateTest, "Glyph.Inventory.DuplicatePending", EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FGlyphInventoryDuplicateTest::RunTest(const FString& Parameters)
{
	UClass* FireScarClass = UC_Glyph_FireScar::StaticClass();
	UClass* EmberShardClass = UC_Glyph_EmberShard::StaticClass();

	UC_GlyphInventoryTestListener* Listener = nullptr;
	UC_GlyphInventoryComponent* Inventory = MakeTestInventory(Listener);
	if (!TestTrue(TEXT("inventory created"), IsValid(Inventory) && IsValid(Listener)))return false;

	UC_GlyphBase* OldGlyph = Inventory->AddGlyph(FireScarClass);
	if (!TestTrue(TEXT("initial FireScar added"), IsValid(OldGlyph)))return false;
	TestEqual(TEXT("old glyph level"), OldGlyph->CurrentLevel, 1);

	TArray<FGlyphAffix> Affixes;
	Affixes.Add(MakeTestAffix(EGlyphAffixType::Damage, 0.1f));

	const EGlyphAcquireResult RequestResult = Inventory->RequestAcquireGlyph(FireScarClass, 2, Affixes);
	TestTrue(TEXT("duplicate request pending"), RequestResult == EGlyphAcquireResult::PendingDuplicate);
	TestEqual(TEXT("count unchanged while pending"), Inventory->GetGlyphCount(), 1);
	TestTrue(TEXT("pending exists"), Inventory->HasPendingAcquisition());
	TestTrue(TEXT("pending reason duplicate"), Inventory->GetPendingReason() == EGlyphAcquireResult::PendingDuplicate);
	TestEqual(TEXT("pending level"), Inventory->GetPendingGlyph()->CurrentLevel, 2);
	TestEqual(TEXT("pending affix count"), Inventory->GetPendingGlyph()->Affixes.Num(), 1);
	TestEqual(TEXT("pending event count"), Listener->PendingCount, 1);

	//pending 期间阻塞其它库容变更
	TestNull(TEXT("AddGlyph blocked while pending"), Inventory->AddGlyph(EmberShardClass));
	Inventory->RemoveGlyph(OldGlyph);
	TestEqual(TEXT("RemoveGlyph blocked while pending"), Inventory->GetGlyphCount(), 1);
	TestTrue(TEXT("pending request blocked"), Inventory->RequestAcquireGlyph(EmberShardClass, 1, TArray<FGlyphAffix>()) == EGlyphAcquireResult::Failed);

	//保留旧：新刻印转残响，旧刻印不变
	Inventory->ResolvePendingKeepOld();
	TestFalse(TEXT("pending cleared after keep old"), Inventory->HasPendingAcquisition());
	TestEqual(TEXT("count after keep old"), Inventory->GetGlyphCount(), 1);
	TestEqual(TEXT("old glyph level unchanged"), OldGlyph->CurrentLevel, 1);
	TestEqual(TEXT("resonance after keep old"), Listener->ResonanceCount, 1);
	TestTrue(TEXT("resonance ID"), Listener->LastResonanceID == FName(TEXT("FireScar")));
	TestEqual(TEXT("nothing acquired on keep old"), Listener->AcquiredCount, 0);

	//换新：旧刻印转残响并从槽位清出，新刻印以新等级/词条入库
	Inventory->SetGlyphType(OldGlyph, EGlyphType::AttackBase);
	TestTrue(TEXT("old glyph placed"), Inventory->GetSlotContent(EGlyphType::AttackBase) == OldGlyph);

	const EGlyphAcquireResult ReplaceRequest = Inventory->RequestAcquireGlyph(FireScarClass, 2, Affixes);
	TestTrue(TEXT("second request pending"), ReplaceRequest == EGlyphAcquireResult::PendingDuplicate);
	Inventory->ResolvePendingReplaceOld();

	TestFalse(TEXT("pending cleared after replace"), Inventory->HasPendingAcquisition());
	TestEqual(TEXT("count after replace"), Inventory->GetGlyphCount(), 1);
	TestNull(TEXT("old glyph slot cleared"), Inventory->GetSlotContent(EGlyphType::AttackBase));

	UC_GlyphBase* NewGlyph = Inventory->GetGlyph(0);
	TestTrue(TEXT("new glyph in inventory"), IsValid(NewGlyph));
	TestEqual(TEXT("new glyph level"), NewGlyph->CurrentLevel, 2);
	TestEqual(TEXT("new glyph affix count"), NewGlyph->Affixes.Num(), 1);
	TestEqual(TEXT("resonance after replace"), Listener->ResonanceCount, 2);
	TestEqual(TEXT("acquired count after replace"), Listener->AcquiredCount, 1);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlyphInventoryFullTest, "Glyph.Inventory.FullPending", EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FGlyphInventoryFullTest::RunTest(const FString& Parameters)
{
	TArray<UClass*> Classes;
	if (!LoadAllTestClasses(*this, Classes))return false;

	UC_GlyphInventoryTestListener* Listener = nullptr;
	UC_GlyphInventoryComponent* Inventory = MakeTestInventory(Listener);
	if (!TestTrue(TEXT("inventory created"), IsValid(Inventory) && IsValid(Listener)))return false;

	const int32 Capacity = UC_GlyphInventoryComponent::MaxGlyphInventorySize;
	for (int32 Index = 0; Index < Capacity && Index < Classes.Num(); ++Index)
	{
		Inventory->AddGlyph(Classes[Index]);
	}
	TestEqual(TEXT("inventory filled"), Inventory->GetGlyphCount(), Capacity);

	TArray<FGlyphAffix> Affixes;
	Affixes.Add(MakeTestAffix(EGlyphAffixType::EffectTime, 0.12f, 3));

	//满库：取消不产生残响
	const EGlyphAcquireResult FullResult = Inventory->RequestAcquireGlyph(UC_GlyphTestVariant::StaticClass(), 1, Affixes);
	TestTrue(TEXT("full request pending"), FullResult == EGlyphAcquireResult::PendingFull);
	TestEqual(TEXT("count unchanged on full"), Inventory->GetGlyphCount(), Capacity);

	Inventory->CancelPendingAcquisition();
	TestFalse(TEXT("pending cleared after cancel"), Inventory->HasPendingAcquisition());
	TestEqual(TEXT("count after cancel"), Inventory->GetGlyphCount(), Capacity);
	TestEqual(TEXT("cancel produces no resonance"), Listener->ResonanceCount, 0);

	//满库：舍弃一枚（含槽位清理）后入库
	const EGlyphAcquireResult SecondFull = Inventory->RequestAcquireGlyph(UC_GlyphTestVariant::StaticClass(), 1, Affixes);
	TestTrue(TEXT("second full request pending"), SecondFull == EGlyphAcquireResult::PendingFull);

	UC_GlyphBase* DiscardTarget = Inventory->GetGlyph(0);
	if (!TestTrue(TEXT("discard target valid"), IsValid(DiscardTarget)))return false;
	const FName DiscardID = DiscardTarget->GetGlyphID();
	Inventory->SetGlyphType(DiscardTarget, EGlyphType::AttackBase);

	Inventory->ResolvePendingDiscard(DiscardTarget);

	TestFalse(TEXT("pending cleared after discard"), Inventory->HasPendingAcquisition());
	TestEqual(TEXT("count after discard"), Inventory->GetGlyphCount(), Capacity);
	TestNull(TEXT("discarded glyph slot cleared"), Inventory->GetSlotContent(EGlyphType::AttackBase));
	TestEqual(TEXT("resonance after discard"), Listener->ResonanceCount, 1);
	TestTrue(TEXT("resonance ID after discard"), Listener->LastResonanceID == DiscardID);
	TestEqual(TEXT("acquired count after discard"), Listener->AcquiredCount, 1);

	bool bFoundNewGlyph = false;
	for (int32 Index = 0; Index < Inventory->GetGlyphCount(); ++Index)
	{
		const UC_GlyphBase* Glyph = Inventory->GetGlyph(Index);
		if (IsValid(Glyph) && Glyph->GetGlyphID() == FName(TEXT("Base")))
		{
			bFoundNewGlyph = true;
			break;
		}
	}
	TestTrue(TEXT("new glyph added after discard"), bFoundNewGlyph);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlyphSlotEffectTest, "Glyph.Inventory.SlotEffects", EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FGlyphSlotEffectTest::RunTest(const FString& Parameters)
{
	UC_GlyphInventoryComponent* Inventory = MakeTestInventoryNoListener();
	if (!TestTrue(TEXT("inventory created"), IsValid(Inventory)))return false;

	UC_GlyphBase* FireScar = Inventory->AddGlyph(UC_Glyph_FireScar::StaticClass());
	UC_GlyphBase* EmberShard = Inventory->AddGlyph(UC_Glyph_EmberShard::StaticClass());
	UC_GlyphTestVariant* Variant = Cast<UC_GlyphTestVariant>(Inventory->AddGlyph(UC_GlyphTestVariant::StaticClass()));
	if (!TestTrue(TEXT("glyphs created"), IsValid(FireScar) && IsValid(EmberShard) && IsValid(Variant)))return false;

	Inventory->SetGlyphType(FireScar, EGlyphType::AttackBase);
	Inventory->SetGlyphType(EmberShard, EGlyphType::SkillBase);
	TestFalse(TEXT("variant not applied before placed"), Variant->AppliedSlotEffects.Contains(EGlyphType::AttackVariant));

	//放入攻击变位槽 → 变位来源收到 AttackVariant 槽位效果
	Inventory->SetGlyphType(Variant, EGlyphType::AttackVariant);
	TestTrue(TEXT("AttackVariant slot effect applied"), Variant->AppliedSlotEffects.Contains(EGlyphType::AttackVariant));

	//移到技能变位槽 → 旧槽位效果移除、新槽位效果应用
	Inventory->SetGlyphType(Variant, EGlyphType::SkillVariant);
	TestTrue(TEXT("AttackVariant slot effect removed"), Variant->RemovedSlotEffects.Contains(EGlyphType::AttackVariant));
	TestTrue(TEXT("SkillVariant slot effect applied"), Variant->AppliedSlotEffects.Contains(EGlyphType::SkillVariant));

	//卸下 → 槽位效果移除
	Inventory->UnequipSlot(EGlyphType::SkillVariant);
	TestTrue(TEXT("SkillVariant slot effect removed"), Variant->RemovedSlotEffects.Contains(EGlyphType::SkillVariant));

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
