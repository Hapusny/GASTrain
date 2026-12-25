// Fill out your copyright notice in the Description page of Project Settings.

#include "CoreMinimal.h"
#include "HAL/IConsoleManager.h"
#include "Algo/Sort.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/UObjectIterator.h"
#include "Glyph/C_FusedGlyph.h"
#include "Glyph/C_GlyphBase.h"
#include "Glyph/C_GlyphInventoryComponent.h"
#include "Ability/C_AttributeSet.h"
#include "Ability/C_Tags.h"
#include "AbilitySystemComponent.h"
#include "Character/C_BaseCharacter.h"
#include "Enemy/C_EnemyBase.h"
#include "Enemy/C_SmallMobCharacter.h"
#include "Enemy/C_SmallMobTypes.h"
#include "Enemy/C_SmallMobProjectile.h"
#include "Map/C_GameMode.h"
#include "Map/C_GameFlow.h"
#include "Map/C_GameState.h"
#include "Player/C_PlayerCharacter.h"
#include "Test/C_TargetDummy.h"
#include "Test/C_TestRangeGameMode.h"
#include "UI/C_UIComponent.h"
#include "GlyphLog.h"

//D0-6：调试控制台命令，仅非 Shipping 构建注册；玩法逻辑不依赖本文件
#if !UE_BUILD_SHIPPING

namespace GlyphDebugCommands
{
	constexpr float MessageDuration = 8.f;

	AC_GameMode* GetGameMode(UWorld* World);

