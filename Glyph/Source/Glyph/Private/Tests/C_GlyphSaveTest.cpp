// D2-4：元进度存档自动化测试（存取往返/版本不符回退/无存档默认）

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Kismet/GameplayStatics.h"
#include "Map/C_GlyphSaveGame.h"

namespace
{
	const FString TestSaveSlot = TEXT("GlyphMetaAutomation");

	void CleanupTestSave()
	{
		if (UGameplayStatics::DoesSaveGameExist(TestSaveSlot, 0))
		{
			UGameplayStatics::DeleteGameInSlot(TestSaveSlot, 0);
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlyphSaveRoundTripTest, "Glyph.Save.RoundTrip", EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FGlyphSaveRoundTripTest::RunTest(const FString& Parameters)
{
	CleanupTestSave();

	UGlyphSaveGame* Save = NewObject<UGlyphSaveGame>();
	if (!TestNotNull(TEXT("save object created"), Save))return false;

	TestTrue(TEXT("add FireScar resonance"), Save->AddResonance(FName(TEXT("FireScar")), 2));
	TestTrue(TEXT("add Dewdrop resonance"), Save->AddResonance(FName(TEXT("Dewdrop")), 1));
	Save->UnlockedInitialPool.Add(FName(TEXT("Gravel")));
	Save->bHintsSeen = true;

	TestTrue(TEXT("save written"), Save->SaveToSlot(TestSaveSlot));

	bool bLoaded = false;
	UGlyphSaveGame* Loaded = UGlyphSaveGame::LoadFromSlot(TestSaveSlot, bLoaded);
	if (!TestTrue(TEXT("save loaded"), bLoaded && IsValid(Loaded)))return false;

	TestEqual(TEXT("save version preserved"), Loaded->SaveVersion, UGlyphSaveGame::CurrentSaveVersion);
	TestEqual(TEXT("FireScar resonance round-trips"), Loaded->GetResonance(FName(TEXT("FireScar"))), 2);
	TestEqual(TEXT("Dewdrop resonance round-trips"), Loaded->GetResonance(FName(TEXT("Dewdrop"))), 1);
	TestEqual(TEXT("total resonance"), Loaded->GetTotalResonance(), 3);
	TestTrue(TEXT("unlocked initial pool preserved"), Loaded->UnlockedInitialPool.Contains(FName(TEXT("Gravel"))));
	TestTrue(TEXT("hints seen preserved"), Loaded->bHintsSeen);

	CleanupTestSave();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlyphSaveVersionMismatchTest, "Glyph.Save.VersionMismatchFallback", EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FGlyphSaveVersionMismatchTest::RunTest(const FString& Parameters)
{
	CleanupTestSave();

	UGlyphSaveGame* Save = NewObject<UGlyphSaveGame>();
	if (!TestNotNull(TEXT("save object created"), Save))return false;

	Save->SaveVersion = UGlyphSaveGame::CurrentSaveVersion + 1;
	Save->Resonance.Add(FName(TEXT("FireScar")), 9);
	Save->bHintsSeen = true;
	TestTrue(TEXT("incompatible save written"), Save->SaveToSlot(TestSaveSlot));

	bool bLoaded = false;
	UGlyphSaveGame* Loaded = UGlyphSaveGame::LoadFromSlot(TestSaveSlot, bLoaded);
	if (!TestNotNull(TEXT("fallback object returned"), Loaded))return false;

	TestFalse(TEXT("version mismatch reported as not loaded"), bLoaded);
	TestEqual(TEXT("fallback uses current version"), Loaded->SaveVersion, UGlyphSaveGame::CurrentSaveVersion);
	TestEqual(TEXT("fallback drops old resonance"), Loaded->GetTotalResonance(), 0);
	TestFalse(TEXT("fallback drops old hints flag"), Loaded->bHintsSeen);

	CleanupTestSave();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlyphSaveMissingSlotTest, "Glyph.Save.MissingSlotDefaults", EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FGlyphSaveMissingSlotTest::RunTest(const FString& Parameters)
{
	CleanupTestSave();

	bool bLoaded = true;
	UGlyphSaveGame* Loaded = UGlyphSaveGame::LoadFromSlot(TestSaveSlot, bLoaded);
	if (!TestNotNull(TEXT("default object returned"), Loaded))return false;

	TestFalse(TEXT("missing slot reported as not loaded"), bLoaded);
	TestEqual(TEXT("default version"), Loaded->SaveVersion, UGlyphSaveGame::CurrentSaveVersion);
	TestEqual(TEXT("default resonance is empty"), Loaded->GetTotalResonance(), 0);
	TestTrue(TEXT("default unlocked pool is empty"), Loaded->UnlockedInitialPool.IsEmpty());

	CleanupTestSave();
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
