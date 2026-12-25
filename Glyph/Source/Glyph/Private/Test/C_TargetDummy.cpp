// 测试关卡：高血量靶子与头顶血条

#include "Test/C_TargetDummy.h"

#include "Ability/C_AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CapsuleComponent.h"
#include "Components/ProgressBar.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WidgetComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Glyph/VFX/GreyVfx.h"
#include "GlyphLog.h"
#include "Styling/CoreStyle.h"
#include "Test/C_TestRangeGameMode.h"
#include "UObject/ConstructorHelpers.h"

//---- 头顶血条 ----

void UC_DummyHealthWidget::UpdateHealth(float Current, float Max)
{
	CachedCurrentHealth = Current;
	CachedMaxHealth = Max;

	if (IsValid(HealthText))
	{
		HealthText->SetText(FText::FromString(FString::Printf(TEXT("%.0f / %.0f"), FMath::Max(0.f, Current), FMath::Max(0.f, Max))));
	}
	if (IsValid(HealthBar))
	{
		HealthBar->SetPercent(Max > 0.f ? FMath::Clamp(Current / Max, 0.f, 1.f) : 0.f);
	}
}

TSharedRef<SWidget> UC_DummyHealthWidget::RebuildWidget()
{
	if (WidgetTree != nullptr && WidgetTree->RootWidget == nullptr)
	{
		BuildWidgetTree();
	}

	return Super::RebuildWidget();
}

void UC_DummyHealthWidget::BuildWidgetTree()
{
	UVerticalBox* Root = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("DummyHealthRoot"));
	WidgetTree->RootWidget = Root;

	HealthBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("DummyHealthBar"));
	HealthBar->SetFillColorAndOpacity(FLinearColor(0.9f, 0.25f, 0.15f, 1.f));
	HealthBar->SetPercent(1.f);
	UVerticalBoxSlot* BarSlot = Root->AddChildToVerticalBox(HealthBar);
	BarSlot->SetHorizontalAlignment(HAlign_Fill);

	HealthText = WidgetTree->ConstructWidget<UTextBlock>();
	HealthText->SetText(FText::FromString(TEXT("1000 / 1000")));
	HealthText->SetFont(FCoreStyle::GetDefaultFontStyle(FName(TEXT("Bold")), 11));
	HealthText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
	HealthText->SetJustification(ETextJustify::Center);
	UVerticalBoxSlot* TextSlot = Root->AddChildToVerticalBox(HealthText);
	TextSlot->SetHorizontalAlignment(HAlign_Fill);

	//控件树在 BeginPlay 之后才由 WidgetComponent 构建：把之前缓存的数值补上
	UpdateHealth(CachedCurrentHealth, CachedMaxHealth);
}

//---- 靶子 ----

AC_TargetDummy::AC_TargetDummy()
{
	PrimaryActorTick.bCanEverTick = false;

	//不移动、不攻击、不自动接管 AI（阵营 TeamId = 1 由 AC_EnemyBase 设置）
	AutoPossessAI = EAutoPossessAI::Disabled;

	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->InitCapsuleSize(55.f, 110.f);
	}

	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->DefaultLandMovementMode = MOVE_None;
		Movement->bOrientRotationToMovement = false;
	}

	//灰盒外观：Engine 圆柱，材质在 BeginPlay 里用灰盒 Opaque 材质上色（缺失自动回退）
	BodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyMesh"));
	BodyMesh->SetupAttachment(GetCapsuleComponent());
	BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BodyMesh->SetGenerateOverlapEvents(false);
	BodyMesh->SetRelativeLocation(FVector::ZeroVector);
	BodyMesh->SetRelativeScale3D(FVector(0.9f, 0.9f, 2.2f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderFinder.Succeeded())BodyMesh->SetStaticMesh(CylinderFinder.Object);

	//头顶血条（屏幕空间，始终面向相机）
	HealthWidgetComponent = CreateDefaultSubobject<UWidgetComponent>(TEXT("HealthWidgetComponent"));
	HealthWidgetComponent->SetupAttachment(GetCapsuleComponent());
	HealthWidgetComponent->SetRelativeLocation(FVector(0.f, 0.f, 140.f));
	HealthWidgetComponent->SetWidgetSpace(EWidgetSpace::Screen);
	HealthWidgetComponent->SetDrawSize(FVector2D(220.f, 40.f));
	HealthWidgetComponent->SetWidgetClass(UC_DummyHealthWidget::StaticClass());
	HealthWidgetComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HealthWidgetComponent->SetGenerateOverlapEvents(false);
}