	void Report(const FString& Message, bool bSuccess)
	{
		if (bSuccess)
		{
			UE_LOG(LogGlyph, Log, TEXT("%s"), *Message);
		}
		else
		{
			UE_LOG(LogGlyph, Warning, TEXT("%s"), *Message);
		}

		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, MessageDuration, bSuccess ? FColor::Green : FColor::Yellow, Message);
		}
	}

	UC_GlyphInventoryComponent* GetPlayerInventory(UWorld* World)
	{
		if (!IsValid(World))return nullptr;

		APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(World, 0);
		if (!IsValid(PlayerPawn))return nullptr;

		return PlayerPawn->FindComponentByClass<UC_GlyphInventoryComponent>();
	}

	//D2-3：按 ID/显示名/类名在库容中查找实例
	UC_GlyphBase* FindInventoryGlyph(UC_GlyphInventoryComponent* Inventory, const FString& Query)
	{
		if (!IsValid(Inventory))return nullptr;

		for (int32 Index = 0; Index < Inventory->GetGlyphCount(); ++Index)
		{
			UC_GlyphBase* Glyph = Inventory->GetGlyph(Index);
			if (!IsValid(Glyph))continue;

			const FString GlyphID = Glyph->GetGlyphID().ToString();
			const FString DisplayName = Glyph->GlyphName.ToString();
			const FString ClassName = Glyph->GetClass()->GetName();

			if (GlyphID.Equals(Query, ESearchCase::IgnoreCase)
				|| DisplayName.Equals(Query, ESearchCase::IgnoreCase)
				|| ClassName.Equals(Query, ESearchCase::IgnoreCase)
				|| ClassName.Equals(Query + TEXT("_C"), ESearchCase::IgnoreCase))
			{
				return Glyph;
			}
		}
		return nullptr;
	}

	//可用的刻印类：UC_GlyphBase 子类，排除抽象/废弃/被替换的类
	bool IsGlyphClass(const UClass* Class)
	{
		return IsValid(Class)
			&& Class != UC_GlyphBase::StaticClass()
			&& Class->IsChildOf(UC_GlyphBase::StaticClass())
			&& !Class->HasAnyClassFlags(CLASS_Abstract | CLASS_Deprecated | CLASS_NewerVersionExists);
	}

	//12 枚：叶子类去重——已有已加载的刻印子类时，父类不再算作一枚可收集刻印
	//（C++ 类单独存在时计入；用户建好 BP 子类后只认 BP 子类）
	bool HasLoadedGlyphSubclass(const UClass* Class)
	{
		for (TObjectIterator<UClass> It; It; ++It)
		{
			UClass* Candidate = *It;
			if (Candidate == Class || !Candidate->IsChildOf(Class))continue;
			if (IsGlyphClass(Candidate))return true;
		}
		return false;
	}

	//可收集内容：有稳定 ID 与元素；排除模板刻印（Base）与默认回退刻印（无元素）；只取叶子类
	bool IsCollectibleGlyphClass(UClass* Class)
	{
		if (!IsGlyphClass(Class))return false;
		if (HasLoadedGlyphSubclass(Class))return false;

		const UC_GlyphBase* DefaultObject = Class->GetDefaultObject<UC_GlyphBase>();
		if (!IsValid(DefaultObject))return false;

		const FName GlyphID = DefaultObject->GetGlyphID();
		return !GlyphID.IsNone()
			&& GlyphID != FName(TEXT("Base"))
			&& DefaultObject->GlyphAttribute != EGlyphAttribute::None;
	}

	UClass* FindGlyphClassByName(const FString& Query)
	{
		for (TObjectIterator<UClass> It; It; ++It)
		{
			UClass* Class = *It;
			if (!IsGlyphClass(Class))continue;
			//12 枚：叶子类去重（父类在已有已加载子类时跳过）
			if (HasLoadedGlyphSubclass(Class))continue;

			const UC_GlyphBase* DefaultObject = Class->GetDefaultObject<UC_GlyphBase>();
			if (!IsValid(DefaultObject))continue;

			const FString GlyphID = DefaultObject->GetGlyphID().ToString();
			const FString DisplayName = DefaultObject->GlyphName.ToString();
			const FString ClassName = Class->GetName();

			if (GlyphID.Equals(Query, ESearchCase::IgnoreCase)
				|| DisplayName.Equals(Query, ESearchCase::IgnoreCase)
				|| ClassName.Equals(Query, ESearchCase::IgnoreCase)
				|| ClassName.Equals(Query + TEXT("_C"), ESearchCase::IgnoreCase))
			{
				return Class;
			}
		}
		return nullptr;
	}

	void CollectCollectibleGlyphClasses(TArray<UClass*>& OutClasses)
	{
		OutClasses.Reset();
		for (TObjectIterator<UClass> It; It; ++It)
		{
			UClass* Class = *It;
			if (IsCollectibleGlyphClass(Class))OutClasses.Add(Class);
		}

		//按 GlyphID 排序，保证 GrantAll/校验输出顺序稳定
		Algo::SortBy(OutClasses, [](UClass* Class)
		{
			const UC_GlyphBase* DefaultObject = Class->GetDefaultObject<UC_GlyphBase>();
			return IsValid(DefaultObject) ? DefaultObject->GetGlyphID().ToString() : FString();
		});
	}

	void HandleGrant(const TArray<FString>& Args, UWorld* World)
	{
		UC_GlyphInventoryComponent* Inventory = GetPlayerInventory(World);
		if (!IsValid(Inventory))
		{
			Report(TEXT("Glyph.Grant: player inventory not found"), false);
			return;
		}

		if (Args.Num() < 1)
		{
			Report(TEXT("Usage: Glyph.Grant <GlyphID|GlyphName|ClassName>"), false);
			return;
		}

		UClass* GlyphClass = FindGlyphClassByName(Args[0]);
		if (!IsValid(GlyphClass))
		{
			Report(FString::Printf(TEXT("Glyph.Grant: glyph '%s' not found among loaded glyph classes"), *Args[0]), false);
			return;
		}

		UC_GlyphBase* Glyph = Inventory->AddGlyph(GlyphClass);
		if (IsValid(Glyph))
		{
			Report(FString::Printf(TEXT("Glyph.Grant: added %s (%d/%d)"),
				*Glyph->GetGlyphID().ToString(), Inventory->GetGlyphCount(), UC_GlyphInventoryComponent::MaxGlyphInventorySize), true);
		}
		else
		{
			Report(FString::Printf(TEXT("Glyph.Grant: failed to add '%s' (inventory full or duplicate)"), *Args[0]), false);
		}
	}

	void HandleGrantAll(const TArray<FString>& Args, UWorld* World)
	{
		UC_GlyphInventoryComponent* Inventory = GetPlayerInventory(World);
		if (!IsValid(Inventory))
		{
			Report(TEXT("Glyph.GrantAll: player inventory not found"), false);
			return;
		}

		TArray<UClass*> GlyphClasses;
		CollectCollectibleGlyphClasses(GlyphClasses);

		if (GlyphClasses.Num() == 0)
		{
			Report(TEXT("Glyph.GrantAll: no loaded collectible glyph classes"), false);
			return;
		}

		int32 AddedCount = 0;
		TArray<FString> SkippedIDs;
		for (UClass* GlyphClass : GlyphClasses)
		{
			const UC_GlyphBase* DefaultObject = GlyphClass->GetDefaultObject<UC_GlyphBase>();
			const FString GlyphID = IsValid(DefaultObject) ? DefaultObject->GetGlyphID().ToString() : TEXT("Invalid");

			if (IsValid(Inventory->AddGlyph(GlyphClass)))AddedCount++;
			else SkippedIDs.Add(GlyphID);
		}

		Report(FString::Printf(TEXT("Glyph.GrantAll: added %d/%d (%d/%d), skipped [%s]"),
			AddedCount, GlyphClasses.Num(), Inventory->GetGlyphCount(), UC_GlyphInventoryComponent::MaxGlyphInventorySize,
			*FString::Join(SkippedIDs, TEXT(", "))), AddedCount > 0 || SkippedIDs.Num() < GlyphClasses.Num());
	}

	void HandleReset(const TArray<FString>& Args, UWorld* World)
	{
		UC_GlyphInventoryComponent* Inventory = GetPlayerInventory(World);
		if (!IsValid(Inventory))
		{
			Report(TEXT("Glyph.Reset: player inventory not found"), false);
			return;
		}

		const int32 RemovedCount = Inventory->GetGlyphCount();
		Inventory->RemoveAllGlyph();
		Report(FString::Printf(TEXT("Glyph.Reset: removed %d glyphs"), RemovedCount), true);
	}

	void HandleKillAll(const TArray<FString>& Args, UWorld* World)
	{
		if (!IsValid(World))
		{
			Report(TEXT("Glyph.KillAll: world is invalid"), false);
			return;
		}

		TArray<AC_EnemyBase*> Enemies;
		for (TActorIterator<AC_EnemyBase> It(World); It; ++It)
		{
			if (IsValid(*It))Enemies.Add(*It);
		}

		for (AC_EnemyBase* Enemy : Enemies)
		{
			Enemy->HandleDeath(FGlyphKillSource());
		}

		Report(FString::Printf(TEXT("Glyph.KillAll: killed %d enemies (no pheromone source)"), Enemies.Num()), true);
	}

	void HandleKillPlayer(const TArray<FString>& Args, UWorld* World)
	{
		if (!IsValid(World))
		{
			Report(TEXT("Glyph.KillPlayer: world is invalid"), false);
			return;
		}

		APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(World, 0);
		AC_BaseCharacter* PlayerCharacter = Cast<AC_BaseCharacter>(PlayerPawn);
		if (!IsValid(PlayerCharacter))
		{
			Report(TEXT("Glyph.KillPlayer: player character not found"), false);
			return;
		}

		if (UC_AttributeSet* AttributeSet = Cast<UC_AttributeSet>(PlayerCharacter->GetAttributeSet()))
		{
			AttributeSet->SetHealth(0.f);
		}

		PlayerCharacter->HandleDeath(FGlyphKillSource());
		Report(TEXT("Glyph.KillPlayer: player death triggered (no glyph source)"), true);
	}

	void HandleSeed(const TArray<FString>& Args, UWorld* World)
	{
		if (Args.Num() < 1)
		{
			Report(TEXT("Usage: Glyph.Seed <int>"), false);
			return;
		}

		const int32 Seed = FCString::Atoi(*Args[0]);
		FMath::RandInit(Seed);

		//D2-2：同时重设 GameMode 的随机流（掉落/词条/Boss 抽取）
		AC_GameMode* GameMode = GetGameMode(World);
		if (IsValid(GameMode))GameMode->SetRandomSeed(Seed);

		Report(FString::Printf(TEXT("Glyph.Seed: FMath + GameMode random seeded with %d"), Seed),
			IsValid(GameMode));
	}

	void HandleDrop(const TArray<FString>& Args, UWorld* World)
	{
		AC_GameMode* GameMode = GetGameMode(World);
		if (!IsValid(GameMode))
		{
			Report(TEXT("Glyph.Drop: C_GameMode not found"), false);
			return;
		}

		if (Args.Num() < 1)
		{
			Report(TEXT("Usage: Glyph.Drop <GlyphID|GlyphName|ClassName> [Level]"), false);
			return;
		}

		UClass* GlyphClass = FindGlyphClassByName(Args[0]);
		if (!IsValid(GlyphClass))
		{
			Report(FString::Printf(TEXT("Glyph.Drop: glyph '%s' not found among loaded glyph classes"), *Args[0]), false);
			return;
		}

		int32 Level = 1;
		if (Args.Num() >= 2)Level = FMath::Max(1, FCString::Atoi(*Args[1]));

		GameMode->GrantPlayerGlyphDrop(GlyphClass, Level);

		UC_GlyphInventoryComponent* Inventory = GetPlayerInventory(World);
		if (IsValid(Inventory))
		{
			Report(FString::Printf(TEXT("Glyph.Drop: %s Level=%d -> inventory=%d/%d pending=%s"),
				*Args[0], Level, Inventory->GetGlyphCount(), UC_GlyphInventoryComponent::MaxGlyphInventorySize,
				Inventory->HasPendingAcquisition() ? TEXT("true") : TEXT("false")), true);
		}
	}

	void HandleResolvePending(const TArray<FString>& Args, UWorld* World)
	{
		UC_GlyphInventoryComponent* Inventory = GetPlayerInventory(World);
		if (!IsValid(Inventory))
		{
			Report(TEXT("Glyph.ResolvePending: player inventory not found"), false);
			return;
		}

		if (!Inventory->HasPendingAcquisition())
		{
			Report(TEXT("Glyph.ResolvePending: no pending acquisition"), false);
			return;
		}

		if (Args.Num() < 1)
		{
			Report(TEXT("Usage: Glyph.ResolvePending <KeepOld|Replace|DiscardFirst|Cancel>"), false);
			return;
		}

		const FString Choice = Args[0].ToLower();
		if (Choice == TEXT("keepold"))
		{
			Inventory->ResolvePendingKeepOld();
		}
		else if (Choice == TEXT("replace"))
		{
			Inventory->ResolvePendingReplaceOld();
		}
		else if (Choice == TEXT("discardfirst"))
		{
			Inventory->ResolvePendingDiscard(Inventory->GetGlyph(0));
		}
		else if (Choice == TEXT("cancel"))
		{
			Inventory->CancelPendingAcquisition();
		}
		else
		{
			Report(FString::Printf(TEXT("Glyph.ResolvePending: unknown choice '%s'"), *Args[0]), false);
			return;
		}

		Report(FString::Printf(TEXT("Glyph.ResolvePending %s: pending=%s inventory=%d/%d"),
			*Args[0], Inventory->HasPendingAcquisition() ? TEXT("true") : TEXT("false"),
			Inventory->GetGlyphCount(), UC_GlyphInventoryComponent::MaxGlyphInventorySize), true);
	}

	void HandleEpiphany(const TArray<FString>& Args, UWorld* World)
	{
		AC_GameMode* GameMode = GetGameMode(World);
		if (!IsValid(GameMode))
		{
			Report(TEXT("Glyph.Epiphany: C_GameMode not found"), false);
			return;
		}

		if (Args.Num() < 1)
		{
			Report(TEXT("Usage: Glyph.Epiphany <Trigger|LayerEnd|MidWave|Skip>"), false);
			return;
		}

		const FString Choice = Args[0].ToLower();
		if (Choice == TEXT("skip") || Choice == TEXT("complete"))
		{
			if (!GameMode->IsEpiphanyActive())
			{
				Report(TEXT("Glyph.Epiphany: no active epiphany to complete"), false);
				return;
			}
			GameMode->CompleteEpiphany();
			Report(TEXT("Glyph.Epiphany: completed"), true);
		}
		else if (Choice == TEXT("trigger") || Choice == TEXT("layerend"))
		{
			GameMode->TriggerEpiphany(true);
			Report(TEXT("Glyph.Epiphany: triggered layer-end epiphany"), true);
		}
		else if (Choice == TEXT("midwave"))
		{
			GameMode->TriggerEpiphany(false);
			Report(TEXT("Glyph.Epiphany: triggered mid-wave epiphany"), true);
		}
		else
		{
			Report(FString::Printf(TEXT("Glyph.Epiphany: unknown choice '%s'"), *Args[0]), false);
		}
	}

	void HandleUpgrade(const TArray<FString>& Args, UWorld* World)
	{
		UC_GlyphInventoryComponent* Inventory = GetPlayerInventory(World);
		if (!IsValid(Inventory))
		{
			Report(TEXT("Glyph.Upgrade: player inventory not found"), false);
			return;
		}

		if (Args.Num() < 1)
		{
			Report(TEXT("Usage: Glyph.Upgrade <GlyphID|GlyphName|ClassName>"), false);
			return;
		}

		UC_GlyphBase* Glyph = FindInventoryGlyph(Inventory, Args[0]);
		if (!IsValid(Glyph))
		{
			Report(FString::Printf(TEXT("Glyph.Upgrade: glyph '%s' not in inventory"), *Args[0]), false);
			return;
		}

		if (Inventory->UpgradeGlyph(Glyph))
		{
			Report(FString::Printf(TEXT("Glyph.Upgrade: %s -> Lv%d"),
				*Glyph->GetGlyphID().ToString(), Glyph->CurrentLevel), true);
		}
		else
		{
			Report(FString::Printf(TEXT("Glyph.Upgrade: %s is fused or already at max level"),
				*Glyph->GetGlyphID().ToString()), false);
		}
	}

	void HandleFuse(const TArray<FString>& Args, UWorld* World)
	{
		UC_GlyphInventoryComponent* Inventory = GetPlayerInventory(World);
		if (!IsValid(Inventory))
		{
			Report(TEXT("Glyph.Fuse: player inventory not found"), false);
			return;
		}

		if (Args.Num() < 2)
		{
			Report(TEXT("Usage: Glyph.Fuse <MainGlyph> <SecondaryGlyph>"), false);
			return;
		}

		UC_GlyphBase* MainGlyph = FindInventoryGlyph(Inventory, Args[0]);
		UC_GlyphBase* SecondaryGlyph = FindInventoryGlyph(Inventory, Args[1]);
		if (!IsValid(MainGlyph) || !IsValid(SecondaryGlyph))
		{
			Report(TEXT("Glyph.Fuse: both glyphs must be in the inventory"), false);
			return;
		}

		FString Reason;
		if (!Inventory->CanFuseGlyphs(MainGlyph, SecondaryGlyph, Reason))
		{
			Report(FString::Printf(TEXT("Glyph.Fuse rejected: %s"), *Reason), false);
			return;
		}

		UC_GlyphBase* Fused = Inventory->FuseGlyphs(MainGlyph, SecondaryGlyph);
		if (IsValid(Fused))
		{
			Report(FString::Printf(TEXT("Glyph.Fuse: %s (Lv%d, inventory=%d/%d)"),
				*Fused->GetGlyphID().ToString(), Fused->CurrentLevel,
				Inventory->GetGlyphCount(), UC_GlyphInventoryComponent::MaxGlyphInventorySize), true);
		}
		else
		{
			Report(TEXT("Glyph.Fuse: fusion failed"), false);
		}
	}

	AC_GameMode* GetGameMode(UWorld* World)
	{
		if (!IsValid(World))return nullptr;
		return Cast<AC_GameMode>(World->GetAuthGameMode());
	}

	bool ParseGamePhase(const FString& Query, EGamePhase& OutPhase)
	{
		const UEnum* PhaseEnum = StaticEnum<EGamePhase>();
		if (!IsValid(PhaseEnum) || Query.IsEmpty())return false;

		for (int32 Index = 0; Index < PhaseEnum->NumEnums(); ++Index)
		{
			const FString EnumName = PhaseEnum->GetNameStringByIndex(Index);

			FString ShortName = EnumName;
			int32 SeparatorIndex = INDEX_NONE;
			if (EnumName.FindLastChar(TEXT(':'), SeparatorIndex))
			{
				ShortName = EnumName.Mid(SeparatorIndex + 1);
			}

			if (Query.Equals(ShortName, ESearchCase::IgnoreCase) || Query.Equals(EnumName, ESearchCase::IgnoreCase))
			{
				OutPhase = static_cast<EGamePhase>(PhaseEnum->GetValueByIndex(Index));
				return true;
			}
		}
		return false;
	}

	bool ParseGlyphAttribute(const FString& Query, EGlyphAttribute& OutAttribute)
	{
		const UEnum* AttributeEnum = StaticEnum<EGlyphAttribute>();
		if (!IsValid(AttributeEnum) || Query.IsEmpty())return false;

		for (int32 Index = 0; Index < AttributeEnum->NumEnums(); ++Index)
		{
			const FString EnumName = AttributeEnum->GetNameStringByIndex(Index);

			FString ShortName = EnumName;
			int32 SeparatorIndex = INDEX_NONE;
			if (EnumName.FindLastChar(TEXT(':'), SeparatorIndex))
			{
				ShortName = EnumName.Mid(SeparatorIndex + 1);
			}

			if (Query.Equals(ShortName, ESearchCase::IgnoreCase) || Query.Equals(EnumName, ESearchCase::IgnoreCase))
			{
				OutAttribute = static_cast<EGlyphAttribute>(AttributeEnum->GetValueByIndex(Index));
				return true;
			}
		}
		return false;
	}

	//D2-5：解析放置位名称（AttackBase/AttackVariant/...）
	bool ParseGlyphSlotType(const FString& Query, EGlyphType& OutType)
	{
		const UEnum* SlotEnum = StaticEnum<EGlyphType>();
		if (!IsValid(SlotEnum) || Query.IsEmpty())return false;

		for (int32 Index = 0; Index < SlotEnum->NumEnums(); ++Index)
		{
			const FString EnumName = SlotEnum->GetNameStringByIndex(Index);

			FString ShortName = EnumName;
			int32 SeparatorIndex = INDEX_NONE;
			if (EnumName.FindLastChar(TEXT(':'), SeparatorIndex))
			{
				ShortName = EnumName.Mid(SeparatorIndex + 1);
			}

			if (Query.Equals(ShortName, ESearchCase::IgnoreCase) || Query.Equals(EnumName, ESearchCase::IgnoreCase))
			{
				OutType = static_cast<EGlyphType>(SlotEnum->GetValueByIndex(Index));
				return true;
			}
		}
		return false;
	}

	FString GetGlyphSlotName(EGlyphType Type)
	{
		const UEnum* SlotEnum = StaticEnum<EGlyphType>();
		const FString FullName = IsValid(SlotEnum)
			? SlotEnum->GetNameStringByValue(static_cast<int64>(Type))
			: FString(TEXT("Unknown"));

		int32 SeparatorIndex = INDEX_NONE;
		return FullName.FindLastChar(TEXT(':'), SeparatorIndex) ? FullName.Mid(SeparatorIndex + 1) : FullName;
	}

	bool ParseBossSize(const FString& Query, EBossSize& OutSize)
	{
		const UEnum* SizeEnum = StaticEnum<EBossSize>();
		if (!IsValid(SizeEnum) || Query.IsEmpty())return false;

		for (int32 Index = 0; Index < SizeEnum->NumEnums(); ++Index)
		{
			const FString EnumName = SizeEnum->GetNameStringByIndex(Index);

			FString ShortName = EnumName;
			int32 SeparatorIndex = INDEX_NONE;
			if (EnumName.FindLastChar(TEXT(':'), SeparatorIndex))
			{
				ShortName = EnumName.Mid(SeparatorIndex + 1);
			}

			if (Query.Equals(ShortName, ESearchCase::IgnoreCase) || Query.Equals(EnumName, ESearchCase::IgnoreCase))
			{
				OutSize = static_cast<EBossSize>(SizeEnum->GetValueByIndex(Index));
				return true;
			}
		}
		return false;
	}

	void HandleBossSize(const TArray<FString>& Args, UWorld* World)
	{
		AC_GameMode* GameMode = GetGameMode(World);
		if (!IsValid(GameMode))
		{
			Report(TEXT("Glyph.BossSize: C_GameMode not found"), false);
			return;
		}

		if (Args.Num() < 1)
		{
			Report(TEXT("Usage: Glyph.BossSize <Small|Medium|Large|Giant|None>"), false);
			return;
		}

		if (Args[0].Equals(TEXT("None"), ESearchCase::IgnoreCase))
		{
			GameMode->ClearForcedBossSize();
			Report(TEXT("Glyph.BossSize: forced size cleared; using layer weights"), true);
			return;
		}

		EBossSize Size = EBossSize::Small;
		if (!ParseBossSize(Args[0], Size))
		{
			Report(FString::Printf(TEXT("Glyph.BossSize: unknown size '%s'"), *Args[0]), false);
			return;
		}

		GameMode->SetForcedBossSize(Size);
		Report(FString::Printf(TEXT("Glyph.BossSize: forced %s for subsequent bosses"), *Args[0]), true);
	}

	//D3：异象调试；用于编辑器配置第 5 层前的即时验证
	void HandleAnomaly(const TArray<FString>& Args, UWorld* World)
	{
		AC_GameMode* GameMode = GetGameMode(World);
		if (!IsValid(GameMode))
		{
			Report(TEXT("Glyph.Anomaly: C_GameMode not found"), false);
			return;
		}

		if (Args.Num() < 1)
		{
			Report(TEXT("Usage: Glyph.Anomaly <Dusk|None>"), false);
			return;
		}

		const FName AnomalyType(*Args[0]);
		GameMode->ApplyAnomalyForDebug(AnomalyType);
		Report(FString::Printf(TEXT("Glyph.Anomaly: applied '%s'"), *Args[0]), true);
	}

	//12 枚（P1）：调试——直接激活玩家指定槽 Ability（无输入设备时做无头冒烟）
	void HandleCast(const TArray<FString>& Args, UWorld* World)
	{
		if (!IsValid(World))
		{
			Report(TEXT("Glyph.Cast: world is invalid"), false);
			return;
		}

		AC_PlayerCharacter* PlayerCharacter = Cast<AC_PlayerCharacter>(UGameplayStatics::GetPlayerPawn(World, 0));
		if (!IsValid(PlayerCharacter))
		{
			Report(TEXT("Glyph.Cast: player character not found"), false);
			return;
		}

		UAbilitySystemComponent* ASC = PlayerCharacter->GetAbilitySystemComponent();
		if (!IsValid(ASC))
		{
			Report(TEXT("Glyph.Cast: ASC not found"), false);
			return;
		}

		const FString SlotName = Args.Num() > 0 ? Args[0] : FString();
		FGameplayTag AbilityTag;
		if (SlotName.Equals(TEXT("Attack"), ESearchCase::IgnoreCase)) AbilityTag = CTags::Abilities::Attack;
		else if (SlotName.Equals(TEXT("Skill"), ESearchCase::IgnoreCase)) AbilityTag = CTags::Abilities::Skill;
		else if (SlotName.Equals(TEXT("Move"), ESearchCase::IgnoreCase)) AbilityTag = CTags::Abilities::Move;
		else
		{
			Report(TEXT("Usage: Glyph.Cast <Attack|Skill|Move>"), false);
			return;
		}

		//测试关卡无 CD 兜底：旧 BP 刻印类仍可能施加冷却 GE —— 激活前清掉现有冷却
		if (UC_GlyphInventoryComponent* GIC = PlayerCharacter->GlyphInventoryComponent)
		{
			if (GIC->IsIgnoringCooldown())GIC->ClearCooldownEffects();
		}

		const bool bActivated = ASC->TryActivateAbilitiesByTag(AbilityTag.GetSingleTagContainer());
		Report(FString::Printf(TEXT("Glyph.Cast: %s -> %s"), *SlotName, bActivated ? TEXT("activated") : TEXT("failed")), bActivated);
	}

	//敌人开发：小怪行为冒烟；直接生成对应的 C++ 小怪子类（几何体外观，无需 BP）
	void HandleSpawnSmallMob(const TArray<FString>& Args, UWorld* World)
	{
		if (!IsValid(World))
		{
			Report(TEXT("Glyph.SpawnSmallMob: world is invalid"), false);
			return;
		}

		ESmallMobAttackMode Mode = ESmallMobAttackMode::Melee;
		UClass* MobClass = AC_SmallMobMelee::StaticClass();
		if (Args.Num() >= 1 && Args[0].Equals(TEXT("Ranged"), ESearchCase::IgnoreCase))
		{
			Mode = ESmallMobAttackMode::Ranged;
			MobClass = AC_SmallMobRanged::StaticClass();
		}
		else if (Args.Num() >= 1 && Args[0].Equals(TEXT("Charger"), ESearchCase::IgnoreCase))
		{
			Mode = ESmallMobAttackMode::Charger;
			MobClass = AC_SmallMobCharger::StaticClass();
		}
		else if (Args.Num() >= 1 && Args[0].Equals(TEXT("Bomber"), ESearchCase::IgnoreCase))
		{
			Mode = ESmallMobAttackMode::Bomber;
			MobClass = AC_SmallMobBomber::StaticClass();
		}
		else if (Args.Num() >= 1 && !Args[0].Equals(TEXT("Melee"), ESearchCase::IgnoreCase))
		{
			Report(TEXT("Usage: Glyph.SpawnSmallMob <Melee|Ranged|Charger|Bomber>"), false);
			return;
		}

		const APawn* Player = UGameplayStatics::GetPlayerPawn(World, 0);
		const FVector Origin = IsValid(Player)
			? Player->GetActorLocation() + FVector(800.f, 0.f, 100.f)
			: FVector(800.f, 0.f, 100.f);

		FActorSpawnParameters SpawnParameters;
		SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

		//Deferred：先写模式/伤害再 BeginPlay，日志与首次 Tick 即使用调试参数
		AC_SmallMobCharacter* Mob = World->SpawnActorDeferred<AC_SmallMobCharacter>(
			MobClass, FTransform(FRotator::ZeroRotator, Origin),
			nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (!IsValid(Mob))
		{
			Report(TEXT("Glyph.SpawnSmallMob: spawn failed"), false);
			return;
		}

		Mob->AttackMode = Mode;
		Mob->AttackDamage = 5.f;
		Mob->ProjectileClass = AC_SmallMobProjectile::StaticClass();
		Mob->FinishSpawning(FTransform(FRotator::ZeroRotator, Origin));

		Report(FString::Printf(TEXT("Glyph.SpawnSmallMob: spawned %s at %s"),
			*StaticEnum<ESmallMobAttackMode>()->GetNameStringByValue(static_cast<int64>(Mode)), *Origin.ToCompactString()), true);
	}

	void HandlePheromone(const TArray<FString>& Args, UWorld* World)
	{
		if (!IsValid(World))
		{
			Report(TEXT("Glyph.Pheromone: world is invalid"), false);
			return;
		}

		if (Args.Num() < 2)
		{
			Report(TEXT("Usage: Glyph.Pheromone <Fire|Water|Wind|Soil> <Amount>"), false);
			return;
		}

		EGlyphAttribute Attribute = EGlyphAttribute::None;
		if (!ParseGlyphAttribute(Args[0], Attribute) || Attribute == EGlyphAttribute::None)
		{
			Report(FString::Printf(TEXT("Glyph.Pheromone: invalid attribute '%s'"), *Args[0]), false);
			return;
		}

		const float Amount = FCString::Atof(*Args[1]);
		if (Amount <= 0.f)
		{
			Report(FString::Printf(TEXT("Glyph.Pheromone: amount must be positive (got '%s')"), *Args[1]), false);
			return;
		}

		AC_GameState* GameState = Cast<AC_GameState>(World->GetGameState());
		if (!IsValid(GameState))
		{
			Report(TEXT("Glyph.Pheromone: C_GameState not found"), false);
			return;
		}

		GameState->AddPheromone(Attribute, Amount);
		Report(FString::Printf(TEXT("Glyph.Pheromone: added %s %.2f, total %.2f"),
			*Args[0], Amount, GameState->GetPheromoneTotal()), true);
	}

	//击杀归因调试入口：写入一条击杀记录（元素 / 刻印 / 放置槽：槽位+位格），用于无头验证 Boss 抗性与各槽权重
	void HandlePheromoneKill(const TArray<FString>& Args, UWorld* World)
	{
		if (!IsValid(World))
		{
			Report(TEXT("Glyph.PheromoneKill: world is invalid"), false);
			return;
		}

		if (Args.Num() < 3)
		{
			Report(TEXT("Usage: Glyph.PheromoneKill <Fire|Water|Wind|Soil> <GlyphID> <AttackBase|AttackVariant|SkillBase|SkillVariant|MoveBase|MoveVariant> [KillCount]"), false);
			return;
		}

		EGlyphAttribute Attribute = EGlyphAttribute::None;
		if (!ParseGlyphAttribute(Args[0], Attribute) || Attribute == EGlyphAttribute::None)
		{
			Report(FString::Printf(TEXT("Glyph.PheromoneKill: invalid attribute '%s'"), *Args[0]), false);
			return;
		}

		EGlyphType SlotType = EGlyphType::None;
		if (!ParseGlyphSlotType(Args[2], SlotType) || SlotType == EGlyphType::None)
		{
			Report(FString::Printf(TEXT("Glyph.PheromoneKill: invalid slot '%s'"), *Args[2]), false);
			return;
		}

		const int32 KillCount = Args.Num() > 3 ? FCString::Atoi(*Args[3]) : 1;
		if (KillCount <= 0)
		{
			Report(FString::Printf(TEXT("Glyph.PheromoneKill: kill count must be positive (got '%s')"), Args.Num() > 3 ? *Args[3] : TEXT("1")), false);
			return;
		}

		AC_GameState* GameState = Cast<AC_GameState>(World->GetGameState());
		if (!IsValid(GameState))
		{
			Report(TEXT("Glyph.PheromoneKill: C_GameState not found"), false);
			return;
		}

		//调试入口按每次击杀权重 1 计入为 KillCount 次击杀
		GameState->AddPheromoneKill(Attribute, FName(*Args[1]), SlotType, 1.f, KillCount);
		Report(FString::Printf(TEXT("Glyph.PheromoneKill: %s %s @%s x%d (total %.2f)"),
			*Args[0], *Args[1], *GetGlyphSlotName(SlotType), KillCount, GameState->GetPheromoneTotal()), true);
	}

	void HandlePhase(const TArray<FString>& Args, UWorld* World)
	{
		AC_GameMode* GameMode = GetGameMode(World);
		if (!IsValid(GameMode))
		{
			Report(TEXT("Glyph.Phase: C_GameMode not found"), false);
			return;
		}

		if (Args.Num() < 1)
		{
			Report(TEXT("Usage: Glyph.Phase <None|LayerStart|MobWave|BossTransition|BossWave|Epiphany|Fall|PlayerDeath|Victory|StartScreen|Equip>"), false);
			return;
		}

		EGamePhase Phase = EGamePhase::None;
		if (!ParseGamePhase(Args[0], Phase))
		{
			Report(FString::Printf(TEXT("Glyph.Phase: unknown phase '%s'"), *Args[0]), false);
			return;
		}

		GameMode->ForcePhase(Phase);
		Report(FString::Printf(TEXT("Glyph.Phase: forced %s"), *Args[0]), true);
	}

	void HandleSkip(const TArray<FString>& Args, UWorld* World)
	{
		AC_GameMode* GameMode = GetGameMode(World);
		if (!IsValid(GameMode))
		{
			Report(TEXT("Glyph.Skip: C_GameMode not found"), false);
			return;
		}

		if (GameMode->SkipTransition())
		{
			Report(TEXT("Glyph.Skip: boss transition skipped"), true);
		}
		else
		{
			Report(TEXT("Glyph.Skip: no skippable transition (only BossTransition can be skipped)"), false);
		}
	}

	//流程控制：开始界面 → 进入循环（等价开始界面「进入循环」按钮）
	void HandleEnterLoop(const TArray<FString>& Args, UWorld* World)
	{
		AC_GameMode* GameMode = GetGameMode(World);
		if (!IsValid(GameMode))
		{
			Report(TEXT("Glyph.EnterLoop: C_GameMode not found"), false);
			return;
		}

		const bool bEntered = GameMode->EnterLoop();
		const UEnum* PhaseEnum = StaticEnum<EGamePhase>();
		const FString PhaseName = IsValid(PhaseEnum)
			? PhaseEnum->GetNameStringByValue(static_cast<int64>(GameMode->GetCurrentPhase()))
			: TEXT("Unknown");
		Report(FString::Printf(TEXT("Glyph.EnterLoop: %s (Phase=%s)"),
			bEntered ? TEXT("entered loop") : TEXT("rejected"), *PhaseName), bEntered);
	}

	//流程控制：结算界面 → 回到开始界面（等价结算按钮，重载当前关卡）
	void HandleReturnToStart(const TArray<FString>& Args, UWorld* World)
	{
		AC_GameMode* GameMode = GetGameMode(World);
		if (!IsValid(GameMode))
		{
			Report(TEXT("Glyph.ReturnToStart: C_GameMode not found"), false);
			return;
		}

		const bool bRequested = GameMode->ReturnToStartScreen();
		Report(FString::Printf(TEXT("Glyph.ReturnToStart: %s"),
			bRequested ? TEXT("reloading to StartScreen") : TEXT("rejected (only PlayerDeath/Victory)")), bRequested);
	}

	//流程控制：结算界面 → 再来一局（等价结算按钮，重载并带 StartLoop=1）
	void HandleRestart(const TArray<FString>& Args, UWorld* World)
	{
		AC_GameMode* GameMode = GetGameMode(World);
		if (!IsValid(GameMode))
		{
			Report(TEXT("Glyph.Restart: C_GameMode not found"), false);
			return;
		}

		const EGamePhase Phase = GameMode->GetCurrentPhase();
		if (Phase != EGamePhase::PlayerDeath && Phase != EGamePhase::Victory)
		{
			Report(FString::Printf(TEXT("Glyph.Restart: rejected (Phase=%d; only PlayerDeath/Victory)"), static_cast<int32>(Phase)), false);
			return;
		}

		GameMode->RequestRestart();
		Report(TEXT("Glyph.Restart: reloading with StartLoop=1"), true);
	}

	//流程控制：清空元存档（等价残响图鉴里的「清理存档」按钮）
	void HandleClearSave(const TArray<FString>& Args, UWorld* World)
	{
		AC_GameMode* GameMode = GetGameMode(World);
		if (!IsValid(GameMode))
		{
			Report(TEXT("Glyph.ClearSave: C_GameMode not found"), false);
			return;
		}

		GameMode->ClearMetaProgress();
		const int32 UnlockedCount = GameMode->GetInitialPoolOptions().FilterByPredicate(
			[](const FGlyphInitialPoolOption& Option) { return Option.bUnlocked; }).Num();
		Report(FString::Printf(TEXT("Glyph.ClearSave: cleared (total resonance=%d, initial pool unlocked=%d)"),
			GameMode->GetTotalResonance(), UnlockedCount), true);
	}

	//关卡配置：打印当前生效的 5 层配置与推算 HP（C++ 平衡表接管后用于验证）
	void HandleLayerConfig(const TArray<FString>& Args, UWorld* World)
	{
		AC_GameMode* GameMode = GetGameMode(World);
		if (!IsValid(GameMode))
		{
			Report(TEXT("Glyph.LayerConfig: C_GameMode not found"), false);
			return;
		}

		const TArray<FLayerConfig>& Configs = GameMode->GetLayerConfigs();
		auto SizeHealthMult = [](EBossSize Size)
		{
			switch (Size)
			{
			case EBossSize::Medium: return 1.6f;
			case EBossSize::Large:  return 2.8f;
			case EBossSize::Giant:  return 4.5f;
			default:                return 1.f;
			}
		};
		constexpr float BaseHealth = 100.f;

		UE_LOG(LogGlyph, Log, TEXT("Glyph.LayerConfig: %d active layers (base HP %.0f)"), Configs.Num(), BaseHealth);
		for (int32 Index = 0; Index < Configs.Num(); ++Index)
		{
			const FLayerConfig& Config = Configs[Index];

			FString Mix;
			for (const TPair<TSubclassOf<AC_EnemyBase>, float>& Pair : Config.MobWeight)
			{
				const FString Name = IsValid(Pair.Key.Get()) ? Pair.Key->GetName() : TEXT("Invalid");
				const FString Entry = FString::Printf(TEXT("%s:%.0f"), *Name, Pair.Value);
				Mix += Mix.IsEmpty() ? Entry : TEXT(", ") + Entry;
			}

			const float MobHP = BaseHealth * Config.MobHealthScale;
			const float TotalMobHP = MobHP * FMath::Max(0, Config.MobCount);
			const FBossSizeWeights& Weights = Config.BossSizeWeights;
			const float WeightSum = FMath::Max(0.f, Weights.Small) + FMath::Max(0.f, Weights.Medium)
				+ FMath::Max(0.f, Weights.Large) + FMath::Max(0.f, Weights.Giant);
			const float WeightedMult = WeightSum > 0.f
				? (Weights.Small * 1.f + Weights.Medium * SizeHealthMult(EBossSize::Medium)
					+ Weights.Large * SizeHealthMult(EBossSize::Large) + Weights.Giant * SizeHealthMult(EBossSize::Giant)) / WeightSum
				: 1.f;
			const float BossHPBase = BaseHealth * Config.BossHealthScale;

			UE_LOG(LogGlyph, Log, TEXT("  Layer %d: Mobs=%d [%s] MobHP=%.0f TotalMobHP=%.0f | BossScale=%.2f BossHP(S/M/L/G)=%.0f/%.0f/%.0f/%.0f Expected=%.0f | Sizes=%.2f/%.2f/%.2f/%.2f Variant=%s Anomaly=%s LightOverride=%s FogOverride=%s"),
				Index + 1, Config.MobCount, *Mix, MobHP, TotalMobHP,
				Config.BossHealthScale,
				BossHPBase * 1.f, BossHPBase * SizeHealthMult(EBossSize::Medium),
				BossHPBase * SizeHealthMult(EBossSize::Large), BossHPBase * SizeHealthMult(EBossSize::Giant),
				BossHPBase * WeightedMult,
				Weights.Small, Weights.Medium, Weights.Large, Weights.Giant,
				Config.bEnableVariantSlot ? TEXT("true") : TEXT("false"),
				Config.AnomalyType.IsNone() ? TEXT("None") : *Config.AnomalyType.ToString(),
				Config.bOverrideDirectionalLight ? TEXT("true") : TEXT("false"),
				Config.bOverrideFog ? TEXT("true") : TEXT("false"));
		}

		Report(FString::Printf(TEXT("Glyph.LayerConfig: %d layers (use Glyph.Layer <1-%d> + Glyph.Phase to test one)"),
			Configs.Num(), Configs.Num()), Configs.Num() > 0);
	}

	//关卡配置：切换当前层（配合 Glyph.Phase LayerStart/MobWave/BossWave 检查各层环境/配比/体型）
	void HandleLayer(const TArray<FString>& Args, UWorld* World)
	{
		AC_GameMode* GameMode = GetGameMode(World);
		if (!IsValid(GameMode))
		{
			Report(TEXT("Glyph.Layer: C_GameMode not found"), false);
			return;
		}

		if (Args.Num() < 1)
		{
			Report(TEXT("Usage: Glyph.Layer <1-5>"), false);
			return;
		}

		const int32 Layer = FCString::Atoi(*Args[0]);
		const bool bOk = GameMode->SetCurrentLayer(Layer);
		Report(FString::Printf(TEXT("Glyph.Layer: %s (Layer=%d/%d)"),
			bOk ? TEXT("set") : TEXT("rejected"), GameMode->GetCurrentLayer(), GameMode->GetLayerCount()), bOk);
	}

	//移速/体力：强制冲刺开关（PIE / 无头冒烟用；On 时视为持续移动，即使站着也会消耗体力）
	void HandleSprint(const TArray<FString>& Args, UWorld* World)
	{
		AC_PlayerCharacter* PlayerCharacter = IsValid(World)
			? Cast<AC_PlayerCharacter>(UGameplayStatics::GetPlayerPawn(World, 0))
			: nullptr;
		if (!IsValid(PlayerCharacter))
		{
			Report(TEXT("Glyph.Sprint: player character not found"), false);
			return;
		}

		if (Args.Num() < 1)
		{
			Report(FString::Printf(TEXT("Glyph.Sprint: forced=%s sprinting=%s exhausted=%s stamina=%.0f/%.0f"),
				PlayerCharacter->IsSprintForced() ? TEXT("true") : TEXT("false"),
				PlayerCharacter->IsSprinting() ? TEXT("true") : TEXT("false"),
				PlayerCharacter->IsSprintExhausted() ? TEXT("true") : TEXT("false"),
				PlayerCharacter->GetStamina(), PlayerCharacter->GetMaxStamina()), true);
			return;
		}

		const bool bOn = Args[0].Equals(TEXT("On"), ESearchCase::IgnoreCase) || Args[0].Equals(TEXT("1"));
		const bool bOff = Args[0].Equals(TEXT("Off"), ESearchCase::IgnoreCase) || Args[0].Equals(TEXT("0"));
		if (!bOn && !bOff)
		{
			Report(TEXT("Usage: Glyph.Sprint <On|Off>"), false);
			return;
		}

		PlayerCharacter->SetSprintForced(bOn);
		Report(FString::Printf(TEXT("Glyph.Sprint: forced %s"), bOn ? TEXT("On") : TEXT("Off")), true);
	}

	//D2-4：初始池查看/完成（List|Auto|<GlyphID>）
	void HandleInitialPool(const TArray<FString>& Args, UWorld* World)
	{
		AC_GameMode* GameMode = GetGameMode(World);
		if (!IsValid(GameMode))
		{
			Report(TEXT("Glyph.InitialPool: C_GameMode not found"), false);
			return;
		}

		const TArray<FGlyphInitialPoolOption> Options = GameMode->GetInitialPoolOptions();
		const FString Mode = Args.Num() > 0 ? Args[0] : FString(TEXT("List"));

		if (Mode.Equals(TEXT("List"), ESearchCase::IgnoreCase))
		{
			UE_LOG(LogGlyph, Log, TEXT("Glyph.InitialPool: Options=%d TotalResonance=%d Active=%s Completed=%s"),
				Options.Num(), GameMode->GetTotalResonance(),
				GameMode->IsInitialPoolSelectionActive() ? TEXT("true") : TEXT("false"),
				GameMode->IsInitialPoolSelectionCompleted() ? TEXT("true") : TEXT("false"));

			for (const FGlyphInitialPoolOption& Option : Options)
			{
				UE_LOG(LogGlyph, Log, TEXT("  InitialPool %s NeedResonance=%d Resonance=%d Unlocked=%s Class=%s"),
					*Option.GlyphID.ToString(), Option.UnlockResonance,
					GameMode->GetResonanceCount(Option.GlyphID),
					Option.bUnlocked ? TEXT("true") : TEXT("false"),
					*GetNameSafe(Option.GlyphClass.Get()));
			}

			const int32 UnlockedCount = Options.FilterByPredicate(
				[](const FGlyphInitialPoolOption& Option) { return Option.bUnlocked; }).Num();
			Report(FString::Printf(TEXT("Glyph.InitialPool: %d options, %d unlocked, total resonance %d"),
				Options.Num(), UnlockedCount, GameMode->GetTotalResonance()), Options.Num() > 0);
			return;
		}

		if (GameMode->IsInitialPoolSelectionCompleted())
		{
			Report(TEXT("Glyph.InitialPool: selection already completed"), false);
			return;
		}

		if (!GameMode->IsInitialPoolSelectionActive() && !GameMode->BeginInitialPoolSelection())
		{
			Report(TEXT("Glyph.InitialPool: could not begin selection (inventory/GlyphWeightPool unavailable)"), false);
			return;
		}

		bool bSuccess = false;
		if (Mode.Equals(TEXT("Auto"), ESearchCase::IgnoreCase))
		{
			bSuccess = GameMode->ConfirmRandomInitialGlyph();
		}
		else
		{
			const FGlyphInitialPoolOption* Found = Options.FindByPredicate([&Mode](const FGlyphInitialPoolOption& Option)
			{
				const UClass* GlyphClass = Option.GlyphClass.Get();
				const UC_GlyphBase* DefaultObject = IsValid(GlyphClass)
					? GlyphClass->GetDefaultObject<UC_GlyphBase>()
					: nullptr;

				return Option.GlyphID.ToString().Equals(Mode, ESearchCase::IgnoreCase)
					|| (IsValid(GlyphClass) && GlyphClass->GetName().Equals(Mode, ESearchCase::IgnoreCase))
					|| (IsValid(GlyphClass) && GlyphClass->GetName().Equals(Mode + TEXT("_C"), ESearchCase::IgnoreCase))
					|| (IsValid(DefaultObject) && DefaultObject->GlyphName.ToString().Equals(Mode, ESearchCase::IgnoreCase));
			});

			if (!Found)
			{
				Report(FString::Printf(TEXT("Glyph.InitialPool: '%s' is not an initial pool option"), *Mode), false);
				return;
			}
			bSuccess = GameMode->ConfirmInitialGlyph(Found->GlyphClass);
		}

		UC_GlyphInventoryComponent* Inventory = GetPlayerInventory(World);
		Report(FString::Printf(TEXT("Glyph.InitialPool: %s (inventory=%d/%d)"),
			bSuccess ? TEXT("resolved") : TEXT("failed"),
			IsValid(Inventory) ? Inventory->GetGlyphCount() : -1,
			UC_GlyphInventoryComponent::MaxGlyphInventorySize), bSuccess);
	}

	//D2-4：图鉴开关
	void HandleCodex(const TArray<FString>& Args, UWorld* World)
	{
		if (!IsValid(World))
		{
			Report(TEXT("Glyph.Codex: world is invalid"), false);
			return;
		}

		AC_PlayerCharacter* PlayerCharacter = Cast<AC_PlayerCharacter>(UGameplayStatics::GetPlayerPawn(World, 0));
		UC_UIComponent* UIComponent = IsValid(PlayerCharacter) ? PlayerCharacter->UIComponent.Get() : nullptr;
		if (!IsValid(UIComponent))
		{
			Report(TEXT("Glyph.Codex: player UI component not found"), false);
			return;
		}

		UIComponent->ToggleCodex();
		Report(TEXT("Glyph.Codex: toggled codex"), true);
	}

	//D2-4：增加残响（跳过库存流程），用于阈值/存档验收
	void HandleResonance(const TArray<FString>& Args, UWorld* World)
	{
		AC_GameMode* GameMode = GetGameMode(World);
		if (!IsValid(GameMode))
		{
			Report(TEXT("Glyph.Resonance: C_GameMode not found"), false);
			return;
		}

		if (Args.Num() < 1)
		{
			Report(TEXT("Usage: Glyph.Resonance <GlyphID|GlyphName|ClassName> [Amount]"), false);
			return;
		}

		UClass* GlyphClass = FindGlyphClassByName(Args[0]);
		if (!IsValid(GlyphClass))
		{
			Report(FString::Printf(TEXT("Glyph.Resonance: glyph '%s' not found among loaded glyph classes"), *Args[0]), false);
			return;
		}

		const UC_GlyphBase* DefaultObject = GlyphClass->GetDefaultObject<UC_GlyphBase>();
		if (!IsValid(DefaultObject))
		{
			Report(TEXT("Glyph.Resonance: failed to read glyph default object"), false);
			return;
		}

		const int32 Amount = Args.Num() >= 2 ? FMath::Max(1, FCString::Atoi(*Args[1])) : 1;
		GameMode->AddResonance(DefaultObject->GetGlyphID(), Amount);

		const int32 UnlockedCount = GameMode->GetInitialPoolOptions().FilterByPredicate(
			[](const FGlyphInitialPoolOption& Option) { return Option.bUnlocked; }).Num();
		Report(FString::Printf(TEXT("Glyph.Resonance: %s +%d (total=%d, initial pool unlocked=%d)"),
			*DefaultObject->GetGlyphID().ToString(), Amount, GameMode->GetTotalResonance(), UnlockedCount), true);
	}

	//D2-4：元进度摘要（存档内容/初始池解锁）
	void HandleMeta(const TArray<FString>& Args, UWorld* World)
	{
		AC_GameMode* GameMode = GetGameMode(World);
		if (!IsValid(GameMode))
		{
			Report(TEXT("Glyph.Meta: C_GameMode not found"), false);
			return;
		}

		const TArray<FGlyphInitialPoolOption> Options = GameMode->GetInitialPoolOptions();
		const int32 UnlockedCount = Options.FilterByPredicate(
			[](const FGlyphInitialPoolOption& Option) { return Option.bUnlocked; }).Num();

		UE_LOG(LogGlyph, Log, TEXT("Glyph.Meta: SaveVersion=%d TotalResonance=%d HintsSeen=%s SelectionCompleted=%s Unlocked=%d/%d"),
			GameMode->GetMetaSaveVersion(), GameMode->GetTotalResonance(),
			GameMode->AreHintsSeen() ? TEXT("true") : TEXT("false"),
			GameMode->IsInitialPoolSelectionCompleted() ? TEXT("true") : TEXT("false"),
			UnlockedCount, Options.Num());

		for (const TPair<FName, int32>& Pair : GameMode->GetResonanceMap())
		{
			UE_LOG(LogGlyph, Log, TEXT("  Meta resonance %s = %d"), *Pair.Key.ToString(), Pair.Value);
		}
		for (const FName& GlyphID : GameMode->GetUnlockedInitialPoolIDs())
		{
			UE_LOG(LogGlyph, Log, TEXT("  Meta unlocked initial pool %s"), *GlyphID.ToString());
		}
		for (const FGlyphInitialPoolOption& Option : Options)
		{
			UE_LOG(LogGlyph, Log, TEXT("  Meta initial pool %s Threshold=%d Unlocked=%s"),
				*Option.GlyphID.ToString(), Option.UnlockResonance,
				Option.bUnlocked ? TEXT("true") : TEXT("false"));
		}

		Report(FString::Printf(TEXT("Glyph.Meta: version=%d totalResonance=%d unlocked=%d/%d"),
			GameMode->GetMetaSaveVersion(), GameMode->GetTotalResonance(), UnlockedCount, Options.Num()), true);
	}

	//D2-5：放置刻印到指定槽位
	void HandlePlace(const TArray<FString>& Args, UWorld* World)
	{
		UC_GlyphInventoryComponent* Inventory = GetPlayerInventory(World);
		if (!IsValid(Inventory))
		{
			Report(TEXT("Glyph.Place: player inventory not found"), false);
			return;
		}

		if (Args.Num() < 2)
		{
			Report(TEXT("Usage: Glyph.Place <GlyphID|GlyphName|ClassName> <AttackBase|AttackVariant|SkillBase|SkillVariant|MoveBase|MoveVariant>"), false);
			return;
		}

		UC_GlyphBase* Glyph = FindInventoryGlyph(Inventory, Args[0]);
		if (!IsValid(Glyph))
		{
			Report(FString::Printf(TEXT("Glyph.Place: '%s' is not in inventory"), *Args[0]), false);
			return;
		}

		EGlyphType SlotType = EGlyphType::None;
		if (!ParseGlyphSlotType(Args[1], SlotType) || SlotType == EGlyphType::None)
		{
			Report(FString::Printf(TEXT("Glyph.Place: unknown slot '%s'"), *Args[1]), false);
			return;
		}

		Inventory->SetGlyphType(Glyph, SlotType);

		const bool bPlaced = Inventory->GetSlotContent(SlotType) == Glyph;
		Report(FString::Printf(TEXT("Glyph.Place: %s -> %s (%s)"),
			*Glyph->GetGlyphID().ToString(), *GetGlyphSlotName(SlotType),
			bPlaced ? TEXT("ok") : TEXT("rejected")), bPlaced);
	}

	//测试关卡：打开测试地图（默认 /Game/Game/Map/TestRange）
	void HandleTestRange(const TArray<FString>& Args, UWorld* World)
	{
		if (!IsValid(World))
		{
			Report(TEXT("Glyph.TestRange: world is invalid"), false);
			return;
		}

		const FString MapPath = Args.Num() > 0 ? Args[0] : FString(TEXT("/Game/Game/Map/TestRange"));
		UGameplayStatics::OpenLevel(World, FName(*MapPath));
		Report(FString::Printf(TEXT("Glyph.TestRange: opening %s"), *MapPath), true);
	}

	//测试关卡：沙盒直放单槽（Tab 编辑条的无头冒烟入口；走 SetSlotGlyphDirect）
	void HandleTestSlot(const TArray<FString>& Args, UWorld* World)
	{
		UC_GlyphInventoryComponent* Inventory = GetPlayerInventory(World);
		if (!IsValid(Inventory))
		{
			Report(TEXT("Glyph.TestSlot: player inventory not found"), false);
			return;
		}

		if (Args.Num() < 2)
		{
			Report(TEXT("Usage: Glyph.TestSlot <AttackBase|AttackVariant|SkillBase|SkillVariant|MoveBase|MoveVariant> <GlyphID|GlyphName|ClassName> [Level] | <Slot> Clear"), false);
			return;
		}

		EGlyphType SlotType = EGlyphType::None;
		if (!ParseGlyphSlotType(Args[0], SlotType) || SlotType == EGlyphType::None)
		{
			Report(FString::Printf(TEXT("Glyph.TestSlot: unknown slot '%s'"), *Args[0]), false);
			return;
		}

		if (Args[1].Equals(TEXT("Clear"), ESearchCase::IgnoreCase))
		{
			Inventory->ClearSlotDirect(SlotType);
			Report(FString::Printf(TEXT("Glyph.TestSlot: cleared %s"), *GetGlyphSlotName(SlotType)), true);
			return;
		}

		UClass* GlyphClass = FindGlyphClassByName(Args[1]);
		if (!IsValid(GlyphClass))
		{
			Report(FString::Printf(TEXT("Glyph.TestSlot: glyph '%s' not found among loaded glyph classes"), *Args[1]), false);
			return;
		}

		int32 Level = 1;
		if (Args.Num() >= 3)Level = FMath::Clamp(FCString::Atoi(*Args[2]), 1, 3);

		UC_GlyphBase* Placed = Inventory->SetSlotGlyphDirect(SlotType, GlyphClass, Level);
		Report(FString::Printf(TEXT("Glyph.TestSlot: %s Lv%d -> %s (%s)"),
			*Args[1], Level, *GetGlyphSlotName(SlotType),
			IsValid(Placed) ? TEXT("ok") : TEXT("failed")), IsValid(Placed));
	}

	//测试关卡：生成额外靶子（默认 100 血、一次性不重生）或清空
	void HandleTestDummy(const TArray<FString>& Args, UWorld* World)
	{
		if (!IsValid(World))
		{
			Report(TEXT("Glyph.TestDummy: world is invalid"), false);
			return;
		}

		AC_TestRangeGameMode* TestGameMode = Cast<AC_TestRangeGameMode>(World->GetAuthGameMode());
		if (!IsValid(TestGameMode))
		{
			Report(TEXT("Glyph.TestDummy: C_TestRangeGameMode not found (run in test range)"), false);
			return;
		}

		if (Args.Num() >= 1 && Args[0].Equals(TEXT("Clear"), ESearchCase::IgnoreCase))
		{
			const int32 Removed = TestGameMode->GetExtraDummyCount();
			TestGameMode->ClearExtraDummies();
			Report(FString::Printf(TEXT("Glyph.TestDummy: cleared %d extra dummies"), Removed), true);
			return;
		}

		const int32 Count = Args.Num() >= 1 ? FMath::Clamp(FCString::Atoi(*Args[0]), 1, 24) : 1;
		const float Health = Args.Num() >= 2 ? FMath::Max(1.f, FCString::Atof(*Args[1])) : -1.f;

		int32 Spawned = 0;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			if (IsValid(TestGameMode->SpawnExtraDummy(Health)))++Spawned;
		}

		Report(FString::Printf(TEXT("Glyph.TestDummy: spawned %d/%d extra dummies (Health=%.0f, extra alive=%d)"),
			Spawned, Count, Health > 0.f ? Health : TestGameMode->GetExtraDummyHealth(), TestGameMode->GetExtraDummyCount()),
			Spawned == Count);
	}

	//敌人开发：测试关卡生成指定类型小怪（Melee|Ranged|Charger|Bomber）[Count] | Clear；Boss 不提供
	void HandleTestMob(const TArray<FString>& Args, UWorld* World)
	{
		if (!IsValid(World))
		{
			Report(TEXT("Glyph.TestMob: world is invalid"), false);
			return;
		}

		AC_TestRangeGameMode* TestGameMode = Cast<AC_TestRangeGameMode>(World->GetAuthGameMode());
		if (!IsValid(TestGameMode))
		{
			Report(TEXT("Glyph.TestMob: C_TestRangeGameMode not found (run in test range)"), false);
			return;
		}

		if (Args.Num() >= 1 && Args[0].Equals(TEXT("Clear"), ESearchCase::IgnoreCase))
		{
			const int32 Removed = TestGameMode->GetTestMobCount();
			TestGameMode->ClearTestMobs();
			Report(FString::Printf(TEXT("Glyph.TestMob: cleared %d test mobs"), Removed), true);
			return;
		}

		ESmallMobAttackMode Mode = ESmallMobAttackMode::Melee;
		if (Args.Num() >= 1)
		{
			const FString& Name = Args[0];
			if (Name.Equals(TEXT("Melee"), ESearchCase::IgnoreCase)) Mode = ESmallMobAttackMode::Melee;
			else if (Name.Equals(TEXT("Ranged"), ESearchCase::IgnoreCase)) Mode = ESmallMobAttackMode::Ranged;
			else if (Name.Equals(TEXT("Charger"), ESearchCase::IgnoreCase)) Mode = ESmallMobAttackMode::Charger;
			else if (Name.Equals(TEXT("Bomber"), ESearchCase::IgnoreCase)) Mode = ESmallMobAttackMode::Bomber;
			else
			{
				Report(TEXT("Usage: Glyph.TestMob <Melee|Ranged|Charger|Bomber> [Count] | Clear"), false);
				return;
			}
		}

		const int32 Count = Args.Num() >= 2 ? FMath::Clamp(FCString::Atoi(*Args[1]), 1, 24) : 1;
		int32 Spawned = 0;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			if (IsValid(TestGameMode->SpawnTestMob(Mode)))++Spawned;
		}

		Report(FString::Printf(TEXT("Glyph.TestMob: spawned %d/%d (Mode=%s, alive=%d)"),
			Spawned, Count, *StaticEnum<ESmallMobAttackMode>()->GetNameStringByValue(static_cast<int64>(Mode)),
			TestGameMode->GetTestMobCount()), Spawned == Count);
	}

	//测试关卡：忽略冷却开关（无参数 = 切换）
	void HandleNoCD(const TArray<FString>& Args, UWorld* World)
	{
		UC_GlyphInventoryComponent* Inventory = GetPlayerInventory(World);
		if (!IsValid(Inventory))
		{
			Report(TEXT("Glyph.NoCD: player inventory not found"), false);
			return;
		}

		bool bNewState = !Inventory->IsIgnoringCooldown();
		if (Args.Num() >= 1)
		{
			if (Args[0].Equals(TEXT("On"), ESearchCase::IgnoreCase))bNewState = true;
			else if (Args[0].Equals(TEXT("Off"), ESearchCase::IgnoreCase))bNewState = false;
			else
			{
				Report(TEXT("Usage: Glyph.NoCD [On|Off]"), false);
				return;
			}
		}

		Inventory->SetIgnoreCooldown(bNewState);
		Report(FString::Printf(TEXT("Glyph.NoCD: %s"), bNewState ? TEXT("on") : TEXT("off")), true);
	}

	//D2-5：无输入环境下开关库存/预设面板，便于 UI 冒烟
	void HandleMenu(const TArray<FString>& Args, UWorld* World)
	{
		if (!IsValid(World))
		{
			Report(TEXT("Glyph.Menu: world is invalid"), false);
			return;
		}

		AC_PlayerCharacter* PlayerCharacter = Cast<AC_PlayerCharacter>(UGameplayStatics::GetPlayerPawn(World, 0));
		UC_UIComponent* UIComponent = IsValid(PlayerCharacter) ? PlayerCharacter->UIComponent.Get() : nullptr;
		if (!IsValid(UIComponent))
		{
			Report(TEXT("Glyph.Menu: player UI component not found"), false);
			return;
		}

		if (UIComponent->GetWidgetState())
		{
			UIComponent->CloseWidget();
			Report(TEXT("Glyph.Menu: inventory/preset panel closed"), true);
		}
		else
		{
			UIComponent->ShowWidget();
			Report(TEXT("Glyph.Menu: inventory/preset panel opened"), true);
		}
	}

	//D2-5：预设保存/应用/摘要
	void HandlePreset(const TArray<FString>& Args, UWorld* World)
	{
		UC_GlyphInventoryComponent* Inventory = GetPlayerInventory(World);
		if (!IsValid(Inventory))
		{
			Report(TEXT("Glyph.Preset: player inventory not found"), false);
			return;
		}

		const FString Mode = Args.Num() > 0 ? Args[0] : FString(TEXT("Info"));

		if (Mode.Equals(TEXT("Save"), ESearchCase::IgnoreCase))
		{
			Inventory->SavePreset();
			const EGlyphType SlotTypes[] = {
				EGlyphType::AttackBase, EGlyphType::AttackVariant,
				EGlyphType::SkillBase, EGlyphType::SkillVariant,
				EGlyphType::MoveBase, EGlyphType::MoveVariant
			};
			int32 Occupied = 0;
			for (EGlyphType SlotType : SlotTypes)
			{
				if (IsValid(Inventory->GetPresetSlotContent(SlotType)))++Occupied;
			}
			Report(FString::Printf(TEXT("Glyph.Preset: saved (%d/6 slots)"), Occupied), true);
			return;
		}

		if (Mode.Equals(TEXT("Apply"), ESearchCase::IgnoreCase))
		{
			FString Reason;
			const bool bApplied = Inventory->ApplyPreset(Reason);
			const FString Detail = bApplied
				? FString::Printf(TEXT(" (cooldown=%.1fs)"), Inventory->GetPresetCooldownRemaining())
				: Reason;
			Report(FString::Printf(TEXT("Glyph.Preset: %s%s"),
				bApplied ? TEXT("applied") : TEXT("failed - "), *Detail), bApplied);
			return;
		}

		if (Mode.Equals(TEXT("Swap"), ESearchCase::IgnoreCase))
		{
			//瞬切（等价 Q）：当前搭配写回预设 + 应用原预设
			FString Reason;
			const bool bRebased = Inventory->HasSavedPreset();
			const bool bSwitched = Inventory->QuickSwitchPreset(Reason);
			const FString Detail = bSwitched
				? FString::Printf(TEXT(" (%s, cooldown=%.1fs)"),
					bRebased ? TEXT("swapped with preset") : TEXT("saved current as preset"),
					Inventory->GetPresetCooldownRemaining())
				: Reason;
			Report(FString::Printf(TEXT("Glyph.Preset: %s%s"),
				bSwitched ? TEXT("swapped") : TEXT("failed - "), *Detail), bSwitched);
			return;
		}

		//Info
		FString Reason;
		const bool bCanApply = Inventory->CanApplyPreset(Reason);
		UE_LOG(LogGlyph, Log, TEXT("Glyph.Preset: Saved=%s Cooldown=%.1fs CanApply=%s Reason=%s"),
			Inventory->HasSavedPreset() ? TEXT("true") : TEXT("false"),
			Inventory->GetPresetCooldownRemaining(),
			bCanApply ? TEXT("true") : TEXT("false"), *Reason);

		const EGlyphType SlotTypes[] = {
			EGlyphType::AttackBase, EGlyphType::AttackVariant,
			EGlyphType::SkillBase, EGlyphType::SkillVariant,
			EGlyphType::MoveBase, EGlyphType::MoveVariant
		};
		for (EGlyphType SlotType : SlotTypes)
		{
			const UC_GlyphBase* Current = Inventory->GetSlotContent(SlotType);
			const UC_GlyphBase* Saved = Inventory->GetPresetSlotContent(SlotType);
			UE_LOG(LogGlyph, Log, TEXT("  Preset slot %s: current=%s saved=%s"),
				*GetGlyphSlotName(SlotType),
				IsValid(Current) ? *Current->GetGlyphID().ToString() : TEXT("None"),
				IsValid(Saved) ? *Saved->GetGlyphID().ToString() : TEXT("None"));
		}

		const FString ReasonSuffix = (!bCanApply && !Reason.IsEmpty())
			? FString::Printf(TEXT(" (%s)"), *Reason)
			: FString();
		Report(FString::Printf(TEXT("Glyph.Preset: saved=%s cooldown=%.1fs canApply=%s%s"),
			Inventory->HasSavedPreset() ? TEXT("true") : TEXT("false"),
			Inventory->GetPresetCooldownRemaining(),
			bCanApply ? TEXT("true") : TEXT("false"),
			*ReasonSuffix),
			true);
	}

	void HandleUnlockAll(const TArray<FString>& Args, UWorld* World)
	{
		AC_GameMode* GameMode = GetGameMode(World);
		if (!IsValid(GameMode))
		{
			Report(TEXT("Glyph.UnlockAll: C_GameMode not found"), false);
			return;
		}

		const int32 NewlyUnlocked = GameMode->UnlockAllInitialPoolOptions();
		const int32 UnlockedCount = GameMode->GetInitialPoolOptions().FilterByPredicate(
			[](const FGlyphInitialPoolOption& Option) { return Option.bUnlocked; }).Num();
		Report(FString::Printf(TEXT("Glyph.UnlockAll: newly unlocked %d (total unlocked=%d)"),
			NewlyUnlocked, UnlockedCount), true);
	}

	void HandleValidate(const TArray<FString>& Args, UWorld* World)
	{
		UC_GlyphInventoryComponent* Inventory = GetPlayerInventory(World);
		if (!IsValid(Inventory))
		{
			UE_LOG(LogGlyph, Error, TEXT("Glyph.Validate: player inventory not found"));
			if (GEngine)GEngine->AddOnScreenDebugMessage(-1, MessageDuration, FColor::Red, TEXT("Glyph.Validate: FAIL - player inventory not found"));
			return;
		}

		int32 ErrorCount = 0;
		int32 WarningCount = 0;

		auto ValidateError = [&ErrorCount](const FString& Message)
		{
			ErrorCount++;
			UE_LOG(LogGlyph, Error, TEXT("Glyph.Validate: %s"), *Message);
		};
		auto ValidateWarning = [&WarningCount](const FString& Message)
		{
			WarningCount++;
			UE_LOG(LogGlyph, Warning, TEXT("Glyph.Validate: %s"), *Message);
		};

		const int32 GlyphCount = Inventory->GetGlyphCount();
		if (GlyphCount > UC_GlyphInventoryComponent::MaxGlyphInventorySize)
		{
			ValidateError(FString::Printf(TEXT("inventory exceeds capacity: %d/%d"), GlyphCount, UC_GlyphInventoryComponent::MaxGlyphInventorySize));
		}

		//库容与槽位不变量
		TSet<FName> InventoryGlyphIDs;
		TSet<UC_GlyphBase*> InventoryGlyphs;
		for (int32 Index = 0; Index < GlyphCount; ++Index)
		{
			UC_GlyphBase* Glyph = Inventory->GetGlyph(Index);
			if (!IsValid(Glyph))
			{
				ValidateError(FString::Printf(TEXT("inventory[%d] is invalid"), Index));
				continue;
			}

			if (InventoryGlyphs.Contains(Glyph))
			{
				ValidateError(FString::Printf(TEXT("inventory contains duplicate instance %s"), *Glyph->GetGlyphID().ToString()));
			}
			InventoryGlyphs.Add(Glyph);

			const FName GlyphID = Glyph->GetGlyphID();
			if (GlyphID.IsNone())
			{
				ValidateError(FString::Printf(TEXT("inventory[%d] has empty GlyphID and GlyphName"), Index));
			}
			else if (InventoryGlyphIDs.Contains(GlyphID))
			{
				ValidateError(FString::Printf(TEXT("duplicate GlyphID %s in inventory"), *GlyphID.ToString()));
			}
			else
			{
				InventoryGlyphIDs.Add(GlyphID);
			}

			if (Glyph->GlyphType != EGlyphType::None)
			{
				const int32 TypeValue = static_cast<int32>(Glyph->GlyphType);
				if (TypeValue < static_cast<int32>(EGlyphType::AttackBase) || TypeValue > static_cast<int32>(EGlyphType::MoveVariant))
				{
					ValidateError(FString::Printf(TEXT("%s has invalid GlyphType %d"), *GlyphID.ToString(), TypeValue));
				}
				else if (Inventory->GetSlotContent(Glyph->GlyphType) != Glyph)
				{
					ValidateError(FString::Printf(TEXT("%s claims a slot that holds a different glyph"), *GlyphID.ToString()));
				}
			}
		}

		//D2-3：融合刻印不变量
		for (int32 Index = 0; Index < GlyphCount; ++Index)
		{
			UC_GlyphBase* Glyph = Inventory->GetGlyph(Index);
			UC_FusedGlyph* Fused = Cast<UC_FusedGlyph>(Glyph);
			if (!IsValid(Fused))continue;

			if (!IsValid(Fused->MainGlyph) || !IsValid(Fused->SecondaryGlyph))
			{
				ValidateError(FString::Printf(TEXT("fused glyph %s has invalid sources"),
					*Fused->GetGlyphID().ToString()));
				continue;
			}

			const FString ExpectedID = FString::Printf(TEXT("%s+%s"),
				*Fused->MainGlyph->GetGlyphID().ToString(), *Fused->SecondaryGlyph->GetGlyphID().ToString());
			if (Fused->GetGlyphID().ToString() != ExpectedID)
			{
				ValidateError(FString::Printf(TEXT("fused glyph ID %s does not match sources (%s)"),
					*Fused->GetGlyphID().ToString(), *ExpectedID));
			}
			if (Fused->CurrentLevel != Fused->MainGlyph->CurrentLevel)
			{
				ValidateError(FString::Printf(TEXT("fused glyph %s level %d does not inherit main level %d"),
					*Fused->GetGlyphID().ToString(), Fused->CurrentLevel, Fused->MainGlyph->CurrentLevel));
			}
			if (InventoryGlyphs.Contains(Fused->MainGlyph) || InventoryGlyphs.Contains(Fused->SecondaryGlyph))
			{
				ValidateError(FString::Printf(TEXT("fused glyph %s has a source still in inventory"),
					*Fused->GetGlyphID().ToString()));
			}
		}

		//D2-2：pending 获取不变量
		if (Inventory->HasPendingAcquisition())
		{
			UC_GlyphBase* PendingGlyph = Inventory->GetPendingGlyph();
			if (!IsValid(PendingGlyph))
			{
				ValidateError(TEXT("pending acquisition glyph is invalid"));
			}
			else
			{
				if (InventoryGlyphs.Contains(PendingGlyph))
				{
					ValidateError(FString::Printf(TEXT("pending glyph %s is already in inventory"),
						*PendingGlyph->GetGlyphID().ToString()));
				}
				if (PendingGlyph->GlyphType != EGlyphType::None)
				{
					ValidateError(FString::Printf(TEXT("pending glyph %s claims a slot"),
						*PendingGlyph->GetGlyphID().ToString()));
				}
				if (Inventory->GetPendingReason() == EGlyphAcquireResult::Failed)
				{
					ValidateError(TEXT("pending acquisition has no reason"));
				}
			}
		}

		const EGlyphType SlotTypes[] = {
			EGlyphType::AttackBase, EGlyphType::AttackVariant,
			EGlyphType::SkillBase, EGlyphType::SkillVariant,
			EGlyphType::MoveBase, EGlyphType::MoveVariant
		};
		TSet<UC_GlyphBase*> SlotGlyphs;
		for (EGlyphType SlotType : SlotTypes)
		{
			UC_GlyphBase* Content = Inventory->GetSlotContent(SlotType);
			if (!IsValid(Content))continue;

			if (!InventoryGlyphs.Contains(Content))
			{
				ValidateError(FString::Printf(TEXT("slot %d holds a glyph that is not in inventory"), static_cast<int32>(SlotType)));
			}
			if (SlotGlyphs.Contains(Content))
			{
				ValidateError(FString::Printf(TEXT("%s occupies multiple slots"), *Content->GetGlyphID().ToString()));
			}
			SlotGlyphs.Add(Content);

			if (Content->GlyphType != SlotType)
			{
				ValidateError(FString::Printf(TEXT("slot %d holds %s whose GlyphType is %d"),
					static_cast<int32>(SlotType), *Content->GetGlyphID().ToString(), static_cast<int32>(Content->GlyphType)));
			}
		}

		if (!IsValid(Inventory->DefaultGlyphClass.Get()))
		{
			ValidateWarning(TEXT("DefaultGlyphClass is not configured; empty attack/move slots cannot fall back"));
		}

		//D1-2：流程配置检查（层配置/Boss类/刻印池）
		AC_GameMode* GameMode = GetGameMode(World);
		if (IsValid(GameMode))
		{
			TArray<FString> FlowWarnings;
			GameMode->ValidateFlowConfig(FlowWarnings);
			for (const FString& FlowWarning : FlowWarnings)
			{
				ValidateWarning(FlowWarning);
			}
		}
		else
		{
			ValidateWarning(TEXT("C_GameMode not found; flow config was not validated"));
		}

		//D1-3：信息素账户不变量
		AC_GameState* GameState = IsValid(World) ? Cast<AC_GameState>(World->GetGameState()) : nullptr;
		if (IsValid(GameState))
		{
			float ElementSum = 0.f;
			const EGlyphAttribute Elements[] = {
				EGlyphAttribute::Fire, EGlyphAttribute::Water, EGlyphAttribute::Wind, EGlyphAttribute::Soil
			};

			for (EGlyphAttribute Element : Elements)
			{
				const float Amount = GameState->GetPheromoneAmount(Element);
				if (Amount < 0.f)
				{
					ValidateError(FString::Printf(TEXT("pheromone amount for element %d is negative (%.2f)"),
						static_cast<int32>(Element), Amount));
				}
				ElementSum += Amount;
			}

			if (!FMath::IsNearlyEqual(ElementSum, GameState->GetPheromoneTotal(), 0.01f))
			{
				ValidateError(FString::Printf(TEXT("pheromone total mismatch: elements=%.2f total=%.2f"),
					ElementSum, GameState->GetPheromoneTotal()));
			}
		}
		else
		{
			ValidateWarning(TEXT("C_GameState not found; pheromone account was not validated"));
		}

		//刻印定义检查：为 D0-2 的 8 枚 BP 填 ID 提供检查手段
		TArray<UClass*> CollectibleClasses;
		CollectCollectibleGlyphClasses(CollectibleClasses);

		int32 MissingIDCount = 0;
		TSet<FName> DefinitionGlyphIDs;
		for (UClass* GlyphClass : CollectibleClasses)
		{
			const UC_GlyphBase* DefaultObject = GlyphClass->GetDefaultObject<UC_GlyphBase>();
			if (!IsValid(DefaultObject))continue;

			if (DefaultObject->GlyphID.IsNone())
			{
				MissingIDCount++;
				ValidateWarning(FString::Printf(TEXT("glyph class %s has no GlyphID; falling back to GlyphName '%s'"),
					*GlyphClass->GetName(), *DefaultObject->GlyphName.ToString()));
			}

			const FName DefinitionGlyphID = DefaultObject->GetGlyphID();
			if (DefinitionGlyphIDs.Contains(DefinitionGlyphID))
			{
				ValidateWarning(FString::Printf(TEXT("duplicate glyph definition ID %s (%s)"),
					*DefinitionGlyphID.ToString(), *GlyphClass->GetName()));
			}
			else
			{
				DefinitionGlyphIDs.Add(DefinitionGlyphID);
			}
		}

		if (CollectibleClasses.Num() == 0)
		{
			ValidateWarning(TEXT("no loaded collectible glyph classes (element != None); assets may not be loaded in this session"));
		}

		const FString Summary = FString::Printf(TEXT("Glyph.Validate: %s (inventory=%d/%d, loadedGlyphs=%d, missingGlyphID=%d, errors=%d, warnings=%d)"),
			ErrorCount == 0 ? TEXT("PASS") : TEXT("FAIL"),
			GlyphCount, UC_GlyphInventoryComponent::MaxGlyphInventorySize,
			CollectibleClasses.Num(), MissingIDCount, ErrorCount, WarningCount);

		UE_LOG(LogGlyph, Log, TEXT("%s"), *Summary);
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 10.f, ErrorCount == 0 ? FColor::Green : FColor::Red, Summary);
		}
	}
}

