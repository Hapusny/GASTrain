// Fill out your copyright notice in the Description page of Project Settings.


#include "Map/C_GameMode.h"
#include "Algo/Sort.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/LightComponent.h"
#include "Enemy/C_EnemyBase.h"
#include "Enemy/C_EnemyCharacter.h"
#include "Enemy/C_GlyphMonsterCharacter.h"
#include "Engine/DataTable.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/TargetPoint.h"
#include "Glyph/C_FusedGlyph.h"
#include "Glyph/C_GlyphAffixData.h"
#include "Glyph/C_GlyphBase.h"
#include "Glyph/C_GlyphInventoryComponent.h"
#include "Map/C_GameState.h"
#include "Map/C_GlyphSaveGame.h"
#include "Map/C_LayerBalance.h"
#include "GlyphLog.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "Player/C_PlayerCharacter.h"
#include "TimerManager.h"
#include "UI/C_UIComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	FString GetPhaseName(EGamePhase Phase)
	{
		const UEnum* PhaseEnum = StaticEnum<EGamePhase>();
		return IsValid(PhaseEnum) ? PhaseEnum->GetNameStringByValue(static_cast<int64>(Phase)) : TEXT("Unknown");
	}

	FString GetAttributeName(EGlyphAttribute Attribute)
	{
		const UEnum* AttributeEnum = StaticEnum<EGlyphAttribute>();
		return IsValid(AttributeEnum) ? AttributeEnum->GetNameStringByValue(static_cast<int64>(Attribute)) : TEXT("Unknown");
	}

	FString GetPlacementSlotName(EGlyphType SlotType)
	{
		switch (SlotType)
		{
		case EGlyphType::AttackBase:    return TEXT("AttackBase");
		case EGlyphType::AttackVariant: return TEXT("AttackVariant");
		case EGlyphType::SkillBase:     return TEXT("SkillBase");
		case EGlyphType::SkillVariant:  return TEXT("SkillVariant");
		case EGlyphType::MoveBase:      return TEXT("MoveBase");
		case EGlyphType::MoveVariant:   return TEXT("MoveVariant");
		default:                        return TEXT("None");
		}
	}

	FString GetBossSizeName(EBossSize Size)
	{
		const UEnum* SizeEnum = StaticEnum<EBossSize>();
		return IsValid(SizeEnum) ? SizeEnum->GetNameStringByValue(static_cast<int64>(Size)) : TEXT("Unknown");
	}

	//D3：Boss 颜色光按主导信息素元素映射
	FLinearColor GetElementColor(EGlyphAttribute Attribute)
	{
		switch (Attribute)
		{
		case EGlyphAttribute::Fire:  return FLinearColor(1.f, 0.25f, 0.1f);
		case EGlyphAttribute::Water: return FLinearColor(0.1f, 0.45f, 1.f);
		case EGlyphAttribute::Wind:  return FLinearColor(0.2f, 0.9f, 0.35f);
		case EGlyphAttribute::Soil:  return FLinearColor(0.75f, 0.55f, 0.2f);
		default:                     return FLinearColor::White;
		}
	}

	//D1-4：加权无放回抽取；选中的类从池中移除，调用方需传入副本
	TSubclassOf<UC_GlyphBase> DrawWeightedGlyph(TMap<TSubclassOf<UC_GlyphBase>, float>& Pool, FRandomStream& Random)
	{
		float TotalWeight = 0.f;
		for (const TPair<TSubclassOf<UC_GlyphBase>, float>& Pair : Pool)
		{
			if (IsValid(Pair.Key.Get()) && Pair.Value > 0.f)TotalWeight += Pair.Value;
		}
		if (TotalWeight <= 0.f)return nullptr;

		const float Roll = Random.FRandRange(0.f, TotalWeight);
		float Accumulated = 0.f;
		TSubclassOf<UC_GlyphBase> Selected = nullptr;
		TSubclassOf<UC_GlyphBase> LastValid = nullptr;

		for (const TPair<TSubclassOf<UC_GlyphBase>, float>& Pair : Pool)
		{
			if (!IsValid(Pair.Key.Get()) || Pair.Value <= 0.f)continue;

			LastValid = Pair.Key;
			Accumulated += Pair.Value;
			if (Roll <= Accumulated)
			{
				Selected = Pair.Key;
				break;
			}
		}

		if (!IsValid(Selected.Get()))Selected = LastValid;
		if (IsValid(Selected.Get()))Pool.Remove(Selected);

		return Selected;
	}

	//D1-4：体型生命倍率（叠加在 BossHealthScale 之上）
	float GetBossSizeHealthMultiplier(EBossSize Size)
	{
		switch (Size)
		{
		case EBossSize::Medium:return 1.6f;
		case EBossSize::Large:return 2.8f;
		case EBossSize::Giant:return 4.5f;
		case EBossSize::Small:
		default:return 1.f;
		}
	}
}

AC_GameMode::AC_GameMode()
{
	//D1-2：默认每只小怪 6 枚刻印，保持现有敌人的行为
	MobGlyphLevelWeights = { 0.f, 0.f, 0.f, 0.f, 0.f, 1.f };

	//D2-2：词条表固定路径加载；D4 如需可改为 BP 配置
	static ConstructorHelpers::FObjectFinder<UDataTable> AffixTableFinder(TEXT("/Game/Game/Data/DT_Affix"));
	if (AffixTableFinder.Succeeded())AffixTable = AffixTableFinder.Object;

	//关卡配置接管：C++ 默认 5 层平衡表 / 12 枚权重池 / 初始池 / BossClass
	ApplyCppDefaultConfig();
}

void AC_GameMode::ApplyCppDefaultConfig()
{
	LayerConfigs = GlyphBalance::BuildDefaultLayers();
	GlyphWeightPool = GlyphBalance::BuildDefaultGlyphWeightPool();
	InitialPoolEntries = GlyphBalance::BuildDefaultInitialPoolEntries();
	BossClass = AC_GlyphMonsterCharacter::StaticClass();
	//掉落概率由 C++ 平衡配置接管：起手只发 1 枚，掉落概率 20% -> 40%
	MobGlyphDropChance = GlyphBalance::MobGlyphDropChance;
}

void AC_GameMode::BeginPlay()
{
    Super::BeginPlay();

	//关卡配置接管：BP 里保存的旧 LayerConfigs / InitialPoolEntries 会被 C++ 平衡表重新铺掉（bUseCppLayerConfig=false 时保留 BP 手调）
	if (bUseCppLayerConfig)
	{
		ApplyCppDefaultConfig();
	}

	//打印当前生效的 5 层配置（验证/调平衡用）
	for (int32 Index = 0; Index < LayerConfigs.Num(); ++Index)
	{
		const FLayerConfig& Config = LayerConfigs[Index];
		UE_LOG(LogGlyph, Log, TEXT("LayerConfig[%d]: Mobs=%d MobHealth=%.2f BossHealth=%.2f Sizes=%.2f/%.2f/%.2f/%.2f Variant=%s Anomaly=%s LightOverride=%s FogOverride=%s"),
			Index + 1, Config.MobCount, Config.MobHealthScale, Config.BossHealthScale,
			Config.BossSizeWeights.Small, Config.BossSizeWeights.Medium, Config.BossSizeWeights.Large, Config.BossSizeWeights.Giant,
			Config.bEnableVariantSlot ? TEXT("true") : TEXT("false"),
			Config.AnomalyType.IsNone() ? TEXT("None") : *Config.AnomalyType.ToString(),
			Config.bOverrideDirectionalLight ? TEXT("true") : TEXT("false"),
			Config.bOverrideFog ? TEXT("true") : TEXT("false"));
	}

	//D2-2：随机流初始化；非 0 种子可复现，0 表示每次启动随机
	if (RandomSeed != 0)RandomStream.Initialize(RandomSeed);
	else RandomStream.GenerateNewSeed();
	UE_LOG(LogGlyph, Log, TEXT("GameMode random stream initialized: seed=%d"), RandomStream.GetInitialSeed());

	//D2-4：载入跨局元进度并构建初始池；选择弹窗由 UIComponent 在本帧稍后发起
	LoadMetaProgress();
	BuildInitialPoolOptions();

	//流程控制：初始池确认后（第 1 层 LayerStart 等待中）进入 Equip 装配窗口
	OnInitialPoolResolved.AddUniqueDynamic(this, &AC_GameMode::HandleInitialPoolResolved);

	//流程控制：默认先停在开始界面；带 ?StartLoop=1（再来一局/调试）时直接开局
	const bool bStartLoopRequested = UGameplayStatics::ParseOption(OptionsString, TEXT("StartLoop")).Equals(TEXT("1"), ESearchCase::IgnoreCase);
	if (bEnableStartScreen && !bStartLoopRequested)
	{
		UE_LOG(LogGlyph, Log, TEXT("Start screen: entering StartScreen phase (StartLoop option absent)"));
		SetPhase(EGamePhase::StartScreen);
	}
	else if (bAutoStartFlow || bStartLoopRequested)
	{
		StartFlow();
	}
}

void AC_GameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	//D2-4：退出游戏/关卡卸载保存；不每帧写盘
	SaveMetaProgress();
	Super::EndPlay(EndPlayReason);
}

void AC_GameMode::SetRandomSeed(int32 Seed)
{
	RandomStream.Initialize(Seed);
	UE_LOG(LogGlyph, Log, TEXT("GameMode random stream reseeded: %d"), Seed);
}

void AC_GameMode::GrantPlayerGlyphDrop(TSubclassOf<UC_GlyphBase> GlyphClass, int32 Level)
{
	UC_GlyphInventoryComponent* Inventory = GetPlayerGlyphInventory();
	if (!IsValid(Inventory)) {
		UE_LOG(LogGlyph, Warning, TEXT("GrantPlayerGlyphDrop rejected: player inventory not found (Class=%s)"),
			*GetNameSafe(GlyphClass.Get()));
		return;
	}

	TArray<FGlyphAffix> Affixes;
	FGlyphAffix Affix;
	if (RollGlyphAffix(AffixTable, CurrentLayer, RandomStream, Affix))Affixes.Add(Affix);

	const EGlyphAcquireResult Result = Inventory->RequestAcquireGlyph(GlyphClass, Level, Affixes);
	UE_LOG(LogGlyph, Log, TEXT("Player glyph drop: Class=%s Level=%d Affixes=%d Result=%d (inventory=%d/%d)"),
		*GetNameSafe(GlyphClass.Get()), Level, Affixes.Num(), static_cast<int32>(Result),
		Inventory->GetGlyphCount(), UC_GlyphInventoryComponent::MaxGlyphInventorySize);
}

UC_GlyphInventoryComponent* AC_GameMode::GetPlayerGlyphInventory() const
{
	UWorld* World = GetWorld();
	if (!IsValid(World))return nullptr;

	APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(World, 0);
	return IsValid(PlayerPawn) ? PlayerPawn->FindComponentByClass<UC_GlyphInventoryComponent>() : nullptr;
}

void AC_GameMode::LoadMetaProgress()
{
	bool bLoaded = false;
	MetaSave = UGlyphSaveGame::LoadFromSlot(MetaSaveSlotName, bLoaded);
	UE_LOG(LogGlyph, Log, TEXT("Meta progress ready: Slot=%s Loaded=%s TotalResonance=%d"),
		*MetaSaveSlotName, bLoaded ? TEXT("true") : TEXT("false"),
		IsValid(MetaSave) ? MetaSave->GetTotalResonance() : 0);
}