void AC_TargetDummy::BeginPlay()
{
	Super::BeginPlay();

	//原地站立（不走移动/重力；位置由测试 GameMode 落在地面上）
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		Movement->SetMovementMode(MOVE_None);
	}

	ApplyInitialAttributes();

	//灰盒外观：Opaque 材质染色（材质缺失时 MakeGreyMID 回退 BasicShapeMaterial）
	GreyVfx::MakeGreyMID(BodyMesh, EGreyMaterialKind::Opaque, BodyColor, 1.f, 1.5f);

	//头顶血条：拿到控件实例并跟随 Health 属性变化
	if (IsValid(HealthWidgetComponent))
	{
		HealthWidget = Cast<UC_DummyHealthWidget>(HealthWidgetComponent->GetUserWidgetObject());
		if (!IsValid(HealthWidget))
		{
			HealthWidgetComponent->InitWidget();
			HealthWidget = Cast<UC_DummyHealthWidget>(HealthWidgetComponent->GetUserWidgetObject());
		}
	}
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		ASC->GetGameplayAttributeValueChangeDelegate(UC_AttributeSet::GetHealthAttribute())
			.AddUObject(this, &ThisClass::HandleHealthChanged);
	}
	RefreshHealthWidget();

	const UC_AttributeSet* Attributes = Cast<UC_AttributeSet>(GetAttributeSet());
	UE_LOG(LogGlyph, Log, TEXT("%s target dummy ready: Health=%.0f/%.0f RespawnDelay=%.1fs"),
		*GetNameSafe(this),
		IsValid(Attributes) ? Attributes->GetHealth() : 0.f,
		IsValid(Attributes) ? Attributes->GetMaxHealth() : 0.f,
		RespawnDelay);
}

void AC_TargetDummy::HandleDeath(const FGlyphKillSource& KillSource)
{
	UE_LOG(LogGlyph, Log, TEXT("%s target dummy killed: Source=%s -> respawn in %.1fs"),
		*GetNameSafe(this), *GetNameSafe(KillSource.GlyphClass), RespawnDelay);

	//死亡爆点（灰盒表现）
	if (UWorld* World = GetWorld())
	{
		GreyVfx::SpawnBurst(World, GreyVfx::GetGroundPoint(this, 10.f), BodyColor, 160.f, 0.6f, 0.35f);

		//重生（仅 bRespawnOnDeath 的靶子）交给测试 GameMode：记录位置并在 RespawnDelay 后生成新的满血靶子
		if (AC_TestRangeGameMode* TestGameMode = Cast<AC_TestRangeGameMode>(World->GetAuthGameMode()))
		{
			TestGameMode->NotifyDummyKilled(this);
		}
		else
		{
			UE_LOG(LogGlyph, Warning, TEXT("%s target dummy killed but AC_TestRangeGameMode not found; no respawn"), *GetNameSafe(this));
		}
	}

	Destroy();
}

void AC_TargetDummy::ApplyInitialAttributes()
{
	UC_AttributeSet* Attributes = Cast<UC_AttributeSet>(GetAttributeSet());
	if (!IsValid(Attributes))
	{
		UE_LOG(LogGlyph, Warning, TEXT("%s dummy init failed: attribute set is invalid"), *GetNameSafe(this));
		return;
	}

	//直接写基础值（不走 GE_Init；MaxHealth 先设，Health 的钳制区间依赖它）
	const float ClampedMax = FMath::Max(1.f, MaxHealth);
	Attributes->InitMaxHealth(ClampedMax);
	Attributes->InitHealth(ClampedMax);
}

void AC_TargetDummy::HandleHealthChanged(const FOnAttributeChangeData& Data)
{
	RefreshHealthWidget();
}

void AC_TargetDummy::RefreshHealthWidget()
{
	const UC_AttributeSet* Attributes = Cast<UC_AttributeSet>(GetAttributeSet());
	if (!IsValid(Attributes) || !IsValid(HealthWidget))return;
	HealthWidget->UpdateHealth(Attributes->GetHealth(), Attributes->GetMaxHealth());
}