static FAutoConsoleCommandWithWorldAndArgs GlyphGrantCommand(
	TEXT("Glyph.Grant"),
	TEXT("Grant one glyph to the player inventory. Usage: Glyph.Grant <GlyphID|GlyphName|ClassName>"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandleGrant));

static FAutoConsoleCommandWithWorldAndArgs GlyphGrantAllCommand(
	TEXT("Glyph.GrantAll"),
	TEXT("Grant every loaded collectible glyph to the player inventory."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandleGrantAll));

static FAutoConsoleCommandWithWorldAndArgs GlyphResetCommand(
	TEXT("Glyph.Reset"),
	TEXT("Remove all glyphs from the player inventory."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandleReset));

static FAutoConsoleCommandWithWorldAndArgs GlyphKillAllCommand(
	TEXT("Glyph.KillAll"),
	TEXT("Kill all enemies without a pheromone source."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandleKillAll));

static FAutoConsoleCommandWithWorldAndArgs GlyphKillPlayerCommand(
	TEXT("Glyph.KillPlayer"),
	TEXT("Kill the player to verify the death/restart flow."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandleKillPlayer));

static FAutoConsoleCommandWithWorldAndArgs GlyphPheromoneCommand(
	TEXT("Glyph.Pheromone"),
	TEXT("Add pheromone to the current layer account. Usage: Glyph.Pheromone <Fire|Water|Wind|Soil> <Amount>"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandlePheromone));