void AC_GameMode::BuildInitialPoolOptions()
{
	ResolvedInitialPoolOptions.Reset();

	//显式配置优先
	if (InitialPoolEntries.Num() > 0)
	{
		TSet<FName> SeenIDs;
		for (const FGlyphInitialPoolEntry& Entry : InitialPoolEntries)
		{
			UClass* GlyphClass = Entry.GlyphClass.Get();
			const UC_GlyphBase* DefaultObject = IsValid(GlyphClass)
				? GlyphClass->GetDefaultObject<UC_GlyphBase>()
				: nullptr;
			if (!IsValid(DefaultObject))
			{
				UE_LOG(LogGlyph, Warning, TEXT("InitialPool entry skipped: invalid GlyphClass"));
				continue;
			}

			const FName GlyphID = DefaultObject->GetGlyphID();
			if (GlyphID.IsNone() || SeenIDs.Contains(GlyphID))
			{
				UE_LOG(LogGlyph, Warning, TEXT("InitialPool entry skipped: invalid/duplicate ID=%s"),
					*GlyphID.ToString());
				continue;
			}

			SeenIDs.Add(GlyphID);
			FGlyphInitialPoolOption Option;
			Option.GlyphClass = Entry.GlyphClass;
			Option.GlyphID = GlyphID;
			Option.UnlockResonance = FMath::Max(0, Entry.UnlockResonance);
			ResolvedInitialPoolOptions.Add(Option);
		}
	}

	//未配置时从 GlyphWeightPool 自动生成：元素均衡默认选项 + 按 ID 排序的解锁选项
	if (ResolvedInitialPoolOptions.Num() == 0)
	{
		TArray<UClass*> Classes;
		TSet<FName> SeenIDs;
		for (const TPair<TSubclassOf<UC_GlyphBase>, float>& Pair : GlyphWeightPool)
		{
			UClass* GlyphClass = Pair.Key.Get();
			if (!IsValid(GlyphClass))continue;

			const UC_GlyphBase* DefaultObject = GlyphClass->GetDefaultObject<UC_GlyphBase>();
			if (!IsValid(DefaultObject))continue;

			const FName GlyphID = DefaultObject->GetGlyphID();
			if (GlyphID.IsNone() || GlyphID == FName(TEXT("Base")))continue;
			if (DefaultObject->GlyphAttribute == EGlyphAttribute::None)continue;
			if (SeenIDs.Contains(GlyphID))continue;

			SeenIDs.Add(GlyphID);
			Classes.Add(GlyphClass);
		}

		Algo::SortBy(Classes, [](UClass* GlyphClass)
		{
			const UC_GlyphBase* DefaultObject = IsValid(GlyphClass)
				? GlyphClass->GetDefaultObject<UC_GlyphBase>()
				: nullptr;
			return IsValid(DefaultObject) ? DefaultObject->GetGlyphID().ToString() : FString();
		});

		const int32 DefaultCount = FMath::Clamp(InitialPoolDefaultCount, 0, Classes.Num());
		TSet<UClass*> UsedClasses;

		//默认选项：火/水/风/土各取 1 枚，再按 ID 顺序补齐
		const EGlyphAttribute PreferredAttributes[] = {
			EGlyphAttribute::Fire,
			EGlyphAttribute::Water,
			EGlyphAttribute::Wind,
			EGlyphAttribute::Soil
		};
		for (EGlyphAttribute Attribute : PreferredAttributes)
		{
			if (ResolvedInitialPoolOptions.Num() >= DefaultCount)break;

			for (UClass* GlyphClass : Classes)
			{
				if (UsedClasses.Contains(GlyphClass))continue;

				const UC_GlyphBase* DefaultObject = GlyphClass->GetDefaultObject<UC_GlyphBase>();
				if (!IsValid(DefaultObject) || DefaultObject->GlyphAttribute != Attribute)continue;

				FGlyphInitialPoolOption Option;
				Option.GlyphClass = GlyphClass;
				Option.GlyphID = DefaultObject->GetGlyphID();
				Option.UnlockResonance = 0;
				ResolvedInitialPoolOptions.Add(Option);
				UsedClasses.Add(GlyphClass);
				break;
			}
		}

		for (UClass* GlyphClass : Classes)
		{
			if (ResolvedInitialPoolOptions.Num() >= DefaultCount)break;
			if (UsedClasses.Contains(GlyphClass))continue;

			const UC_GlyphBase* DefaultObject = GlyphClass->GetDefaultObject<UC_GlyphBase>();
			if (!IsValid(DefaultObject))continue;

			FGlyphInitialPoolOption Option;
			Option.GlyphClass = GlyphClass;
			Option.GlyphID = DefaultObject->GetGlyphID();
			Option.UnlockResonance = 0;
			ResolvedInitialPoolOptions.Add(Option);
			UsedClasses.Add(GlyphClass);
		}

		//解锁选项：按阈值升序对应剩余刻印
		TArray<int32> Thresholds = InitialPoolUnlockThresholds;
		Algo::Sort(Thresholds);
		int32 ThresholdIndex = 0;
		for (UClass* GlyphClass : Classes)
		{
			if (UsedClasses.Contains(GlyphClass))continue;
			if (!Thresholds.IsValidIndex(ThresholdIndex))break;

			const UC_GlyphBase* DefaultObject = GlyphClass->GetDefaultObject<UC_GlyphBase>();
			if (!IsValid(DefaultObject))continue;

			FGlyphInitialPoolOption Option;
			Option.GlyphClass = GlyphClass;
			Option.GlyphID = DefaultObject->GetGlyphID();
			Option.UnlockResonance = FMath::Max(1, Thresholds[ThresholdIndex]);
			ResolvedInitialPoolOptions.Add(Option);
			UsedClasses.Add(GlyphClass);
			++ThresholdIndex;
		}
	}

	RefreshInitialPoolUnlocks();

	const int32 DefaultCount = ResolvedInitialPoolOptions.FilterByPredicate(
		[](const FGlyphInitialPoolOption& Option) { return Option.UnlockResonance <= 0; }).Num();
	const int32 UnlockedCount = ResolvedInitialPoolOptions.FilterByPredicate(
		[](const FGlyphInitialPoolOption& Option) { return Option.bUnlocked; }).Num();
	UE_LOG(LogGlyph, Log, TEXT("Initial pool options built: Total=%d Default=%d Unlocked=%d"),
		ResolvedInitialPoolOptions.Num(), DefaultCount, UnlockedCount);

	if (ResolvedInitialPoolOptions.Num() < 4)
	{
		UE_LOG(LogGlyph, Warning, TEXT("Initial pool has only %d options; 4 starting glyphs may not be grantable (configure GlyphWeightPool or InitialPoolEntries)"),
			ResolvedInitialPoolOptions.Num());
	}
}

void AC_GameMode::RefreshInitialPoolUnlocks()
{
	//平衡规则：新刻印按「对应刻印自身残响」解锁（旧的总残响阈值规则废弃；不达标的旧解锁记录会回收）
	for (FGlyphInitialPoolOption& Option : ResolvedInitialPoolOptions)
	{
		if (Option.UnlockResonance <= 0)
		{
			Option.bUnlocked = true;
			continue;
		}

		const int32 Resonance = IsValid(MetaSave) ? MetaSave->GetResonance(Option.GlyphID) : 0;
		const bool bQualified = IsValid(MetaSave) && Resonance >= Option.UnlockResonance;

		if (bQualified && !MetaSave->UnlockedInitialPool.Contains(Option.GlyphID))
		{
			MetaSave->UnlockedInitialPool.Add(Option.GlyphID);
			UE_LOG(LogGlyph, Log, TEXT("Initial pool unlocked: ID=%s Resonance=%d/%d"),
				*Option.GlyphID.ToString(), Resonance, Option.UnlockResonance);
		}
		else if (!bQualified && IsValid(MetaSave) && MetaSave->UnlockedInitialPool.Contains(Option.GlyphID))
		{
			MetaSave->UnlockedInitialPool.Remove(Option.GlyphID);
			UE_LOG(LogGlyph, Log, TEXT("Initial pool relocked: ID=%s Resonance=%d/%d (old unlock record removed)"),
				*Option.GlyphID.ToString(), Resonance, Option.UnlockResonance);
		}

		Option.bUnlocked = bQualified;
	}
}

void AC_GameMode::AddResonance(FName GlyphID, int32 Amount)
{
	if (!IsValid(MetaSave))LoadMetaProgress();
	if (!IsValid(MetaSave) || !MetaSave->AddResonance(GlyphID, Amount))
	{
		UE_LOG(LogGlyph, Warning, TEXT("AddResonance rejected: ID=%s Amount=%d"), *GlyphID.ToString(), Amount);
		return;
	}

	UE_LOG(LogGlyph, Log, TEXT("Resonance added: ID=%s Amount=%d TotalResonance=%d"),
		*GlyphID.ToString(), Amount, MetaSave->GetTotalResonance());
	RefreshInitialPoolUnlocks();
}

int32 AC_GameMode::GetResonanceCount(FName GlyphID) const
{
	return IsValid(MetaSave) ? MetaSave->GetResonance(GlyphID) : 0;
}

int32 AC_GameMode::GetTotalResonance() const
{
	return IsValid(MetaSave) ? MetaSave->GetTotalResonance() : 0;
}

bool AC_GameMode::IsInitialPoolUnlocked(FName GlyphID) const
{
	const FGlyphInitialPoolOption* Option = ResolvedInitialPoolOptions.FindByPredicate(
		[GlyphID](const FGlyphInitialPoolOption& Entry) { return Entry.GlyphID == GlyphID; });
	if (!Option)return false;

	if (Option->UnlockResonance <= 0)return true;

	//平衡规则：新刻印按「对应刻印自身残响」解锁
	return GetResonanceCount(GlyphID) >= Option->UnlockResonance;
}

TArray<FGlyphInitialPoolOption> AC_GameMode::GetInitialPoolOptions() const
{
	return ResolvedInitialPoolOptions;
}

int32 AC_GameMode::GetMetaSaveVersion() const
{
	return IsValid(MetaSave) ? MetaSave->SaveVersion : 0;
}

bool AC_GameMode::AreHintsSeen() const
{
	return IsValid(MetaSave) && MetaSave->bHintsSeen;
}

void AC_GameMode::MarkHintsSeen()
{
	if (!IsValid(MetaSave))LoadMetaProgress();
	if (!IsValid(MetaSave))return;

	MetaSave->bHintsSeen = true;
	UE_LOG(LogGlyph, Log, TEXT("Hints marked seen (saved at next save point)"));
}

const TMap<FName, int32>& AC_GameMode::GetResonanceMap() const
{
	static const TMap<FName, int32> EmptyMap;
	return IsValid(MetaSave) ? MetaSave->Resonance : EmptyMap;
}

const TArray<FName>& AC_GameMode::GetUnlockedInitialPoolIDs() const
{
	static const TArray<FName> EmptyArray;
	return IsValid(MetaSave) ? MetaSave->UnlockedInitialPool : EmptyArray;
}

bool AC_GameMode::BeginInitialPoolSelection()
{
	if (bInitialPoolSelectionCompleted)
	{
		UE_LOG(LogGlyph, Verbose, TEXT("Initial pool selection already completed"));
		return false;
	}
	if (bInitialPoolSelectionActive)return true;

	if (ResolvedInitialPoolOptions.Num() == 0)
	{
		UE_LOG(LogGlyph, Warning, TEXT("Initial pool selection skipped: no options are available"));
		bInitialPoolSelectionCompleted = true;
		OnInitialPoolResolved.Broadcast();
		return false;
	}

	UC_GlyphInventoryComponent* Inventory = GetPlayerGlyphInventory();
	if (!IsValid(Inventory))
	{
		UE_LOG(LogGlyph, Warning, TEXT("Initial pool selection deferred: player inventory not found"));
		return false;
	}

	//D2-4：起手 4 枚由初始池发放；BP 中已有起手 AddGlyph 时给出明确告警
	if (Inventory->GetGlyphCount() > 0)
	{
		UE_LOG(LogGlyph, Warning, TEXT("Initial pool selection: player already owns %d glyphs; remove BP starting grants (expected empty inventory)"),
			Inventory->GetGlyphCount());
	}

	bInitialPoolSelectionActive = true;
	UE_LOG(LogGlyph, Log, TEXT("Initial pool selection started: Options=%d TotalResonance=%d Unlocked=%d"),
		ResolvedInitialPoolOptions.Num(), GetTotalResonance(),
		ResolvedInitialPoolOptions.FilterByPredicate(
			[](const FGlyphInitialPoolOption& Option) { return Option.bUnlocked; }).Num());
	return true;
}

