// 敌人开发：敌人头顶血条（纯 C++ 控件树；屏幕空间，始终面向相机）

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "C_EnemyHealthBar.generated.h"

class UProgressBar;
class UWidgetComponent;
class AC_BaseCharacter;

/**
 * 敌人头顶血条：一条红橙色 ProgressBar（不显示数字）。
 * 由 EnemyHealthBar::Configure 配置到 UWidgetComponent，EnemyHealthBar::Bind 绑定 AttributeSet.Health / MaxHealth 变化。
 */
UCLASS()
class GLYPH_API UC_EnemyHealthBarWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	//更新血量显示；控件树尚未构建时先缓存，构建后自动应用
	void UpdateHealth(float Current, float Max);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void BuildWidgetTree();

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> HealthBar;

	float CachedCurrentHealth = 0.f;

	float CachedMaxHealth = 0.f;
};

namespace EnemyHealthBar
{
	//配置头顶血条组件（在所属类构造函数里创建 UWidgetComponent 默认子对象并 SetupAttachment 之后调用）
	GLYPH_API void Configure(UWidgetComponent* WidgetComp, const FVector& RelativeLocation, const FVector2D& DrawSize);

	//绑定生命变化并立即刷新一次（在所属类 BeginPlay 调用）
	GLYPH_API void Bind(AC_BaseCharacter* Character, UWidgetComponent* WidgetComp);
}