static FAutoConsoleCommandWithWorldAndArgs GlyphPheromoneKillCommand(
	TEXT("Glyph.PheromoneKill"),
	TEXT("Add a kill attribution record (element/glyph/slot) to the layer account. Usage: Glyph.PheromoneKill <Fire|Water|Wind|Soil> <GlyphID> <AttackBase|AttackVariant|SkillBase|SkillVariant|MoveBase|MoveVariant> [KillCount]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandlePheromoneKill));

static FAutoConsoleCommandWithWorldAndArgs GlyphSeedCommand(
	TEXT("Glyph.Seed"),
	TEXT("Seed FMath and the GameMode random stream for reproducible runs. Usage: Glyph.Seed <int>"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandleSeed));

static FAutoConsoleCommandWithWorldAndArgs GlyphDropCommand(
	TEXT("Glyph.Drop"),
	TEXT("Roll an affix and request a glyph via the acquisition flow. Usage: Glyph.Drop <GlyphID|GlyphName|ClassName> [Level]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandleDrop));

static FAutoConsoleCommandWithWorldAndArgs GlyphResolvePendingCommand(
	TEXT("Glyph.ResolvePending"),
	TEXT("Resolve a pending duplicate/full acquisition. Usage: Glyph.ResolvePending <KeepOld|Replace|DiscardFirst|Cancel>"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandleResolvePending));

static FAutoConsoleCommandWithWorldAndArgs GlyphEpiphanyCommand(
	TEXT("Glyph.Epiphany"),
	TEXT("Trigger or complete an epiphany. Usage: Glyph.Epiphany <Trigger|LayerEnd|MidWave|Skip>"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandleEpiphany));

static FAutoConsoleCommandWithWorldAndArgs GlyphUpgradeCommand(
	TEXT("Glyph.Upgrade"),
	TEXT("Upgrade an inventory glyph by one level. Usage: Glyph.Upgrade <GlyphID|GlyphName|ClassName>"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandleUpgrade));

static FAutoConsoleCommandWithWorldAndArgs GlyphFuseCommand(
	TEXT("Glyph.Fuse"),
	TEXT("Fuse two same-level original glyphs. Usage: Glyph.Fuse <MainGlyph> <SecondaryGlyph>"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandleFuse));

static FAutoConsoleCommandWithWorldAndArgs GlyphBossSizeCommand(
	TEXT("Glyph.BossSize"),
	TEXT("Force the size of subsequently spawned bosses. Usage: Glyph.BossSize <Small|Medium|Large|Giant|None>"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandleBossSize));

static FAutoConsoleCommandWithWorldAndArgs GlyphAnomalyCommand(
	TEXT("Glyph.Anomaly"),
	TEXT("Apply or clear an anomaly immediately. Usage: Glyph.Anomaly <Dusk|None>"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandleAnomaly));

static FAutoConsoleCommandWithWorldAndArgs GlyphSpawnSmallMobCommand(
	TEXT("Glyph.SpawnSmallMob"),
	TEXT("Spawn a C++ small mob for behavior smoke. Usage: Glyph.SpawnSmallMob <Melee|Ranged|Charger|Bomber>"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandleSpawnSmallMob));

static FAutoConsoleCommandWithWorldAndArgs GlyphCastCommand(
	TEXT("Glyph.Cast"),
	TEXT("Activate a player slot ability without input (headless glyph smoke). Usage: Glyph.Cast <Attack|Skill|Move>"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandleCast));

static FAutoConsoleCommandWithWorldAndArgs GlyphPhaseCommand(
	TEXT("Glyph.Phase"),
	TEXT("Force game phase. Usage: Glyph.Phase <None|LayerStart|MobWave|BossTransition|BossWave|Epiphany|Fall|PlayerDeath|Victory|StartScreen|Equip>"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandlePhase));

static FAutoConsoleCommandWithWorldAndArgs GlyphSkipCommand(
	TEXT("Glyph.Skip"),
	TEXT("Placeholder: skip the current transition (available in D1)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandleSkip));

static FAutoConsoleCommandWithWorldAndArgs GlyphEnterLoopCommand(
	TEXT("Glyph.EnterLoop"),
	TEXT("Enter the loop from the start screen (same as the start screen button)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandleEnterLoop));

static FAutoConsoleCommandWithWorldAndArgs GlyphReturnToStartCommand(
	TEXT("Glyph.ReturnToStart"),
	TEXT("From death/victory result screen: reload to the start screen (same as the result button)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandleReturnToStart));

static FAutoConsoleCommandWithWorldAndArgs GlyphRestartCommand(
	TEXT("Glyph.Restart"),
	TEXT("From death/victory result screen: restart the run directly with StartLoop=1 (same as the result button)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandleRestart));

static FAutoConsoleCommandWithWorldAndArgs GlyphClearSaveCommand(
	TEXT("Glyph.ClearSave"),
	TEXT("Clear meta progress (same as the clear-save button in the codex)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandleClearSave));

static FAutoConsoleCommandWithWorldAndArgs GlyphLayerConfigCommand(
	TEXT("Glyph.LayerConfig"),
	TEXT("Dump the active 5-layer config with derived HP totals (C++ balance table)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandleLayerConfig));

static FAutoConsoleCommandWithWorldAndArgs GlyphLayerCommand(
	TEXT("Glyph.Layer"),
	TEXT("Set the current layer for testing. Usage: Glyph.Layer <1-5>"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandleLayer));

static FAutoConsoleCommandWithWorldAndArgs GlyphSprintCommand(
	TEXT("Glyph.Sprint"),
	TEXT("Force player sprint for testing. Usage: Glyph.Sprint <On|Off> (no args prints stamina state)"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandleSprint));

static FAutoConsoleCommandWithWorldAndArgs GlyphUnlockAllCommand(
	TEXT("Glyph.UnlockAll"),
	TEXT("Unlock every resonance-gated initial pool option."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandleUnlockAll));

static FAutoConsoleCommandWithWorldAndArgs GlyphInitialPoolCommand(
	TEXT("Glyph.InitialPool"),
	TEXT("Inspect or complete the starting glyph selection. Usage: Glyph.InitialPool <List|Auto|GlyphID>"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandleInitialPool));

static FAutoConsoleCommandWithWorldAndArgs GlyphCodexCommand(
	TEXT("Glyph.Codex"),
	TEXT("Toggle the glyph codex (stop/resonance/initial pool overview)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandleCodex));

static FAutoConsoleCommandWithWorldAndArgs GlyphResonanceCommand(
	TEXT("Glyph.Resonance"),
	TEXT("Add resonance directly (bypasses inventory discard). Usage: Glyph.Resonance <GlyphID|GlyphName|ClassName> [Amount]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandleResonance));

static FAutoConsoleCommandWithWorldAndArgs GlyphMetaCommand(
	TEXT("Glyph.Meta"),
	TEXT("Print meta save summary (resonance, initial pool unlocks, save version)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandleMeta));

static FAutoConsoleCommandWithWorldAndArgs GlyphPlaceCommand(
	TEXT("Glyph.Place"),
	TEXT("Place an inventory glyph into a slot. Usage: Glyph.Place <GlyphID|GlyphName|ClassName> <AttackBase|AttackVariant|SkillBase|SkillVariant|MoveBase|MoveVariant>"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandlePlace));

static FAutoConsoleCommandWithWorldAndArgs GlyphPresetCommand(
	TEXT("Glyph.Preset"),
	TEXT("Save/apply/swap/inspect the 6-slot preset. Usage: Glyph.Preset <Save|Apply|Swap|Info> (Swap = Q quick switch)"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandlePreset));

static FAutoConsoleCommandWithWorldAndArgs GlyphMenuCommand(
	TEXT("Glyph.Menu"),
	TEXT("Toggle the inventory/preset panel without input (UI smoke)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandleMenu));

static FAutoConsoleCommandWithWorldAndArgs GlyphTestRangeCommand(
	TEXT("Glyph.TestRange"),
	TEXT("Open the TestRange map. Usage: Glyph.TestRange [MapPath]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandleTestRange));

static FAutoConsoleCommandWithWorldAndArgs GlyphTestSlotCommand(
	TEXT("Glyph.TestSlot"),
	TEXT("Direct-place a glyph into a slot (test range sandbox). Usage: Glyph.TestSlot <Slot> <GlyphID> [Level] | <Slot> Clear"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandleTestSlot));

static FAutoConsoleCommandWithWorldAndArgs GlyphTestDummyCommand(
	TEXT("Glyph.TestDummy"),
	TEXT("Spawn extra one-shot dummies in front of the player (test range). Usage: Glyph.TestDummy [Count] [Health] | Clear"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandleTestDummy));

static FAutoConsoleCommandWithWorldAndArgs GlyphTestMobCommand(
	TEXT("Glyph.TestMob"),
	TEXT("Spawn typed small mobs in the test range (no boss). Usage: Glyph.TestMob <Melee|Ranged|Charger|Bomber> [Count] | Clear"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandleTestMob));

static FAutoConsoleCommandWithWorldAndArgs GlyphNoCDCommand(
	TEXT("Glyph.NoCD"),
	TEXT("Toggle/force ignore-cooldown on the player (test range). Usage: Glyph.NoCD [On|Off]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandleNoCD));

static FAutoConsoleCommandWithWorldAndArgs GlyphValidateCommand(
	TEXT("Glyph.Validate"),
	TEXT("Validate inventory/slot invariants and loaded glyph definitions."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GlyphDebugCommands::HandleValidate));

#endif // !UE_BUILD_SHIPPING