bool AC_GameMode::ConfirmInitialGlyph(TSubclassOf<UC_GlyphBase> GlyphClass)
{
	if (!bInitialPoolSelectionActive)
	{
		UE_LOG(LogGlyph, Warning, TEXT("ConfirmInitialGlyph rejected: no active initial pool selection"));
		return false;
	}

	UClass* GlyphClassPtr = GlyphClass.Get();
	const UC_GlyphBase* DefaultObject = IsValid(GlyphClassPtr)
		? GlyphClassPtr->GetDefaultObject<UC_GlyphBase>()
		: nullptr;
	if (!IsValid(DefaultObject))
	{
		UE_LOG(LogGlyph, Warning, TEXT("ConfirmInitialGlyph rejected: invalid glyph class"));
		return false;
	}

	const FName GlyphID = DefaultObject->GetGlyphID();
	const bool bIsOption = ResolvedInitialPoolOptions.ContainsByPredicate(
		[GlyphID](const FGlyphInitialPoolOption& Option) { return Option.GlyphID == GlyphID; });
	if (!bIsOption)
	{
		UE_LOG(LogGlyph, Warning, TEXT("ConfirmInitialGlyph rejected: %s is not an initial pool option"),
			*GlyphID.ToString());
		return false;
	}
	if (!IsInitialPoolUnlocked(GlyphID))
	{
		UE_LOG(LogGlyph, Warning, TEXT("ConfirmInitialGlyph rejected: %s is locked"), *GlyphID.ToString());
		return false;
	}

	UC_GlyphInventoryComponent* Inventory = GetPlayerGlyphInventory();
	if (!IsValid(Inventory))
	{
		UE_LOG(LogGlyph, Warning, TEXT("ConfirmInitialGlyph rejected: player inventory not found"));
		return false;
	}

	GrantInitialGlyphs(GlyphClass);

	bInitialPoolSelectionActive = false;
	bInitialPoolSelectionCompleted = true;

	UE_LOG(LogGlyph, Log, TEXT("Initial pool resolved: Chosen=%s Inventory=%d/%d"),
		*GlyphID.ToString(), Inventory->GetGlyphCount(), UC_GlyphInventoryComponent::MaxGlyphInventorySize);
	OnInitialPoolResolved.Broadcast();
	return true;
}

bool AC_GameMode::ConfirmRandomInitialGlyph()
{
	if (!bInitialPoolSelectionActive)
	{
		UE_LOG(LogGlyph, Warning, TEXT("ConfirmRandomInitialGlyph rejected: no active initial pool selection"));
		return false;
	}

	TArray<TSubclassOf<UC_GlyphBase>> Available;
	for (const FGlyphInitialPoolOption& Option : ResolvedInitialPoolOptions)
	{
		if (Option.bUnlocked && IsValid(Option.GlyphClass.Get()))Available.Add(Option.GlyphClass);
	}
	if (Available.Num() == 0)
	{
		UE_LOG(LogGlyph, Warning, TEXT("ConfirmRandomInitialGlyph rejected: no unlocked options"));
		return false;
	}

	const int32 Index = RandomStream.RandRange(0, Available.Num() - 1);
	UE_LOG(LogGlyph, Log, TEXT("Initial pool random pick: Index=%d/%d Class=%s"),
		Index + 1, Available.Num(), *GetNameSafe(Available[Index].Get()));
	return ConfirmInitialGlyph(Available[Index]);
}

void AC_GameMode::GrantInitialGlyphs(TSubclassOf<UC_GlyphBase> ChosenClass)
{
	UC_GlyphInventoryComponent* Inventory = GetPlayerGlyphInventory();
	if (!IsValid(Inventory))return;

	//残响/掉落调整：起手只发所选 1 枚，不再附带随机 3 枚（其余刻印通过击杀小怪掉落获得）
	int32 GrantedCount = 0;
	if (IsValid(Inventory->AddGlyph(ChosenClass))) ++GrantedCount;

	UE_LOG(LogGlyph, Log, TEXT("Initial pool granted: Chosen=%s Count=%d Inventory=%d/%d"),
		*GetNameSafe(ChosenClass.Get()), GrantedCount, Inventory->GetGlyphCount(),
		UC_GlyphInventoryComponent::MaxGlyphInventorySize);
}

void AC_GameMode::SaveMetaProgress()
{
	if (!IsValid(MetaSave))LoadMetaProgress();
	if (!IsValid(MetaSave))return;

	MetaSave->SaveToSlot(MetaSaveSlotName);
}

void AC_GameMode::ClearMetaProgress()
{
	if (!IsValid(MetaSave))LoadMetaProgress();
	if (!IsValid(MetaSave))return;

	MetaSave->Resonance.Reset();
	MetaSave->UnlockedInitialPool.Reset();
	MetaSave->bHintsSeen = false;
	RefreshInitialPoolUnlocks();
	SaveMetaProgress();

	UE_LOG(LogGlyph, Log, TEXT("Meta progress cleared: Resonance=0 Unlocked=0 HintsSeen=false Slot=%s"), *MetaSaveSlotName);
}

int32 AC_GameMode::UnlockAllInitialPoolOptions()
{
	if (!IsValid(MetaSave))LoadMetaProgress();
	if (!IsValid(MetaSave))return 0;

	//平衡规则：解锁 = 对应刻印自身残响达标；调试命令把未达标刻印的残响直接补到阈值
	int32 NewlyUnlocked = 0;
	for (const FGlyphInitialPoolOption& Option : ResolvedInitialPoolOptions)
	{
		if (Option.UnlockResonance <= 0)continue;
		const int32 Current = MetaSave->GetResonance(Option.GlyphID);
		if (Current >= Option.UnlockResonance)continue;

		MetaSave->Resonance.FindOrAdd(Option.GlyphID) = Option.UnlockResonance;
		++NewlyUnlocked;
	}

	RefreshInitialPoolUnlocks();
	UE_LOG(LogGlyph, Log, TEXT("Initial pool unlock all: NewlyUnlocked=%d TotalUnlocked=%d TotalResonance=%d"),
		NewlyUnlocked, MetaSave->UnlockedInitialPool.Num(), MetaSave->GetTotalResonance());
	return NewlyUnlocked;
}

void AC_GameMode::StartFlow()
{
    if (CurrentPhase != EGamePhase::None && CurrentPhase != EGamePhase::StartScreen)
    {
        UE_LOG(LogGlyph, Warning, TEXT("StartFlow ignored: flow already running (Phase=%s, Layer=%d)"),
            *GetPhaseName(CurrentPhase), CurrentLayer);
        return;
    }

    CurrentLayer = 1;
    //流程控制：本轮开始前对元存档做快照，结算时用于计算“本轮残响收获/新解锁”
    CaptureRunBaseline();
    CacheSpawnPoints();
    SetPhase(EGamePhase::LayerStart);
}

bool AC_GameMode::EnterLoop()
{
    if (CurrentPhase != EGamePhase::StartScreen && CurrentPhase != EGamePhase::None)
    {
        UE_LOG(LogGlyph, Warning, TEXT("EnterLoop rejected: flow already running (Phase=%s, Layer=%d)"),
            *GetPhaseName(CurrentPhase), CurrentLayer);
        return false;
    }

    UE_LOG(LogGlyph, Log, TEXT("EnterLoop: %s -> StartFlow"), *GetPhaseName(CurrentPhase));
    StartFlow();
    return true;
}

float AC_GameMode::GetEquipRemainingSeconds() const
{
    return CurrentPhase == EGamePhase::Equip ? FMath::Max(0.f, EquipRemaining) : 0.f;
}

float AC_GameMode::GetBossSpawnRemainingSeconds() const
{
    if (CurrentPhase != EGamePhase::BossWave || !bBossSpawnPending)return 0.f;

    UWorld* World = GetWorld();
    if (!IsValid(World))return 0.f;

    const float Remaining = World->GetTimerManager().GetTimerRemaining(PhaseTimer);
    return Remaining > 0.f ? Remaining : 0.f;
}

void AC_GameMode::HandleInitialPoolResolved()
{
    //第 1 层 LayerStart 等待初始刻印选择：确认后进入 5s 装配窗口
    if (CurrentPhase == EGamePhase::LayerStart && CurrentLayer == 1)
    {
        UE_LOG(LogGlyph, Log, TEXT("Initial pool resolved: entering Equip (%.2fs)"), InitialEquipDuration);
        SetPhase(EGamePhase::Equip);
    }
}

void AC_GameMode::TickEquip()
{
    UWorld* World = GetWorld();
    if (!IsValid(World))return;

    //用世界时间差累计；暂停或打开刻印库面板时不扣时间（EquipLastTickTime 在进入 Equip 时初始化）
    const float Now = World->GetTimeSeconds();
    const float Delta = FMath::Max(0.f, Now - EquipLastTickTime);
    EquipLastTickTime = Now;
    if (Delta <= 0.f)return;

    if (UGameplayStatics::IsGamePaused(this))return;
    if (IsInventoryMenuOpen())return;

    EquipRemaining = FMath::Max(0.f, EquipRemaining - Delta);
    if (EquipRemaining <= 0.f)
    {
        UE_LOG(LogGlyph, Log, TEXT("Equip finished: starting MobWave (Layer=%d)"), CurrentLayer);
        SetPhase(EGamePhase::MobWave);
    }
}

bool AC_GameMode::IsInventoryMenuOpen() const
{
    const UWorld* World = GetWorld();
    if (!IsValid(World))return false;

    AC_PlayerCharacter* PlayerCharacter = Cast<AC_PlayerCharacter>(UGameplayStatics::GetPlayerPawn(World, 0));
    UC_UIComponent* UIComponent = IsValid(PlayerCharacter) ? PlayerCharacter->UIComponent.Get() : nullptr;
    return IsValid(UIComponent) && UIComponent->GetWidgetState();
}

void AC_GameMode::CaptureRunBaseline()
{
    RunSummary = FRunResultSummary();
    RunBaselineResonance.Reset();
    RunBaselineUnlockedPool.Reset();
    bRunResonanceConverted = false;

    if (IsValid(MetaSave))
    {
        RunBaselineResonance = MetaSave->Resonance;
        RunBaselineUnlockedPool = MetaSave->UnlockedInitialPool;
    }
}

void AC_GameMode::ConvertInventoryGlyphsToResonance()
{
    //残响规则：游戏结束时库存里的所有刻印转换为残响
    //普通刻印 1 枚 = +1；融合刻印 = 主源 + 副源各 +1（两枚源刻印仍是构成它的刻印）
    UC_GlyphInventoryComponent* Inventory = GetPlayerGlyphInventory();
    if (!IsValid(Inventory) || Inventory->GetGlyphCount() <= 0)
    {
        UE_LOG(LogGlyph, Log, TEXT("Run end: inventory has no glyphs to convert to resonance"));
        return;
    }

    TMap<FName, int32> Converted;
    for (int32 Index = 0; Index < Inventory->GetGlyphCount(); ++Index)
    {
        const UC_GlyphBase* Glyph = Inventory->GetGlyph(Index);
        if (!IsValid(Glyph))continue;

        if (const UC_FusedGlyph* Fused = Cast<UC_FusedGlyph>(Glyph))
        {
            if (IsValid(Fused->GetMainGlyph()))Converted.FindOrAdd(Fused->GetMainGlyph()->GetGlyphID())++;
            if (IsValid(Fused->GetSecondaryGlyph()))Converted.FindOrAdd(Fused->GetSecondaryGlyph()->GetGlyphID())++;
        }
        else
        {
            Converted.FindOrAdd(Glyph->GetGlyphID())++;
        }
    }

    TArray<FName> OrderedIDs;
    Converted.GetKeys(OrderedIDs);
    Algo::SortBy(OrderedIDs, [](const FName& ID) { return ID.ToString(); });

    FString ConvertLog;
    int32 TotalConverted = 0;
    for (const FName& GlyphID : OrderedIDs)
    {
        const int32 Count = Converted.FindRef(GlyphID);
        if (GlyphID.IsNone() || Count <= 0)continue;

        TotalConverted += Count;
        const FString Entry = FString::Printf(TEXT("%s x%d"), *GlyphID.ToString(), Count);
        ConvertLog += ConvertLog.IsEmpty() ? Entry : TEXT(", ") + Entry;
        AddResonance(GlyphID, Count);
    }

    UE_LOG(LogGlyph, Log, TEXT("Run end: converted %d inventory glyphs to resonance: [%s]"), TotalConverted, *ConvertLog);
}

