// 敌人开发：敌人头顶血条（纯 C++ 控件树；屏幕空间，始终面向相机）

#include "Enemy/C_EnemyHealthBar.h"

#include "Ability/C_AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Character/C_BaseCharacter.h"
#include "Components/ProgressBar.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WidgetComponent.h"
#include "GameplayEffectTypes.h"

//---- 血条控件 ----

void UC_EnemyHealthBarWidget::UpdateHealth(float Current, float Max)
{
	CachedCurrentHealth = Current;
	CachedMaxHealth = Max;

	if (IsValid(HealthBar))
	{
		HealthBar->SetPercent(Max > 0.f ? FMath::Clamp(Current / Max, 0.f, 1.f) : 0.f);
	}
}

TSharedRef<SWidget> UC_EnemyHealthBarWidget::RebuildWidget()
{
	if (WidgetTree != nullptr && WidgetTree->RootWidget == nullptr)
	{
		BuildWidgetTree();
	}

	return Super::RebuildWidget();
}

void UC_EnemyHealthBarWidget::BuildWidgetTree()
{
	UVerticalBox* Root = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("EnemyHealthRoot"));
	WidgetTree->RootWidget = Root;

	HealthBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("EnemyHealthBar"));
	HealthBar->SetFillColorAndOpacity(FLinearColor(0.9f, 0.25f, 0.12f, 1.f));
	HealthBar->SetPercent(1.f);
	UVerticalBoxSlot* BarSlot = Root->AddChildToVerticalBox(HealthBar);
	BarSlot->SetHorizontalAlignment(HAlign_Fill);

	//控件树在 BeginPlay 之后才由 WidgetComponent 构建：把之前缓存的数值补上
	UpdateHealth(CachedCurrentHealth, CachedMaxHealth);
}

//---- 配置 / 绑定 ----

namespace EnemyHealthBar
{
	void Configure(UWidgetComponent* WidgetComp, const FVector& RelativeLocation, const FVector2D& DrawSize)
	{
		if (!IsValid(WidgetComp))return;
		WidgetComp->SetWidgetSpace(EWidgetSpace::Screen);
		WidgetComp->SetDrawSize(DrawSize);
		WidgetComp->SetWidgetClass(UC_EnemyHealthBarWidget::StaticClass());
		WidgetComp->SetRelativeLocation(RelativeLocation);
		WidgetComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		WidgetComp->SetGenerateOverlapEvents(false);
	}

	void Bind(AC_BaseCharacter* Character, UWidgetComponent* WidgetComp)
	{
		if (!IsValid(Character) || !IsValid(WidgetComp))return;

		//拿到控件实例（WidgetComponent 可能尚未构建控件树）
		UC_EnemyHealthBarWidget* Widget = Cast<UC_EnemyHealthBarWidget>(WidgetComp->GetUserWidgetObject());
		if (!IsValid(Widget))
		{
			WidgetComp->InitWidget();
			Widget = Cast<UC_EnemyHealthBarWidget>(WidgetComp->GetUserWidgetObject());
		}

		auto Refresh = [WeakWidget = TWeakObjectPtr<UC_EnemyHealthBarWidget>(Widget), WeakCharacter = TWeakObjectPtr<AC_BaseCharacter>(Character)]()
		{
			const AC_BaseCharacter* OwnerCharacter = WeakCharacter.Get();
			UC_EnemyHealthBarWidget* BarWidget = WeakWidget.Get();
			if (!IsValid(OwnerCharacter) || !IsValid(BarWidget))return;
			const UC_AttributeSet* Attributes = Cast<UC_AttributeSet>(OwnerCharacter->GetAttributeSet());
			if (IsValid(Attributes))
			{
				BarWidget->UpdateHealth(Attributes->GetHealth(), Attributes->GetMaxHealth());
			}
		};

		Refresh();

		//Health / MaxHealth 变化时刷新（GE_Init / ApplyHealthScale / 受击掉血都会触发）
		if (UAbilitySystemComponent* ASC = Character->GetAbilitySystemComponent())
		{
			ASC->GetGameplayAttributeValueChangeDelegate(UC_AttributeSet::GetHealthAttribute()).AddLambda(
				[Refresh](const FOnAttributeChangeData&) { Refresh(); });
			ASC->GetGameplayAttributeValueChangeDelegate(UC_AttributeSet::GetMaxHealthAttribute()).AddLambda(
				[Refresh](const FOnAttributeChangeData&) { Refresh(); });
		}
	}
}
