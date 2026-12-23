// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Glyph/C_GlyphBase.h"
#include "C_SmallMobProjectile.generated.h"

class UGameplayEffect;
class UProjectileMovementComponent;
class USphereComponent;
class UStaticMeshComponent;

/**
 * D3：小怪远程投射物。直线飞行，命中玩家后按 GE_Damage 结算一次伤害并销毁。
 * 只伤害玩家；不参与刻印事件/信息素归属。
 */
UCLASS()
class GLYPH_API AC_SmallMobProjectile : public AActor
{
	GENERATED_BODY()

public:
	AC_SmallMobProjectile();

	void InitProjectile(float InDamage, EGlyphAttribute InAttribute,
		TSubclassOf<UGameplayEffect> InDamageEffect, AActor* InSource, float InSpeed, const FLinearColor& InColor = FLinearColor::White);

protected:
	UFUNCTION()
	void HandleOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	//命中墙体/障碍后销毁，避免穿墙
	UFUNCTION()
	void HandleHit(UPrimitiveComponent* HitComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComponent, FVector NormalImpulse, const FHitResult& Hit);

private:
	UPROPERTY(VisibleAnywhere, Category = "C|Projectile")
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere, Category = "C|Projectile")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category = "C|Projectile")
	TObjectPtr<UProjectileMovementComponent> ProjectileMovement;

	float Damage = 0.f;

	EGlyphAttribute Attribute = EGlyphAttribute::None;

	TSubclassOf<UGameplayEffect> DamageEffect;

	TWeakObjectPtr<AActor> SourceActor;
};