bool AC_GameMode::SetCurrentLayer(int32 NewLayer)
{
    if (NewLayer < 1 || NewLayer > GetLayerCount())
    {
        UE_LOG(LogGlyph, Warning, TEXT("SetCurrentLayer rejected: %d (valid 1..%d)"), NewLayer, GetLayerCount());
        return false;
    }

    CurrentLayer = NewLayer;
    SyncGameState();
    UE_LOG(LogGlyph, Log, TEXT("CurrentLayer set: %d/%d (Phase=%s)"), CurrentLayer, GetLayerCount(), *GetPhaseName(CurrentPhase));
    return true;
}

void AC_GameMode::BuildRunSummary(bool bVictory)
{
    RunSummary = FRunResultSummary();
    RunSummary.bVictory = bVictory;
    RunSummary.LayerReached = CurrentLayer;
    RunSummary.LayerCount = GetLayerCount();

    if (!IsValid(MetaSave))return;

    for (const TPair<FName, int32>& Pair : MetaSave->Resonance)
    {
        const int32 Baseline = RunBaselineResonance.FindRef(Pair.Key);
        const int32 Gain = Pair.Value - Baseline;
        if (Gain <= 0)continue;

        FRunResonanceGain& Entry = RunSummary.ResonanceGains.AddDefaulted_GetRef();
        Entry.GlyphID = Pair.Key;
        Entry.Amount = Gain;
        RunSummary.TotalResonanceGained += Gain;
    }

    Algo::SortBy(RunSummary.ResonanceGains, [](const FRunResonanceGain& Gain)
    {
        return Gain.GlyphID.ToString();
    });

    for (const FName& UnlockedID : MetaSave->UnlockedInitialPool)
    {
        if (!RunBaselineUnlockedPool.Contains(UnlockedID))
        {
            RunSummary.NewlyUnlockedPoolIDs.Add(UnlockedID);
        }
    }

    RunSummary.TotalResonanceAfter = MetaSave->GetTotalResonance();
}

void AC_GameMode::CacheSpawnPoints()
{
    MobSpawnPoints.Reset();
    BossSpawnPoint.Reset();
    ArenaCenterPoint.Reset();

    UWorld* World = GetWorld();
    if (!IsValid(World))return;

    TArray<ATargetPoint*> FoundMobPoints;
    for (TActorIterator<ATargetPoint> It(World); It; ++It)
    {
        ATargetPoint* Point = *It;
        if (!IsValid(Point))continue;

        if (ArenaCenterTag != NAME_None && Point->Tags.Contains(ArenaCenterTag))
        {
            ArenaCenterPoint = Point;
        }
        else if (BossSpawnPointTag != NAME_None && Point->Tags.Contains(BossSpawnPointTag))
        {
            BossSpawnPoint = Point;
        }
        else if (MobSpawnPointTag != NAME_None && Point->Tags.Contains(MobSpawnPointTag))
        {
            FoundMobPoints.Add(Point);
        }
    }

    //按名称排序，保证多波/多层的点位分配稳定
    Algo::SortBy(FoundMobPoints, [](const ATargetPoint* Point)
    {
        return Point->GetName();
    });
    for (ATargetPoint* Point : FoundMobPoints)
    {
        MobSpawnPoints.Add(Point);
    }

    const ATargetPoint* Center = ArenaCenterPoint.Get();
    const ATargetPoint* BossPoint = BossSpawnPoint.Get();
    UE_LOG(LogGlyph, Log, TEXT("SpawnPoint cache: Center=%s(%s) Mob=%d Boss=%s(%s)"),
        *GetNameSafe(Center), Center ? *Center->GetActorLocation().ToCompactString() : TEXT("None"),
        MobSpawnPoints.Num(),
        *GetNameSafe(BossPoint), BossPoint ? *BossPoint->GetActorLocation().ToCompactString() : TEXT("None"));

    for (const TWeakObjectPtr<ATargetPoint>& Point : MobSpawnPoints)
    {
        if (const ATargetPoint* ValidPoint = Point.Get())
        {
            UE_LOG(LogGlyph, Verbose, TEXT("  MobSpawnPoint %s %s"),
                *ValidPoint->GetName(), *ValidPoint->GetActorLocation().ToCompactString());
        }
    }
}

bool AC_GameMode::SkipTransition()
{
    if (CurrentPhase != EGamePhase::BossTransition)
    {
        return false;
    }

    UE_LOG(LogGlyph, Log, TEXT("BossTransition skipped (Layer=%d)"), CurrentLayer);
    SetPhase(EGamePhase::BossWave);
    return true;
}

void AC_GameMode::ForcePhase(EGamePhase NewPhase)
{
    if (NewPhase == EGamePhase::None)
    {
        ClearPhaseTimer();
        CurrentPhase = EGamePhase::None;
        CurrentLayer = 1;
        ResetWaveTracking();
        SyncGameState();
        UE_LOG(LogGlyph, Log, TEXT("GamePhase: forced None (flow reset)"));
        return;
    }

    //强制重入小怪波时先清掉上一波跟踪，避免旧弱引用干扰
    if (NewPhase == EGamePhase::MobWave)
    {
        ResetWaveTracking();
    }

    //流程控制：调试直接跳 BossWave 时立即生成 Boss，不等 BossSpawnDelay
    bSkipBossSpawnDelayOnce = (NewPhase == EGamePhase::BossWave);
    SetPhase(NewPhase);
    bSkipBossSpawnDelayOnce = false;
}

void AC_GameMode::CompleteEpiphany()
{
    if (!bEpiphanyActive)return;

    //D2-3：层末顿悟进入 Fall；波次中顿悟只结束界面并恢复当前波次
    const bool bLayerEnd = bEpiphanyLayerEnd;
    bEpiphanyActive = false;
    bEpiphanyLayerEnd = false;

    UE_LOG(LogGlyph, Log, TEXT("Epiphany completed: LayerEnd=%s Phase=%s"),
        bLayerEnd ? TEXT("true") : TEXT("false"), *GetPhaseName(CurrentPhase));
    OnEpiphanyEnded.Broadcast();

    if (bLayerEnd && CurrentPhase == EGamePhase::Epiphany)
    {
        SetPhase(EGamePhase::Fall);
    }
}

void AC_GameMode::TriggerEpiphany(bool bLayerEnd)
{
    if (bEpiphanyActive)
    {
        UE_LOG(LogGlyph, Verbose, TEXT("Epiphany trigger ignored: already active (LayerEnd=%s)"),
            bLayerEnd ? TEXT("true") : TEXT("false"));
        return;
    }

    if (bLayerEnd)
    {
        bEpiphanyActive = true;
        bEpiphanyLayerEnd = true;
        SetPhase(EGamePhase::Epiphany);
        return;
    }

    //D2-3：波次中顿悟不改变阶段；pending 获取未解决时跳过（不可攒）
    UC_GlyphInventoryComponent* Inventory = GetPlayerGlyphInventory();
    if (IsValid(Inventory) && Inventory->HasPendingAcquisition())
    {
        UE_LOG(LogGlyph, Log, TEXT("Mid-wave epiphany skipped: pending acquisition is unresolved"));
        return;
    }

    if (!OnEpiphanyRequested.IsBound())
    {
        UE_LOG(LogGlyph, Log, TEXT("Mid-wave epiphany skipped: no epiphany UI listener bound"));
        return;
    }

    bEpiphanyActive = true;
    bEpiphanyLayerEnd = false;

    UE_LOG(LogGlyph, Log, TEXT("Epiphany triggered mid-wave (Layer=%d Phase=%s)"),
        CurrentLayer, *GetPhaseName(CurrentPhase));
    OnEpiphanyRequested.Broadcast(false);
}

void AC_GameMode::HandlePlayerDeath()
{
	if (CurrentPhase == EGamePhase::PlayerDeath || CurrentPhase == EGamePhase::Victory)
	{
		UE_LOG(LogGlyph, Verbose, TEXT("Player death ignored: Phase=%s"), *GetPhaseName(CurrentPhase));
		return;
	}

	UE_LOG(LogGlyph, Log, TEXT("Player death: Phase=%s Layer=%d"),
		*GetPhaseName(CurrentPhase), CurrentLayer);

	SetPhase(EGamePhase::PlayerDeath);

	//D2-4：本轮死亡保存元进度
	SaveMetaProgress();
}

void AC_GameMode::RequestRestart()
{
	if (CurrentPhase != EGamePhase::PlayerDeath && CurrentPhase != EGamePhase::Victory)
	{
		UE_LOG(LogGlyph, Warning, TEXT("Restart rejected: Phase=%s (only PlayerDeath/Victory can restart)"),
			*GetPhaseName(CurrentPhase));
		return;
	}

	if (bRestartRequested)return;
	bRestartRequested = true;

	const FString LevelName = UGameplayStatics::GetCurrentLevelName(this, true);
	if (LevelName.IsEmpty())
	{
		UE_LOG(LogGlyph, Error, TEXT("Restart failed: current level name is empty"));
		bRestartRequested = false;
		return;
	}

	//流程控制：结算界面处于暂停状态，重载前先解除；带 StartLoop=1 直接进入循环（跳过开始界面）
	UGameplayStatics::SetGamePaused(this, false);
	UE_LOG(LogGlyph, Log, TEXT("Restarting run: Level=%s (StartLoop=1)"), *LevelName);
	UGameplayStatics::OpenLevel(this, FName(*LevelName), true, TEXT("StartLoop=1"));
}

bool AC_GameMode::ReturnToStartScreen()
{
	if (CurrentPhase != EGamePhase::PlayerDeath && CurrentPhase != EGamePhase::Victory)
	{
		UE_LOG(LogGlyph, Warning, TEXT("ReturnToStartScreen rejected: Phase=%s (only PlayerDeath/Victory)"),
			*GetPhaseName(CurrentPhase));
		return false;
	}

	if (bRestartRequested)return false;
	bRestartRequested = true;

	const FString LevelName = UGameplayStatics::GetCurrentLevelName(this, true);
	if (LevelName.IsEmpty())
	{
		UE_LOG(LogGlyph, Error, TEXT("ReturnToStartScreen failed: current level name is empty"));
		bRestartRequested = false;
		return false;
	}

	//流程控制：重载当前关卡（不带 StartLoop）→ 新 GameMode 进入 StartScreen 开始界面
	UGameplayStatics::SetGamePaused(this, false);
	UE_LOG(LogGlyph, Log, TEXT("Returning to start screen: Level=%s"), *LevelName);
	UGameplayStatics::OpenLevel(this, FName(*LevelName));
	return true;
}

void AC_GameMode::SetForcedBossSize(EBossSize Size)
{
    bHasForcedBossSize = true;
    ForcedBossSize = Size;
    UE_LOG(LogGlyph, Log, TEXT("BossSize forced: %s"), *GetBossSizeName(Size));
}

void AC_GameMode::ClearForcedBossSize()
{
    bHasForcedBossSize = false;
    UE_LOG(LogGlyph, Log, TEXT("BossSize forced override cleared"));
}

void AC_GameMode::SetPhase(EGamePhase NewPhase)
{
    if (CurrentPhase == NewPhase)
    {
        return;
    }

    const EGamePhase OldPhase = CurrentPhase;
    CurrentPhase = NewPhase;
    ClearPhaseTimer();
    bBossSpawnPending = false;

    //流程控制：进入结算阶段前先生成本轮汇总，保证 UI 在 OnFlowChanged 广播时已能读到
    if (NewPhase == EGamePhase::PlayerDeath || NewPhase == EGamePhase::Victory)
    {
        //残响规则：游戏结束时先把库存里的所有刻印转换为残响（每局一次），再结算「残响收获」
        if (!bRunResonanceConverted)
        {
            bRunResonanceConverted = true;
            ConvertInventoryGlyphsToResonance();
        }
        BuildRunSummary(NewPhase == EGamePhase::Victory);
    }

    SyncGameState();

    UE_LOG(LogGlyph, Log, TEXT("GamePhase: %s -> %s (Layer %d/%d)"),
        *GetPhaseName(OldPhase), *GetPhaseName(NewPhase), CurrentLayer, GetLayerCount());

    BP_PhaseChanged(OldPhase, NewPhase, CurrentLayer);
    EnterPhase(NewPhase);
}

