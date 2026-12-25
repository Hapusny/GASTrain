// 测试关卡：高血量靶子与头顶血条

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Enemy/C_EnemyBase.h"
#include "C_TargetDummy.generated.h"

class UProgressBar;
class UStaticMeshComponent;
class UTextBlock;
class UWidgetComponent;
struct FOnAttributeChangeData;

//头顶血条（纯 C++ 控件树；屏幕空间，始终面向相机）
UCLASS()
class GLYPH_API UC_DummyHealthWidget : public UUserWidget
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

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HealthText;

	float CachedCurrentHealth = 0.f;

	float CachedMaxHealth = 0.f;
};

/**
 * 测试关卡靶子：高血量、不移动不攻击。
 * 继承 AC_EnemyBase（敌方阵营 + ASC/AttributeSet）：可被所有刻印索敌与伤害；
 * 死亡时不直接销毁重生，而是通知 AC_TestRangeGameMode 延迟重新生成一只满血新靶子。
 */
UCLASS()
class GLYPH_API AC_TargetDummy : public AC_EnemyBase
{
	GENERATED_BODY()

public:
	AC_TargetDummy();

	virtual void BeginPlay() override;

	//不调用 Super：AC_EnemyBase::HandleDeath 会直接 Destroy 并走主流程 GameMode 计数；重生由测试 GameMode 负责
	virtual void HandleDeath(const FGlyphKillSource& KillSource) override;

	//血量上限（默认高血量）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "C|TestRange")
	float MaxHealth = 1000.f;

	//被击杀后重新生成的延迟（秒）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "C|TestRange")
	float RespawnDelay = 2.f;

	//被击杀后是否由测试 GameMode 延迟重生（中心靶子 true；测试生成的一次性靶子 false）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "C|TestRange")
	bool bRespawnOnDeath = true;

	//灰盒外观 / 死亡爆点颜色（生成的一次性靶子用另一颜色区分）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "C|TestRange")
	FLinearColor BodyColor = FLinearColor(1.f, 0.45f, 0.15f);

	UFUNCTION(BlueprintPure, Category = "C|TestRange")
	float GetRespawnDelay() const { return RespawnDelay; }

protected:
	//灰盒外观（Engine 圆柱 + 灰盒 Opaque 材质）
	UPROPERTY(VisibleAnywhere, Category = "C|TestRange")
	TObjectPtr<UStaticMeshComponent> BodyMesh;

	//头顶血条
	UPROPERTY(VisibleAnywhere, Category = "C|TestRange")
	TObjectPtr<UWidgetComponent> HealthWidgetComponent;

private:
	void ApplyInitialAttributes();

	void HandleHealthChanged(const FOnAttributeChangeData& Data);

	void RefreshHealthWidget();

	UPROPERTY(Transient)
	TObjectPtr<UC_DummyHealthWidget> HealthWidget;
};