void AC_GameMode::EnterPhase(EGamePhase NewPhase)
{
    switch (NewPhase)
    {
    case EGamePhase::LayerStart:
        ResetWaveTracking();
        bWaveFinishedBroadcast = false;
        ApplyLayerEnvironment();
        //信息素为层内账户：进入新层时清空（每层从零开始累积；Boss 击杀也不计入）
        if (UWorld* LayerWorld = GetWorld())
        {
            if (AC_GameState* FlowGameState = Cast<AC_GameState>(LayerWorld->GetGameState()))
            {
                if (FlowGameState->GetPheromoneTotal() > 0.f)
                {
                    UE_LOG(LogGlyph, Log, TEXT("LayerStart: clearing leftover pheromone (Total=%.2f)"), FlowGameState->GetPheromoneTotal());
                    FlowGameState->ClearPheromone();
                }
            }
        }
        UE_LOG(LogGlyph, Log, TEXT("LayerStart: Layer=%d/%d"), CurrentLayer, GetLayerCount());
        //流程控制：第 1 层等待初始刻印选择，确认后由 HandleInitialPoolResolved 进入 Equip（5s 装配）
        if (CurrentLayer == 1 && !bInitialPoolSelectionCompleted)
        {
            UE_LOG(LogGlyph, Log, TEXT("LayerStart: waiting for initial pool selection"));
            break;
        }
        SchedulePhase(EGamePhase::MobWave, LayerStartDelay);
        break;

    case EGamePhase::Equip:
        if (InitialEquipDuration <= 0.f)
        {
            SetPhase(EGamePhase::MobWave);
            break;
        }
        if (UWorld* World = GetWorld())
        {
            EquipRemaining = InitialEquipDuration;
            EquipLastTickTime = World->GetTimeSeconds();
            World->GetTimerManager().SetTimer(PhaseTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
            {
                TickEquip();
            }), 0.05f, true);
            UE_LOG(LogGlyph, Log, TEXT("Equip: %.2fs to place glyphs (countdown pauses while inventory menu is open)"),
                InitialEquipDuration);
        }
        else
        {
            SetPhase(EGamePhase::MobWave);
        }
        break;

    case EGamePhase::MobWave:
        SpawnMobWave();
        break;

    case EGamePhase::BossTransition:
        UE_LOG(LogGlyph, Log, TEXT("BossTransition: %.2fs, skippable"), BossTransitionDuration);
        SchedulePhase(EGamePhase::BossWave, BossTransitionDuration);
        break;

    case EGamePhase::BossWave:
        AbsorbPheromoneForBoss();
        {
            //流程控制：视角转场结束后延迟 BossSpawnDelay 秒再生成 Boss（ForcePhase 调试可跳过）
            const bool bSkipDelay = bSkipBossSpawnDelayOnce;
            bSkipBossSpawnDelayOnce = false;
            if (BossSpawnDelay > 0.f && !bSkipDelay)
            {
                UWorld* World = GetWorld();
                if (IsValid(World))
                {
                    bBossSpawnPending = true;
                    UE_LOG(LogGlyph, Log, TEXT("BossWave: boss spawn delayed %.2fs (Layer=%d)"), BossSpawnDelay, CurrentLayer);
                    World->GetTimerManager().SetTimer(PhaseTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
                    {
                        bBossSpawnPending = false;
                        UE_LOG(LogGlyph, Log, TEXT("BossWave: boss spawn delay elapsed, spawning boss"));
                        SpawnBoss();
                    }), BossSpawnDelay, false);
                }
                else
                {
                    SpawnBoss();
                }
            }
            else
            {
                SpawnBoss();
            }
        }
        break;

    case EGamePhase::Epiphany:
        bEpiphanyActive = true;
        bEpiphanyLayerEnd = true;
        UE_LOG(LogGlyph, Log, TEXT("Epiphany: Layer=%d UI=%s Placeholder=%.2fs"),
            CurrentLayer, OnEpiphanyRequested.IsBound() ? TEXT("true") : TEXT("false"), EpiphanyPlaceholderDuration);

        if (OnEpiphanyRequested.IsBound())
        {
            OnEpiphanyRequested.Broadcast(true);
        }
        else if (EpiphanyPlaceholderDuration > 0.f)
        {
            UWorld* World = GetWorld();
            if (IsValid(World))
            {
                World->GetTimerManager().SetTimer(PhaseTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
                {
                    CompleteEpiphany();
                }), EpiphanyPlaceholderDuration, false);
            }
        }
        else
        {
            //无 UI 且无占位时长：直接结束，避免流程卡死
            CompleteEpiphany();
        }
        break;

    case EGamePhase::Fall:
        UE_LOG(LogGlyph, Log, TEXT("Fall: Layer=%d/%d"), CurrentLayer, GetLayerCount());
        {
            UWorld* World = GetWorld();
            if (!IsValid(World)) break;

            World->GetTimerManager().SetTimer(PhaseTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
            {
                if (CurrentLayer >= GetLayerCount())
                {
                    SetPhase(EGamePhase::Victory);
                }
                else
                {
                    ++CurrentLayer;
                    SetPhase(EGamePhase::LayerStart);
                }
            }), FMath::Max(0.f, FallDuration), false);
        }
        break;

    case EGamePhase::Victory:
        UE_LOG(LogGlyph, Log, TEXT("Victory: Layer=%d/%d"), CurrentLayer, GetLayerCount());
        //D2-4：本轮胜利保存元进度
        SaveMetaProgress();
        break;

    case EGamePhase::PlayerDeath:
        UE_LOG(LogGlyph, Log, TEXT("PlayerDeath: waiting for result screen input (Layer=%d, ResonanceGained=%d, NewUnlocks=%d)"),
            CurrentLayer, RunSummary.TotalResonanceGained, RunSummary.NewlyUnlockedPoolIDs.Num());
        break;

    default:
        break;
    }
}

void AC_GameMode::ClearPhaseTimer()
{
    UWorld* World = GetWorld();
    if (!IsValid(World))return;

    World->GetTimerManager().ClearTimer(PhaseTimer);
}

void AC_GameMode::SchedulePhase(EGamePhase NextPhase, float Delay)
{
    if (Delay <= 0.f)
    {
        SetPhase(NextPhase);
        return;
    }

    UWorld* World = GetWorld();
    if (!IsValid(World))return;

    World->GetTimerManager().SetTimer(PhaseTimer, FTimerDelegate::CreateWeakLambda(this, [this, NextPhase]()
    {
        SetPhase(NextPhase);
    }), Delay, false);
}

void AC_GameMode::ResetWaveTracking()
{
    WaveEnemies.Reset();
    BossEnemy.Reset();
    WaveSpawnedCount = 0;
}

void AC_GameMode::SpawnMobWave()
{
    ResetWaveTracking();
    bWaveFinishedBroadcast = false;

    const FLayerConfig* Config = GetLayerConfig();
    if (!Config)
    {
        UE_LOG(LogGlyph, Error, TEXT("MobWave: no LayerConfig for layer %d; advancing to BossTransition"), CurrentLayer);
        SetPhase(EGamePhase::BossTransition);
        return;
    }

    FlowOrigin = GetFlowOrigin();

    const int32 MobCount = FMath::Max(0, Config->MobCount);
    bool bWarnedInvalidMob = false;

    for (int32 Index = 0; Index < MobCount; ++Index)
    {
        TSubclassOf<AC_EnemyBase> MobClass = PickMobClass(*Config);
        if (!IsValid(MobClass.Get()))
        {
            if (!bWarnedInvalidMob)
            {
                UE_LOG(LogGlyph, Warning, TEXT("MobWave: layer %d has no valid MobWeight entry; remaining mobs skipped"), CurrentLayer);
                bWarnedInvalidMob = true;
            }
            break;
        }

        const FVector Location = GetMobSpawnLocation(Index, MobCount);

        AC_EnemyBase* Mob = SpawnFlowEnemy(MobClass, Location);
        if (!IsValid(Mob))continue;

        if (AC_GlyphMonsterCharacter* GlyphMonster = Cast<AC_GlyphMonsterCharacter>(Mob))
        {
            const int32 GlyphCount = RollMobGlyphLevel();
            if (GlyphCount > 0)
            {
                if (GlyphWeightPool.Num() > 0)
                {
                    GlyphMonster->GiveGlyph(GlyphCount, GlyphWeightPool);
                }
                else
                {
                    UE_LOG(LogGlyph, Warning, TEXT("MobWave: GlyphWeightPool is empty; %s spawned without glyphs"), *GetNameSafe(Mob));
                }
            }
        }

        //GiveGlyph/BP_BeginInit 已结算基础生命，再应用层倍率
        Mob->ApplyHealthScale(Config->MobHealthScale);

        WaveEnemies.Add(Mob);
        ++WaveSpawnedCount;
    }

    UE_LOG(LogGlyph, Log, TEXT("MobWave spawned: %d/%d (Layer=%d)"), WaveSpawnedCount, MobCount, CurrentLayer);

    if (WaveSpawnedCount <= 0)
    {
        UE_LOG(LogGlyph, Error, TEXT("MobWave spawned no enemies; advancing to BossTransition"));
        SetPhase(EGamePhase::BossTransition);
        return;
    }

    //生成过程中若已被清空，立即进入转场
    if (GetAliveWaveEnemyCount() == 0)
    {
        HandleMobWaveCleared();
    }
}

void AC_GameMode::SpawnBoss()
{
    BossEnemy.Reset();

    if (!IsValid(BossClass.Get()))
    {
        UE_LOG(LogGlyph, Error, TEXT("BossWave: BossClass is not configured; advancing to Epiphany"));
        SetPhase(EGamePhase::Epiphany);
        return;
    }

    FlowOrigin = GetFlowOrigin();
    const FLayerConfig* Config = GetLayerConfig();

    //D1-4：体型——调试强制优先，否则按层配置权重；全 0 回退小型
    EBossSize BossSize = EBossSize::Small;
    if (bHasForcedBossSize)
    {
        BossSize = ForcedBossSize;
    }
    else if (Config)
    {
        const FBossSizeWeights& Weights = Config->BossSizeWeights;
        const float SizeWeights[] = {
            FMath::Max(0.f, Weights.Small),
            FMath::Max(0.f, Weights.Medium),
            FMath::Max(0.f, Weights.Large),
            FMath::Max(0.f, Weights.Giant)
        };
        const float TotalSizeWeight = SizeWeights[0] + SizeWeights[1] + SizeWeights[2] + SizeWeights[3];

        if (TotalSizeWeight <= 0.f)
        {
            UE_LOG(LogGlyph, Warning, TEXT("BossWave: layer %d BossSizeWeights has no positive entry; using Small"), CurrentLayer);
        }
        else
        {
            const float Roll = RandomStream.FRandRange(0.f, TotalSizeWeight);
            float Accumulated = 0.f;
            int32 LastPositiveIndex = 0;
            bool bSizePicked = false;

            for (int32 Index = 0; Index < 4; ++Index)
            {
                if (SizeWeights[Index] <= 0.f)continue;

                LastPositiveIndex = Index;
                Accumulated += SizeWeights[Index];
                if (Roll <= Accumulated)
                {
                    BossSize = static_cast<EBossSize>(Index);
                    bSizePicked = true;
                    break;
                }
            }

            //浮点误差兜底：落到最后一个有效体型
            if (!bSizePicked)BossSize = static_cast<EBossSize>(LastPositiveIndex);
        }
    }
    else
    {
        UE_LOG(LogGlyph, Warning, TEXT("BossWave: no LayerConfig for layer %d; using Small boss and default health scale"), CurrentLayer);
    }

    //D1-4：功能槽按体型与概率开放，填充优先级为普攻 > 技能 > 位移
    TArray<EGlyphType> SlotTypes;
    switch (BossSize)
    {
    case EBossSize::Small:
        SlotTypes.Add(EGlyphType::AttackBase);
        if (RandomStream.FRand() < 0.5f)SlotTypes.Add(EGlyphType::SkillBase);
        break;

    case EBossSize::Medium:
    case EBossSize::Large:
        SlotTypes.Add(EGlyphType::AttackBase);
        SlotTypes.Add(EGlyphType::SkillBase);
        if (RandomStream.FRand() < 0.5f)SlotTypes.Add(EGlyphType::MoveBase);
        break;

    case EBossSize::Giant:
        SlotTypes.Add(EGlyphType::AttackBase);
        SlotTypes.Add(EGlyphType::SkillBase);
        SlotTypes.Add(EGlyphType::MoveBase);
        break;

    default:
        break;
    }

    //D1-4：变位槽与功能槽同池抽取；仅层配置允许且大型/巨型时开放 1 个
    const bool bVariantAllowed = Config
        && Config->bEnableVariantSlot
        && (BossSize == EBossSize::Large || BossSize == EBossSize::Giant);
    if (bVariantAllowed)
    {
        //普攻必开，变位槽固定给最高优先级功能槽
        SlotTypes.Add(EGlyphType::AttackVariant);
    }

    //D1-4：同池无放回抽取；元素对应信息素 >0 的刻印权重 ×倍率
    TMap<TSubclassOf<UC_GlyphBase>, float> DrawPool;
    for (const TPair<TSubclassOf<UC_GlyphBase>, float>& Pair : GlyphWeightPool)
    {
        if (!IsValid(Pair.Key.Get()) || Pair.Value <= 0.f)continue;

        float Weight = Pair.Value;
        const UC_GlyphBase* GlyphDefault = Pair.Key->GetDefaultObject<UC_GlyphBase>();
        if (IsValid(GlyphDefault)
            && GlyphDefault->GlyphAttribute != EGlyphAttribute::None
            && AbsorbedPheromone.GetAmount(GlyphDefault->GlyphAttribute) > 0.f)
        {
            Weight *= FMath::Max(1.f, BossSameElementWeightMultiplier);
        }

        DrawPool.Add(Pair.Key, Weight);
    }

    if (DrawPool.Num() == 0)
    {
        UE_LOG(LogGlyph, Warning, TEXT("BossWave: GlyphWeightPool has no valid entry; boss spawns without glyphs"));
    }
    else
    {
        FString WeightLog;
        for (const TPair<TSubclassOf<UC_GlyphBase>, float>& Pair : DrawPool)
        {
            const UC_GlyphBase* GlyphDefault = IsValid(Pair.Key.Get()) ? Pair.Key->GetDefaultObject<UC_GlyphBase>() : nullptr;
            const FString GlyphID = IsValid(GlyphDefault) ? GlyphDefault->GetGlyphID().ToString() : TEXT("Invalid");
            const FString Entry = FString::Printf(TEXT("%s:%.0f"), *GlyphID, Pair.Value);
            WeightLog += WeightLog.IsEmpty() ? Entry : TEXT(", ") + Entry;
        }
        UE_LOG(LogGlyph, Log, TEXT("Boss draw pool (same-element x%.1f): [%s]"),
            FMath::Max(1.f, BossSameElementWeightMultiplier), *WeightLog);
    }

    const int32 BossGlyphLevelValue = FMath::Clamp(1 + CurrentLayer / 2, 1, 3);
    TArray<FGlyphSlotAssignment> Assignments;
    Assignments.Reserve(SlotTypes.Num());
    int32 BossAffixCount = 0;

    for (EGlyphType SlotType : SlotTypes)
    {
        //放置槽加权：玩家用某刻印在「此槽位+位格」造成击杀越多，Boss 该槽抽到该刻印的权重越高
        //（例：连烽在普攻变位击杀 N 次 → Boss 的普攻变位抽到连烽权重 ×(1 + 0.5×N)）
        TMap<TSubclassOf<UC_GlyphBase>, float> SlotDrawPool;
        FString SlotBoostLog;
        for (const TPair<TSubclassOf<UC_GlyphBase>, float>& Pair : DrawPool)
        {
            if (!IsValid(Pair.Key.Get()) || Pair.Value <= 0.f)continue;

            const UC_GlyphBase* GlyphDefault = Pair.Key->GetDefaultObject<UC_GlyphBase>();
            const FName GlyphID = IsValid(GlyphDefault) ? GlyphDefault->GetGlyphID() : FName();
            const int32 SlotKills = AbsorbedPheromone.GetKillCount(SlotType, GlyphID);
            const float SlotWeight = Pair.Value * (1.f + FMath::Max(0.f, BossSlotKillWeightPerKill) * SlotKills);
            SlotDrawPool.Add(Pair.Key, SlotWeight);

            if (SlotKills > 0)
            {
                const FString Entry = FString::Printf(TEXT("%s x%d(%.2f->%.2f)"), *GlyphID.ToString(), SlotKills, Pair.Value, SlotWeight);
                SlotBoostLog += SlotBoostLog.IsEmpty() ? Entry : TEXT(", ") + Entry;
            }
        }
        if (!SlotBoostLog.IsEmpty())
        {
            UE_LOG(LogGlyph, Log, TEXT("Boss slot boost: Slot=%s [%s]"), *GetPlacementSlotName(SlotType), *SlotBoostLog);
        }

        TSubclassOf<UC_GlyphBase> GlyphClass = DrawWeightedGlyph(SlotDrawPool, RandomStream);
        if (!IsValid(GlyphClass.Get()))
        {
            UE_LOG(LogGlyph, Warning, TEXT("BossWave: draw pool exhausted before slot %d; remaining slots left empty"),
                static_cast<int32>(SlotType));
            break;
        }

        //同池无放回：从基础池移除已抽中的刻印
        const float BaseWeight = DrawPool.FindRef(GlyphClass);
        DrawPool.Remove(GlyphClass);

        const UC_GlyphBase* ChosenDefault = GlyphClass->GetDefaultObject<UC_GlyphBase>();
        const FName ChosenID = IsValid(ChosenDefault) ? ChosenDefault->GetGlyphID() : FName();
        const int32 ChosenSlotKills = AbsorbedPheromone.GetKillCount(SlotType, ChosenID);
        const float ChosenWeight = BaseWeight * (1.f + FMath::Max(0.f, BossSlotKillWeightPerKill) * ChosenSlotKills);
        UE_LOG(LogGlyph, Log, TEXT("Boss slot draw: Slot=%s Glyph=%s SlotKills=%d BaseWeight=%.2f BoostedWeight=%.2f"),
            *GetPlacementSlotName(SlotType), *ChosenID.ToString(), ChosenSlotKills, BaseWeight, ChosenWeight);

        FGlyphSlotAssignment& Assignment = Assignments.AddDefaulted_GetRef();
        Assignment.GlyphClass = GlyphClass;
        Assignment.SlotType = SlotType;
        Assignment.Level = BossGlyphLevelValue;

        //D3：Boss 刻印按当前层 Tier 滚 1 条词条（与玩家掉落同池）
        FGlyphAffix BossAffix;
        if (RollGlyphAffix(AffixTable, CurrentLayer, RandomStream, BossAffix))
        {
            Assignment.Affixes.Add(BossAffix);
            ++BossAffixCount;
        }
    }

    //D1-8：优先使用地图 Boss 生成点；未配置时回退原点 + 偏移
    const ATargetPoint* BossSpawn = BossSpawnPoint.Get();
    const FVector BossLocation = IsValid(BossSpawn)
        ? BossSpawn->GetActorLocation()
        : FlowOrigin + BossSpawnOffset;
    AC_EnemyBase* Boss = SpawnFlowEnemy(BossClass, BossLocation);
    if (!IsValid(Boss))
    {
        UE_LOG(LogGlyph, Error, TEXT("BossWave: failed to spawn boss; advancing to Epiphany"));
        SetPhase(EGamePhase::Epiphany);
        return;
    }

    if (AC_GlyphMonsterCharacter* BossMonster = Cast<AC_GlyphMonsterCharacter>(Boss))
    {
        BossMonster->ApplyBossConfiguration(BossSize, Assignments);
    }
    else
    {
        UE_LOG(LogGlyph, Warning, TEXT("BossWave: %s is not a GlyphMonster; glyph configuration skipped"), *GetNameSafe(Boss));
    }

    //GiveGlyph/BP_BeginInit 已结算基础生命，再应用层倍率 × 体型倍率
    const float LayerHealthScale = Config ? Config->BossHealthScale : 1.f;
    const float SizeHealthMultiplier = GetBossSizeHealthMultiplier(BossSize);
    Boss->ApplyHealthScale(LayerHealthScale * SizeHealthMultiplier);
    ApplyBossResistances(Boss);

    //D3：Boss 颜色光按主导信息素元素映射；总量为 0 时保持白色
    EGlyphAttribute DominantElement = EGlyphAttribute::None;
    float MaxPheromone = 0.f;
    const EGlyphAttribute Elements[] = {
        EGlyphAttribute::Fire, EGlyphAttribute::Water, EGlyphAttribute::Wind, EGlyphAttribute::Soil
    };
    for (EGlyphAttribute Element : Elements)
    {
        const float Amount = AbsorbedPheromone.GetAmount(Element);
        if (Amount > MaxPheromone)
        {
            MaxPheromone = Amount;
            DominantElement = Element;
        }
    }
    if (DominantElement != EGlyphAttribute::None)
    {
        if (AC_GlyphMonsterCharacter* BossMonster = Cast<AC_GlyphMonsterCharacter>(Boss))
        {
            BossMonster->SetBossVisualTint(GetElementColor(DominantElement));
        }
    }

    BossEnemy = Boss;
    LastBossSize = BossSize;

    UE_LOG(LogGlyph, Log, TEXT("BossWave spawned: %s (Layer=%d Size=%s Slots=%d GlyphLevel=%d Affixes=%d Dominant=%s LayerHealth=%.2f SizeHealth=%.2f)"),
        *GetNameSafe(Boss), CurrentLayer, *GetBossSizeName(BossSize), Assignments.Num(),
        BossGlyphLevelValue, BossAffixCount, *GetAttributeName(DominantElement),
        LayerHealthScale, SizeHealthMultiplier);
}

AC_EnemyBase* AC_GameMode::SpawnFlowEnemy(TSubclassOf<AC_EnemyBase> EnemyClass, FVector Location)
{
    UWorld* World = GetWorld();
    if (!IsValid(World) || !IsValid(EnemyClass.Get()))
    {
        UE_LOG(LogGlyph, Warning, TEXT("SpawnFlowEnemy rejected: world or class invalid (Class=%s)"),
            *GetNameSafe(EnemyClass.Get()));
        return nullptr;
    }

    FActorSpawnParameters SpawnParameters;
    //D1-2：生成点被占用时自动调整，避免固定点碰撞导致整波生成失败
    SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

    AC_EnemyBase* Enemy = World->SpawnActor<AC_EnemyBase>(EnemyClass, Location, FRotator::ZeroRotator, SpawnParameters);
    if (!IsValid(Enemy))
    {
        UE_LOG(LogGlyph, Warning, TEXT("SpawnFlowEnemy failed: Class=%s Location=%s"),
            *GetNameSafe(EnemyClass.Get()), *Location.ToCompactString());
        return nullptr;
    }

    Enemys.AddUnique(MakeWeakObjectPtr<AC_EnemyBase>(Enemy));

    UE_LOG(LogGlyph, Log, TEXT("FlowEnemy spawned: %s Class=%s Location=%s registered=%d"),
        *GetNameSafe(Enemy), *GetNameSafe(EnemyClass.Get()), *Location.ToCompactString(), GetEnemyCount());

    return Enemy;
}

void AC_GameMode::ApplyBossResistances(AC_EnemyBase* Boss) const
{
    if (!IsValid(Boss))return;

    constexpr float MaxBossResistance = 0.6f;
    const float TotalPheromone = AbsorbedPheromone.TotalAmount;
    const EGlyphAttribute Elements[] = {
        EGlyphAttribute::Fire, EGlyphAttribute::Water, EGlyphAttribute::Wind, EGlyphAttribute::Soil
    };

    FString ResistanceLog;
    for (EGlyphAttribute Element : Elements)
    {
        const float Amount = AbsorbedPheromone.GetAmount(Element);
        const float Resistance = TotalPheromone > 0.f ? (Amount / TotalPheromone) * MaxBossResistance : 0.f;
        Boss->SetElementalResistance(Element, Resistance);

        const FString Entry = FString::Printf(TEXT("%s=%.3f"), *GetAttributeName(Element), Resistance);
        ResistanceLog += ResistanceLog.IsEmpty() ? Entry : TEXT(", ") + Entry;

        UE_LOG(LogGlyph, Log, TEXT("Boss resistance %s: %.3f (pheromone %.2f/%.2f)"),
            *GetAttributeName(Element), Resistance, Amount, TotalPheromone);
    }

    UE_LOG(LogGlyph, Log, TEXT("Boss resistances applied to %s: [%s]"), *GetNameSafe(Boss), *ResistanceLog);
}

TSubclassOf<AC_EnemyBase> AC_GameMode::PickMobClass(const FLayerConfig& Config)
{
    float TotalWeight = 0.f;
    for (const TPair<TSubclassOf<AC_EnemyBase>, float>& Pair : Config.MobWeight)
    {
        if (IsValid(Pair.Key.Get()) && Pair.Value > 0.f)
        {
            TotalWeight += Pair.Value;
        }
    }
    if (TotalWeight <= 0.f)return nullptr;

    const float Roll = RandomStream.FRandRange(0.f, TotalWeight);
    float Accumulated = 0.f;
    TSubclassOf<AC_EnemyBase> LastValid = nullptr;

    for (const TPair<TSubclassOf<AC_EnemyBase>, float>& Pair : Config.MobWeight)
    {
        if (!IsValid(Pair.Key.Get()) || Pair.Value <= 0.f)continue;

        LastValid = Pair.Key;
        Accumulated += Pair.Value;
        if (Roll <= Accumulated)
        {
            return Pair.Key;
        }
    }

    return LastValid;
}

int32 AC_GameMode::RollMobGlyphLevel()
{
    float TotalWeight = 0.f;
    for (float Weight : MobGlyphLevelWeights)
    {
        if (Weight > 0.f)TotalWeight += Weight;
    }
    if (TotalWeight <= 0.f)return 0;

    const float Roll = RandomStream.FRandRange(0.f, TotalWeight);
    float Accumulated = 0.f;

    for (int32 Index = 0; Index < MobGlyphLevelWeights.Num(); ++Index)
    {
        const float Weight = FMath::Max(0.f, MobGlyphLevelWeights[Index]);
        if (Weight <= 0.f)continue;

        Accumulated += Weight;
        if (Roll <= Accumulated)
        {
            return Index + 1;
        }
    }

    return MobGlyphLevelWeights.Num();
}

void AC_GameMode::TryRollMobDrop()
{
    //D2-2：只有小怪波击杀掉落；Boss 走顿悟（D2-3）
    if (CurrentPhase != EGamePhase::MobWave)return;
    if (MobGlyphDropChance <= 0.f)return;

    const float Roll = RandomStream.FRand();
    if (Roll >= MobGlyphDropChance)
    {
        UE_LOG(LogGlyph, Verbose, TEXT("Mob drop roll: %.3f >= %.2f (no drop, Layer=%d)"),
            Roll, MobGlyphDropChance, CurrentLayer);
        return;
    }

    TSubclassOf<UC_GlyphBase> DropClass = PickDropGlyphClass();
    if (!IsValid(DropClass.Get()))
    {
        UE_LOG(LogGlyph, Warning, TEXT("Mob drop skipped: no valid glyph class in GlyphWeightPool"));
        return;
    }

    UE_LOG(LogGlyph, Log, TEXT("Mob drop roll: %.3f < %.2f -> %s (Layer=%d)"),
        Roll, MobGlyphDropChance, *GetNameSafe(DropClass.Get()), CurrentLayer);

    GrantPlayerGlyphDrop(DropClass, 1);
}

void AC_GameMode::TryRollMobEpiphany()
{
    //D2-3：小怪波击杀 5% 触发；触发即用，不攒
    if (CurrentPhase != EGamePhase::MobWave)return;
    if (MobEpiphanyChance <= 0.f)return;

    const float Roll = RandomStream.FRand();
    if (Roll >= MobEpiphanyChance)
    {
        UE_LOG(LogGlyph, Verbose, TEXT("Mob epiphany roll: %.3f >= %.2f (no epiphany, Layer=%d)"),
            Roll, MobEpiphanyChance, CurrentLayer);
        return;
    }

    UE_LOG(LogGlyph, Log, TEXT("Mob epiphany roll: %.3f < %.2f (Layer=%d)"),
        Roll, MobEpiphanyChance, CurrentLayer);
    TriggerEpiphany(false);
}

TSubclassOf<UC_GlyphBase> AC_GameMode::PickDropGlyphClass()
{
    //D2-2：掉落不消耗权重池；类型权重与 Boss 抽取一致
    float TotalWeight = 0.f;
    for (const TPair<TSubclassOf<UC_GlyphBase>, float>& Pair : GlyphWeightPool)
    {
        if (IsValid(Pair.Key.Get()) && Pair.Value > 0.f)TotalWeight += Pair.Value;
    }
    if (TotalWeight <= 0.f)return nullptr;

    const float Roll = RandomStream.FRandRange(0.f, TotalWeight);
    float Accumulated = 0.f;
    TSubclassOf<UC_GlyphBase> LastValid = nullptr;

    for (const TPair<TSubclassOf<UC_GlyphBase>, float>& Pair : GlyphWeightPool)
    {
        if (!IsValid(Pair.Key.Get()) || Pair.Value <= 0.f)continue;

        LastValid = Pair.Key;
        Accumulated += Pair.Value;
        if (Roll <= Accumulated)return Pair.Key;
    }

    return LastValid;
}

FVector AC_GameMode::GetFlowOrigin() const
{
    UWorld* World = GetWorld();
    if (!IsValid(World))return FVector::ZeroVector;

    //D1-8：优先固定竞技场中心，避免原点随玩家移动
    if (const ATargetPoint* Center = ArenaCenterPoint.Get())
    {
        return Center->GetActorLocation();
    }

    for (TActorIterator<APlayerStart> It(World); It; ++It)
    {
        if (IsValid(*It))return It->GetActorLocation();
    }

    if (APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(World, 0))
    {
        return PlayerPawn->GetActorLocation();
    }

    UE_LOG(LogGlyph, Warning, TEXT("GetFlowOrigin: no arena center, PlayerStart or player pawn found; using world origin"));
    return FVector::ZeroVector;
}

FVector AC_GameMode::GetMobSpawnLocation(int32 Index, int32 MobCount) const
{
    //D1-8：优先使用地图生成点；点数不足时循环复用
    if (MobSpawnPoints.Num() > 0)
    {
        const ATargetPoint* SpawnPoint = MobSpawnPoints[Index % MobSpawnPoints.Num()].Get();
        if (IsValid(SpawnPoint))return SpawnPoint->GetActorLocation();
    }

    const float AngleDegrees = 360.f * static_cast<float>(Index) / static_cast<float>(FMath::Max(1, MobCount));
    const FVector Offset = FRotator(0.f, AngleDegrees, 0.f).Vector() * MobSpawnRingRadius;
    FVector Location = FlowOrigin + Offset;
    Location.Z = FlowOrigin.Z + MobSpawnHeightOffset;
    return Location;
}

const FLayerConfig* AC_GameMode::GetLayerConfig() const
{
    const int32 Index = CurrentLayer - 1;
    return LayerConfigs.IsValidIndex(Index) ? &LayerConfigs[Index] : nullptr;
}

void AC_GameMode::ApplyLayerEnvironment()
{
    const FLayerConfig* Config = GetLayerConfig();
    if (!Config)return;

    UWorld* World = GetWorld();
    if (!IsValid(World))return;

    if (Config->bOverrideDirectionalLight)
    {
        for (TActorIterator<ADirectionalLight> It(World); It; ++It)
        {
            if (ULightComponent* LightComponent = It->GetLightComponent())
            {
                LightComponent->SetIntensity(FMath::Max(0.f, Config->DirectionalLightIntensity));
                LightComponent->SetLightColor(Config->DirectionalLightColor);
            }
        }

        UE_LOG(LogGlyph, Log, TEXT("Layer environment: Layer=%d LightColor=%s Intensity=%.2f"),
            CurrentLayer, *Config->DirectionalLightColor.ToString(), Config->DirectionalLightIntensity);
    }

    if (Config->bOverrideFog)
    {
        for (TActorIterator<AExponentialHeightFog> It(World); It; ++It)
        {
            if (UExponentialHeightFogComponent* FogComponent = It->FindComponentByClass<UExponentialHeightFogComponent>())
            {
                FogComponent->SetFogDensity(FMath::Max(0.f, Config->FogDensity));
                FogComponent->SetFogInscatteringColor(Config->FogColor);
            }
        }

        UE_LOG(LogGlyph, Log, TEXT("Layer environment: Layer=%d FogColor=%s Density=%.4f"),
            CurrentLayer, *Config->FogColor.ToString(), Config->FogDensity);
    }

    ApplyAnomaly(Config->AnomalyType);
}

void AC_GameMode::ApplyAnomalyForDebug(FName AnomalyType)
{
    UE_LOG(LogGlyph, Log, TEXT("Anomaly debug request: %s"), *AnomalyType.ToString());
    ApplyAnomaly(AnomalyType);
}

void AC_GameMode::ApplyAnomaly(const FName& AnomalyType)
{
    //每层最多一个异象；进入无异常层时清理上一个
    if (IsValid(AnomalyVolume))
    {
        AnomalyVolume->Destroy();
        AnomalyVolume = nullptr;
    }

    if (AnomalyType.IsNone() || AnomalyType == FName(TEXT("None")))return;

    UWorld* World = GetWorld();
    if (!IsValid(World))return;

    if (!AnomalyType.ToString().Equals(TEXT("Dusk"), ESearchCase::IgnoreCase))
    {
        UE_LOG(LogGlyph, Warning, TEXT("Anomaly '%s' is not implemented; supported: Dusk"), *AnomalyType.ToString());
        return;
    }

    FActorSpawnParameters SpawnParameters;
    SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    APostProcessVolume* Volume = World->SpawnActor<APostProcessVolume>(
        APostProcessVolume::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SpawnParameters);
    if (!IsValid(Volume))
    {
        UE_LOG(LogGlyph, Error, TEXT("Anomaly '%s': failed to spawn post-process volume"), *AnomalyType.ToString());
        return;
    }

    Volume->bUnbound = true;
    Volume->BlendWeight = 1.f;
    Volume->Settings.bOverride_ColorSaturation = true;
    Volume->Settings.ColorSaturation = FVector4(0.55f, 0.55f, 0.55f, 1.f);
    Volume->Settings.bOverride_ColorGain = true;
    Volume->Settings.ColorGain = FVector4(1.1f, 0.85f, 1.2f, 1.f);
    Volume->Settings.bOverride_VignetteIntensity = true;
    Volume->Settings.VignetteIntensity = 0.6f;

    AnomalyVolume = Volume;
    UE_LOG(LogGlyph, Log, TEXT("Anomaly applied: Type=%s (unbound post-process)"), *AnomalyType.ToString());
}

int32 AC_GameMode::GetLayerCount() const
{
    return FMath::Max(1, LayerConfigs.Num());
}

int32 AC_GameMode::GetAliveWaveEnemyCount() const
{
    int32 Count = 0;
    for (const TWeakObjectPtr<AC_EnemyBase>& Enemy : WaveEnemies)
    {
        if (Enemy.IsValid())Count++;
    }
    return Count;
}

void AC_GameMode::HandleMobWaveCleared()
{
    if (CurrentPhase != EGamePhase::MobWave)return;

    if (!bWaveFinishedBroadcast)
    {
        bWaveFinishedBroadcast = true;
        UE_LOG(LogGlyph, Log, TEXT("Wave finished: all %d mobs cleared (Layer=%d)"), WaveSpawnedCount, CurrentLayer);
        BP_WaveFinished();
    }

    SetPhase(EGamePhase::BossTransition);
}

void AC_GameMode::SyncGameState()
{
    UWorld* World = GetWorld();
    if (!IsValid(World))return;

    AC_GameState* FlowGameState = Cast<AC_GameState>(World->GetGameState());
    if (IsValid(FlowGameState))
    {
        FlowGameState->SetFlowState(CurrentLayer, CurrentPhase);
    }
}

bool AC_GameMode::ValidateFlowConfig(TArray<FString>& OutWarnings) const
{
    OutWarnings.Reset();

    if (LayerConfigs.Num() == 0)
    {
        OutWarnings.Add(TEXT("LayerConfigs is empty; the flow cannot spawn a mob wave"));
    }
    else
    {
        for (int32 Index = 0; Index < LayerConfigs.Num(); ++Index)
        {
            const FLayerConfig& Config = LayerConfigs[Index];

            if (Config.MobCount < 0)
            {
                OutWarnings.Add(FString::Printf(TEXT("Layer %d has negative MobCount (%d)"), Index + 1, Config.MobCount));
            }

            float TotalWeight = 0.f;
            for (const TPair<TSubclassOf<AC_EnemyBase>, float>& Pair : Config.MobWeight)
            {
                if (IsValid(Pair.Key.Get()) && Pair.Value > 0.f)
                {
                    TotalWeight += Pair.Value;
                }
            }
            if (TotalWeight <= 0.f)
            {
                OutWarnings.Add(FString::Printf(TEXT("Layer %d MobWeight has no valid positive entry"), Index + 1));
            }

            if (Config.MobHealthScale <= 0.f || Config.BossHealthScale <= 0.f)
            {
                OutWarnings.Add(FString::Printf(TEXT("Layer %d has non-positive health scale (Mob=%.2f Boss=%.2f)"),
                    Index + 1, Config.MobHealthScale, Config.BossHealthScale));
            }

            //D1-4：Boss 体型权重；全 0 会回退小型
            const FBossSizeWeights& SizeWeights = Config.BossSizeWeights;
            const float TotalSizeWeight = FMath::Max(0.f, SizeWeights.Small)
                + FMath::Max(0.f, SizeWeights.Medium)
                + FMath::Max(0.f, SizeWeights.Large)
                + FMath::Max(0.f, SizeWeights.Giant);
            if (TotalSizeWeight <= 0.f)
            {
                OutWarnings.Add(FString::Printf(TEXT("Layer %d BossSizeWeights has no positive entry; bosses fall back to Small"), Index + 1));
            }
        }
    }

    if (!IsValid(BossClass.Get()))
    {
        OutWarnings.Add(TEXT("BossClass is not configured"));
    }
    if (GlyphWeightPool.Num() == 0)
    {
        OutWarnings.Add(TEXT("GlyphWeightPool is empty; spawned enemies will have no glyphs"));
    }

    //D1-8：生成点缺失只告警，回退逻辑仍可运行
    if (MobSpawnPoints.Num() == 0)
    {
        OutWarnings.Add(FString::Printf(TEXT("No actors tagged '%s'; mob wave falls back to ring spawns"),
            *MobSpawnPointTag.ToString()));
    }
    if (!BossSpawnPoint.IsValid())
    {
        OutWarnings.Add(FString::Printf(TEXT("No actor tagged '%s'; boss falls back to origin + BossSpawnOffset"),
            *BossSpawnPointTag.ToString()));
    }

    //D2-4：元进度/初始池只读检查
    if (!IsValid(MetaSave))
    {
        OutWarnings.Add(TEXT("Meta progress is not loaded"));
    }
    else
    {
        for (const TPair<FName, int32>& Pair : MetaSave->Resonance)
        {
            if (Pair.Value < 0)
            {
                OutWarnings.Add(FString::Printf(TEXT("Meta resonance for %s is negative (%d)"),
                    *Pair.Key.ToString(), Pair.Value));
            }
        }

        for (const FName& UnlockedID : MetaSave->UnlockedInitialPool)
        {
            const bool bKnownOption = ResolvedInitialPoolOptions.ContainsByPredicate(
                [&UnlockedID](const FGlyphInitialPoolOption& Option) { return Option.GlyphID == UnlockedID; });
            if (!bKnownOption)
            {
                OutWarnings.Add(FString::Printf(TEXT("Meta unlocked glyph %s is not an initial pool option"),
                    *UnlockedID.ToString()));
            }
        }
    }

    if (ResolvedInitialPoolOptions.Num() == 0)
    {
        OutWarnings.Add(TEXT("Initial pool has no options; the starting selection will be skipped"));
    }
    else
    {
        const int32 DefaultOptionCount = ResolvedInitialPoolOptions.FilterByPredicate(
            [](const FGlyphInitialPoolOption& Option) { return Option.UnlockResonance <= 0; }).Num();
        if (DefaultOptionCount == 0)
        {
            OutWarnings.Add(TEXT("Initial pool has no default (threshold 0) option"));
        }
    }

    for (int32 Threshold : InitialPoolUnlockThresholds)
    {
        if (Threshold <= 0)
        {
            OutWarnings.Add(FString::Printf(TEXT("InitialPoolUnlockThresholds contains non-positive value %d"), Threshold));
        }
    }

    for (const FString& Warning : OutWarnings)
    {
        UE_LOG(LogGlyph, Warning, TEXT("FlowConfig: %s"), *Warning);
    }

    return OutWarnings.Num() == 0;
}

AC_EnemyCharacter* AC_GameMode::SpawnEnemy(TSubclassOf<AC_EnemyCharacter> ActorClass, FVector Location, TArray<float> Values, TMap<TSubclassOf<UC_GlyphBase>, float>GlyphPool)
{
    UWorld* World = GetWorld();
    AC_EnemyCharacter* Actor = nullptr;
    if (!IsValid(World)) {
        UE_LOG(LogGlyph, Warning, TEXT("SpawnEnemy rejected: world is invalid"));
        return Actor;
    }

    if (!IsValid(ActorClass)) {
        UE_LOG(LogGlyph, Warning, TEXT("SpawnEnemy rejected: actor class is null"));
        return Actor;
    }
    Actor = World->SpawnActor<AC_EnemyCharacter>(ActorClass, Location,FRotator(0.f,0.f,0.f));
    if (!IsValid(Actor)) {
        UE_LOG(LogGlyph, Warning, TEXT("SpawnEnemy rejected: spawn failed (Class=%s)"), *GetNameSafe(ActorClass.Get()));
        return Actor;
    }

    //M-01：所有生成路径统一登记，保证 GetEnemyCount 准确
    if (GetEnemyCount() == 0)bWaveFinishedBroadcast = false;
    Enemys.AddUnique(MakeWeakObjectPtr<AC_EnemyBase>(Actor));
    UE_LOG(LogGlyph, Log, TEXT("Enemy spawned: Class=%s Location=%s registered=%d"),
        *GetNameSafe(ActorClass.Get()), *Location.ToCompactString(), GetEnemyCount());

    if (Values.Num() == 0) return Actor;

    // 1. 计算总权重
    float TotalWeight = 0.0f;
    for (float Weight : Values)TotalWeight += Weight;

    // 2. 生成随机数 [0, TotalWeight)
    float RandomValue = FMath::FRandRange(0.0f, TotalWeight);

    // 3. 遍历找到对应索引
    float Cumulative = 0.0f;
    for (int32 i = 0; i < Values.Num(); i++)
    {
        Cumulative += Values[i];
        if (RandomValue < Cumulative)
        {
            Actor->GiveGlyph(i + 1, GlyphPool);
            return Actor;
        }
    }

    // 保底返回最后一个（浮点误差兜底）
    Actor->GiveGlyph(Values.Num(), GlyphPool);

    return Actor;
}

void AC_GameMode::AddPheromoneForKill(const FGlyphKillSource& KillSource)
{
    //信息素只统计小怪波击杀：Boss 击杀不计（每层从零开始，LayerStart 也会清空残留）
    if (CurrentPhase != EGamePhase::MobWave)
    {
        UE_LOG(LogGlyph, Verbose, TEXT("Pheromone not counted: kill outside MobWave (Phase=%s)"), *GetPhaseName(CurrentPhase));
        return;
    }

    if (!IsValid(KillSource.GlyphClass) || !KillSource.GlyphClass->IsChildOf(UC_GlyphBase::StaticClass()))
    {
        UE_LOG(LogGlyph, Verbose, TEXT("Pheromone not counted: kill has no glyph source"));
        return;
    }

    const UC_GlyphBase* SourceDefault = KillSource.GlyphClass->GetDefaultObject<UC_GlyphBase>();
    const EGlyphAttribute Attribute = KillSource.Attribute != EGlyphAttribute::None
        ? KillSource.Attribute
        : (IsValid(SourceDefault) ? SourceDefault->GlyphAttribute : EGlyphAttribute::None);
    if (Attribute == EGlyphAttribute::None)
    {
        UE_LOG(LogGlyph, Verbose, TEXT("Pheromone not counted: source %s has no element"), *GetNameSafe(KillSource.GlyphClass));
        return;
    }

    FName GlyphID = KillSource.GlyphID;
    if (GlyphID.IsNone())
    {
        GlyphID = IsValid(SourceDefault) ? SourceDefault->GetGlyphID() : FName();
    }

    UWorld* World = GetWorld();
    AC_GameState* GS = IsValid(World) ? Cast<AC_GameState>(World->GetGameState()) : nullptr;
    if (!IsValid(GS))
    {
        UE_LOG(LogGlyph, Warning, TEXT("AddPheromoneForKill: GameState is invalid; kill not counted"));
        return;
    }

    //元素累计 + 击杀归因（刻印/槽位/位格）
    GS->AddPheromoneKill(Attribute, GlyphID, KillSource.PlacementSlot, PheromonePerKill);
}

void AC_GameMode::AbsorbPheromoneForBoss()
{
    UWorld* World = GetWorld();
    AC_GameState* GS = IsValid(World) ? Cast<AC_GameState>(World->GetGameState()) : nullptr;
    if (!IsValid(GS))
    {
        UE_LOG(LogGlyph, Warning, TEXT("AbsorbPheromoneForBoss: GameState is invalid; using empty snapshot"));
        AbsorbedPheromone = FPheromoneData();
        return;
    }

    AbsorbedPheromone = GS->AbsorbPheromone();
    UE_LOG(LogGlyph, Log, TEXT("Boss pheromone absorbed: Total=%.2f"), AbsorbedPheromone.TotalAmount);

    for (const TPair<EGlyphAttribute, float>& Pair : AbsorbedPheromone.Amounts)
    {
        UE_LOG(LogGlyph, Log, TEXT("  Boss pheromone %s = %.2f"), *GetAttributeName(Pair.Key), Pair.Value);
    }

    //击杀归因记录（元素 / 刻印 / 放置槽：槽位+位格）
    for (const FPheromoneKillRecord& Record : AbsorbedPheromone.KillRecords)
    {
        UE_LOG(LogGlyph, Log, TEXT("  Boss pheromone kill record: Element=%s Glyph=%s Slot=%s Count=%d"),
            *GetAttributeName(Record.Attribute), *Record.GlyphID.ToString(), *GetPlacementSlotName(Record.SlotType), Record.Count);
    }
}

AC_EnemyBase* AC_GameMode::GetBossEnemy() const
{
	return BossEnemy.Get();
}

int32 AC_GameMode::GetEnemyCount() const
{
    int32 Count = 0;
    for (const TWeakObjectPtr<AC_EnemyBase>& Enemy : Enemys)
    {
        if (Enemy.IsValid())Count++;
    }
    return Count;
}

void AC_GameMode::RemoveEnemy(AC_EnemyBase* Enemy)
{
    if (!IsValid(Enemy))return;

    Enemys.Remove(Enemy);
    Enemys.RemoveAll([](const TWeakObjectPtr<AC_EnemyBase>& Entry) { return !Entry.IsValid(); });

    const bool bWasWaveEnemy = WaveEnemies.RemoveAll([Enemy](const TWeakObjectPtr<AC_EnemyBase>& Entry)
    {
        return Entry.Get() == Enemy;
    }) > 0;
    const bool bWasBoss = BossEnemy.Get() == Enemy;
    if (bWasBoss)BossEnemy.Reset();

    UE_LOG(LogGlyph, Verbose, TEXT("Enemy removed: %s remaining=%d waveAlive=%d boss=%d"),
        *GetNameSafe(Enemy), GetEnemyCount(), GetAliveWaveEnemyCount(), bWasBoss ? 1 : 0);

    //D2-2/D2-3：小怪击杀掉落与顿悟；放在阶段推进之前，最后一只小怪也能触发
    if (bWasWaveEnemy)
    {
        TryRollMobDrop();
        TryRollMobEpiphany();
    }

    //D1-2：本波小怪清空推进到 Boss 转场
    if (CurrentPhase == EGamePhase::MobWave && bWasWaveEnemy && WaveSpawnedCount > 0 && GetAliveWaveEnemyCount() == 0)
    {
        HandleMobWaveCleared();
    }
    //D1-2：Boss 击破进入顿悟占位
    else if (CurrentPhase == EGamePhase::BossWave && bWasBoss)
    {
        UE_LOG(LogGlyph, Log, TEXT("Boss defeated: %s (Layer=%d)"), *GetNameSafe(Enemy), CurrentLayer);
        TriggerEpiphany(true);
    }
}
