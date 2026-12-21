// Fill out your copyright notice in the Description page of Project Settings.


#include "Glyph/VFX/GreyVfx.h"
#include "Glyph/VFX/C_GreyFxActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace
{
	TAutoConsoleVariable<int32> CVarGreyVfxEnabled(
		TEXT("Glyph.GreyVfx"),
		1,
		TEXT("刻印灰盒表现（C++ 实现）总开关：1 开 / 0 关"),
		ECVF_Cheat);

	const TCHAR* const GreyMaterialPaths[] = {
		TEXT("/Game/Game/VFX/Materials/M_Grey_Unlit.M_Grey_Unlit"),
		TEXT("/Game/Game/VFX/Materials/M_Grey_Opaque.M_Grey_Opaque"),
		TEXT("/Game/Game/VFX/Materials/M_Grey_RadialMask.M_Grey_RadialMask"),
	};

	//材质弱缓存：加载一次后复用；被回收时自动重新加载
	TWeakObjectPtr<UMaterialInterface> GCachedGreyMaterials[UE_ARRAY_COUNT(GreyMaterialPaths)];

	UMaterialInterface* LoadGreyMaterial(EGreyMaterialKind Kind)
	{
		const int32 Index = FMath::Clamp(static_cast<int32>(Kind), 0, static_cast<int32>(UE_ARRAY_COUNT(GreyMaterialPaths)) - 1);
		if (!GCachedGreyMaterials[Index].IsValid())
		{
			UMaterialInterface* Loaded = LoadObject<UMaterialInterface>(nullptr, GreyMaterialPaths[Index]);
			if (!IsValid(Loaded))
			{
				//材质资产缺失（未建 / 改名）：回退引擎默认材质，保证不崩溃
				Loaded = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
			}
			GCachedGreyMaterials[Index] = Loaded;
		}
		return GCachedGreyMaterials[Index].Get();
	}

	FVector ToGround2D(const FVector& V)
	{
		return FVector(V.X, V.Y, 0.f);
	}
}

namespace GreyVfx
{
	bool IsEnabled()
	{
		return CVarGreyVfxEnabled.GetValueOnGameThread() > 0;
	}

	FLinearColor GetElementColor(EGlyphAttribute Attribute)
	{
		//A-01 色板
		switch (Attribute)
		{
		case EGlyphAttribute::Fire:  return FLinearColor(1.0f, 0.25f, 0.1f);
		case EGlyphAttribute::Water: return FLinearColor(0.1f, 0.45f, 1.0f);
		case EGlyphAttribute::Wind:  return FLinearColor(0.2f, 0.9f, 0.35f);
		case EGlyphAttribute::Soil:  return FLinearColor(0.75f, 0.55f, 0.2f);
		default: return FLinearColor(1.f, 1.f, 1.f);
		}
	}

	FLinearColor GetGlyphColor(const UC_GlyphBase* Glyph)
	{
		if (!IsValid(Glyph)) return FLinearColor::White;
		const EGlyphAttribute Attribute = Glyph->RunningConfiguration.DamageAttribute != EGlyphAttribute::None
			? Glyph->RunningConfiguration.DamageAttribute
			: Glyph->GlyphAttribute;
		return GetElementColor(Attribute);
	}

	FLinearColor ResolveActorColor(EGlyphAttribute Attribute, const UC_GlyphBase* Glyph)
	{
		if (Attribute == EGlyphAttribute::None && IsValid(Glyph)) Attribute = Glyph->GlyphAttribute;
		return GetElementColor(Attribute);
	}

	UMaterialInstanceDynamic* MakeGreyMID(UStaticMeshComponent* MeshComp, EGreyMaterialKind Kind, const FLinearColor& Color, float Opacity, float EmissiveBoost)
	{
		if (!IsValid(MeshComp)) return nullptr;
		UMaterialInterface* Material = LoadGreyMaterial(Kind);
		if (!IsValid(Material)) return nullptr;

		UMaterialInstanceDynamic* MID = MeshComp->CreateDynamicMaterialInstance(0, Material);
		if (!IsValid(MID)) return nullptr;

		MID->SetVectorParameterValue(TEXT("Color"), Color);
		MID->SetScalarParameterValue(TEXT("EmissiveBoost"), EmissiveBoost);
		//M_Grey_Opaque 没有 Opacity 参数
		if (Kind != EGreyMaterialKind::Opaque)
		{
			MID->SetScalarParameterValue(TEXT("Opacity"), FMath::Clamp(Opacity, 0.f, 1.f));
		}
		return MID;
	}

	UMaterialInstanceDynamic* MakeRadialMID(UStaticMeshComponent* MeshComp, const FLinearColor& Color, float Opacity, float AngleFraction, float InnerRadius, float OuterRadius, float EmissiveBoost)
	{
		UMaterialInstanceDynamic* MID = MakeGreyMID(MeshComp, EGreyMaterialKind::RadialMask, Color, Opacity, EmissiveBoost);
		if (!IsValid(MID)) return nullptr;
		MID->SetScalarParameterValue(TEXT("AngleFraction"), FMath::Clamp(AngleFraction, 0.002f, 1.f));
		MID->SetScalarParameterValue(TEXT("InnerRadius"), FMath::Clamp(InnerRadius, 0.f, 0.999f));
		MID->SetScalarParameterValue(TEXT("OuterRadius"), FMath::Clamp(OuterRadius, 0.001f, 1.f));
		return MID;
	}

	float GetFootZ(const AActor* Actor)
	{
		if (!IsValid(Actor)) return 0.f;
		float HalfHeight = 0.f;
		if (const ACharacter* Character = Cast<ACharacter>(Actor))
		{
			if (const UCapsuleComponent* Capsule = Character->GetCapsuleComponent())
			{
				HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
			}
		}
		return Actor->GetActorLocation().Z - HalfHeight;
	}

	FVector GetGroundPoint(const AActor* Actor, float ExtraZ)
	{
		if (!IsValid(Actor)) return FVector::ZeroVector;
		FVector Location = Actor->GetActorLocation();
		Location.Z = GetFootZ(Actor) + ExtraZ;
		return Location;
	}

	AC_GreyFxActor* SpawnArcAt(UWorld* World, const FVector& Center, float Yaw, const FLinearColor& Color, float Radius, float AngleDeg, float Opacity, float Duration)
	{
		if (!IsEnabled() || !IsValid(World)) return nullptr;
		FGreyFxParams Params;
		Params.Color = Color;
		Params.Radius = Radius;
		Params.AngleDeg = AngleDeg;
		Params.Opacity = Opacity;
		Params.Duration = Duration;
		//材质扇面从 +X 起逆时针占 [0, AngleFraction]：整体偏 -Angle/2 让扇形居中于正前方
		const FRotator Rotation(0.f, Yaw - AngleDeg * 0.5f, 0.f);
		AC_GreyFxActor* Fx = World->SpawnActor<AC_GreyFxActor>(AC_GreyFxActor::StaticClass(), FTransform(Rotation, Center));
		if (IsValid(Fx)) Fx->Setup(EGreyFxStyle::Arc, Params);
		return Fx;
	}

	AC_GreyFxActor* SpawnArc(AActor* Caster, const FLinearColor& Color, float Radius, float AngleDeg, float Opacity, float Duration)
	{
		if (!IsValid(Caster)) return nullptr;
		const float Yaw = Caster->GetActorForwardVector().Rotation().Yaw;
		return SpawnArcAt(Caster->GetWorld(), GetGroundPoint(Caster), Yaw, Color, Radius, AngleDeg, Opacity, Duration);
	}

	AC_GreyFxActor* SpawnLine(AActor* Caster, const FVector& Direction, const FLinearColor& Color, float Length, float Width, float Opacity, float Duration)
	{
		if (!IsEnabled() || !IsValid(Caster)) return nullptr;
		UWorld* World = Caster->GetWorld();
		if (!IsValid(World)) return nullptr;

		FVector Dir = ToGround2D(Direction);
		if (!Dir.Normalize()) Dir = ToGround2D(Caster->GetActorForwardVector());
		if (!Dir.Normalize()) Dir = FVector::ForwardVector;

		FGreyFxParams Params;
		Params.Color = Color;
		Params.Length = Length;
		Params.Width = Width;
		Params.Opacity = Opacity;
		Params.Duration = Duration;
		AC_GreyFxActor* Fx = World->SpawnActor<AC_GreyFxActor>(AC_GreyFxActor::StaticClass(), FTransform(Dir.Rotation(), GetGroundPoint(Caster)));
		if (IsValid(Fx)) Fx->Setup(EGreyFxStyle::Line, Params);
		return Fx;
	}

	AC_GreyFxActor* SpawnBurst(UWorld* World, const FVector& Center, const FLinearColor& Color, float Radius, float Opacity, float Duration)
	{
		if (!IsEnabled() || !IsValid(World)) return nullptr;
		FGreyFxParams Params;
		Params.Color = Color;
		Params.Radius = Radius;
		Params.Opacity = Opacity;
		Params.Duration = Duration;
		AC_GreyFxActor* Fx = World->SpawnActor<AC_GreyFxActor>(AC_GreyFxActor::StaticClass(), FTransform(FRotator::ZeroRotator, Center));
		if (IsValid(Fx)) Fx->Setup(EGreyFxStyle::Burst, Params);
		return Fx;
	}

	AC_GreyFxActor* SpawnShieldFan(AActor* FollowActor, const FLinearColor& Color, float Radius, float AngleDeg, float ForwardOffset, float Opacity, float Duration)
	{
		if (!IsEnabled() || !IsValid(FollowActor)) return nullptr;
		UWorld* World = FollowActor->GetWorld();
		if (!IsValid(World)) return nullptr;

		FGreyFxParams Params;
		Params.Color = Color;
		Params.Radius = Radius;
		Params.AngleDeg = AngleDeg;
		Params.Opacity = Opacity;
		Params.Duration = Duration;
		AC_GreyFxActor* Fx = World->SpawnActor<AC_GreyFxActor>(AC_GreyFxActor::StaticClass(), FTransform::Identity);
		if (!IsValid(Fx)) return nullptr;
		Fx->Setup(EGreyFxStyle::Shield, Params);
		Fx->AttachToFollow(FollowActor, FVector(ForwardOffset, 0.f, 0.f), FRotator(0.f, -AngleDeg * 0.5f, 0.f));
		return Fx;
	}

	AC_GreyFxActor* SpawnShieldSphere(AActor* FollowActor, const FLinearColor& Color, float Radius, float Opacity, float Duration)
	{
		if (!IsEnabled() || !IsValid(FollowActor)) return nullptr;
		UWorld* World = FollowActor->GetWorld();
		if (!IsValid(World)) return nullptr;

		FGreyFxParams Params;
		Params.Color = Color;
		Params.Radius = Radius;
		Params.AngleDeg = 360.f;
		Params.Opacity = Opacity;
		Params.Duration = Duration;
		AC_GreyFxActor* Fx = World->SpawnActor<AC_GreyFxActor>(AC_GreyFxActor::StaticClass(), FTransform::Identity);
		if (!IsValid(Fx)) return nullptr;
		Fx->Setup(EGreyFxStyle::Shield, Params);
		Fx->AttachToFollow(FollowActor, FVector::ZeroVector, FRotator::ZeroRotator);
		return Fx;
	}

	AC_GreyFxActor* SpawnChargeRing(UWorld* World, const FVector& Center, const FLinearColor& Color, float Radius, float Duration)
	{
		if (!IsEnabled() || !IsValid(World)) return nullptr;
		FGreyFxParams Params;
		Params.Color = Color;
		Params.Radius = Radius;
		Params.Opacity = 0.55f;
		Params.Duration = Duration;
		AC_GreyFxActor* Fx = World->SpawnActor<AC_GreyFxActor>(AC_GreyFxActor::StaticClass(), FTransform(FRotator::ZeroRotator, Center));
		if (IsValid(Fx)) Fx->Setup(EGreyFxStyle::ChargeRing, Params);
		return Fx;
	}

	AC_GreyFxActor* SpawnHalo(AActor* FollowActor, const FLinearColor& Color, float Radius, float Width, float Opacity)
	{
		if (!IsEnabled() || !IsValid(FollowActor)) return nullptr;
		UWorld* World = FollowActor->GetWorld();
		if (!IsValid(World)) return nullptr;

		FGreyFxParams Params;
		Params.Color = Color;
		Params.Radius = Radius;
		Params.Width = Width;
		Params.Opacity = Opacity;
		Params.Duration = 0.f;
		AC_GreyFxActor* Fx = World->SpawnActor<AC_GreyFxActor>(AC_GreyFxActor::StaticClass(), FTransform::Identity);
		if (!IsValid(Fx)) return nullptr;
		Fx->Setup(EGreyFxStyle::Halo, Params);
		//贴地：相对根组件的 Z = 脚底 − 角色位置 + 10cm
		const float RelativeZ = GetFootZ(FollowActor) - FollowActor->GetActorLocation().Z + 10.f;
		Fx->AttachToFollow(FollowActor, FVector(0.f, 0.f, RelativeZ), FRotator::ZeroRotator);
		return Fx;
	}

	AC_GreyFxActor* SpawnPip(AActor* FollowActor, const FLinearColor& Color, float Radius, const FVector& RelativeLocation)
	{
		if (!IsEnabled() || !IsValid(FollowActor)) return nullptr;
		UWorld* World = FollowActor->GetWorld();
		if (!IsValid(World)) return nullptr;

		FGreyFxParams Params;
		Params.Color = Color;
		Params.Radius = Radius;
		Params.Duration = 0.f;
		AC_GreyFxActor* Fx = World->SpawnActor<AC_GreyFxActor>(AC_GreyFxActor::StaticClass(), FTransform::Identity);
		if (!IsValid(Fx)) return nullptr;
		Fx->Setup(EGreyFxStyle::Pip, Params);
		Fx->AttachToFollow(FollowActor, RelativeLocation, FRotator::ZeroRotator);
		return Fx;
	}

	void SpawnHitSpark(UWorld* World, const FVector& Location, const FLinearColor& Color, float Scale)
	{
		//无 Niagara：小球闪 + 小环，0.2s（方案 §8.4 允许以 Burst 代替 NS_Greybox_Point）
		const float S = FMath::Max(0.2f, Scale);
		SpawnBurst(World, Location, Color, 30.f * S, 0.95f, 0.2f);
	}

	void HandleGlyphVisualEvent(UC_GlyphBase* Glyph, FName EventName)
	{
		if (!IsValid(Glyph) || !IsEnabled()) return;
		UWorld* World = Glyph->GetWorld();
		if (!IsValid(World)) return;

		AActor* Caster = Glyph->GetAvatar();
		const FLinearColor Color = GetGlyphColor(Glyph);

		//---- Halo 生命周期（§2 / D8）：Begin 生成、End 清理 ----
		if (EventName == FName(TEXT("Begin")))
		{
			if (IsValid(Glyph->GreyVfxHalo)) Glyph->GreyVfxHalo->Destroy();
			Glyph->GreyVfxHalo = IsValid(Caster) ? SpawnHalo(Caster, Color) : nullptr;
			return;
		}
		if (EventName == FName(TEXT("End")))
		{
			if (IsValid(Glyph->GreyVfxHalo)) Glyph->GreyVfxHalo->Destroy();
			Glyph->GreyVfxHalo = nullptr;
			if (IsValid(Glyph->GreyVfxShield)) Glyph->GreyVfxShield->Destroy();
			Glyph->GreyVfxShield = nullptr;
			return;
		}

		if (!IsValid(Caster)) return;
		World = Caster->GetWorld();
		if (!IsValid(World)) return;

		const FName GlyphID = Glyph->GetGlyphID();
		const int32 Level = FMath::Clamp(Glyph->CurrentLevel, 1, 3);
		const FGlyphConfigurationContext& Cfg = Glyph->RunningConfiguration;
		const FVector Forward = Glyph->GetOwnerForward();
		const FVector Ground = GetGroundPoint(Caster);

		//---- 逐刻印路由（§8.7 事件表；尺寸取 RunningConfiguration：CollisionSize.X / MoveFactor / EffectTime）----
		if (GlyphID == FName(TEXT("FireScar")))
		{
			if (EventName == FName(TEXT("Hit")))
			{
				SpawnArc(Caster, Color, FMath::Max(100.f, Cfg.CollisionSize.X), Level >= 3 ? 360.f : 90.f, 0.5f, 0.2f);
			}
			else if (EventName == FName(TEXT("Strike")) || EventName == FName(TEXT("Stage")))
			{
				SpawnArc(Caster, Color, FMath::Max(100.f, Cfg.CollisionSize.X), 90.f, 0.5f, 0.2f);
			}
			else if (EventName == FName(TEXT("Thrust")))
			{
				SpawnLine(Caster, Forward, Color, FMath::Max(50.f, Cfg.MoveFactor), 60.f, 0.6f, 0.2f);
			}
			return;
		}
		if (GlyphID == FName(TEXT("EmberShard")))
		{
			if (EventName == FName(TEXT("Hit")))
			{
				SpawnArc(Caster, Color, 120.f, 60.f, 0.55f, 0.15f);
			}
			else if (EventName == FName(TEXT("Blast")))
			{
				SpawnBurst(World, Ground, Color, FMath::Max(100.f, Cfg.CollisionSize.X), 0.55f, 0.3f);
			}
			else if (EventName == FName(TEXT("Roll")))
			{
				SpawnLine(Caster, Forward, Color, FMath::Max(50.f, Cfg.MoveFactor), 60.f, 0.55f, 0.3f);
			}
			return;
		}
		if (GlyphID == FName(TEXT("Dewdrop")))
		{
			if (EventName == FName(TEXT("Merge")))
			{
				SpawnBurst(World, Ground, Color, 150.f, 0.55f, 0.3f);
			}
			else if (EventName == FName(TEXT("Stealth")))
			{
				SpawnShieldSphere(Caster, Color, 80.f, 0.3f, FMath::Max(0.1f, Cfg.EffectTime));
			}
			return;
		}
		if (GlyphID == FName(TEXT("Soak")))
		{
			if (EventName == FName(TEXT("LaserTick")))
			{
				SpawnLine(Caster, Forward, Color, 300.f, 24.f, 0.6f, 0.15f);
			}
			else if (EventName == FName(TEXT("Overload")))
			{
				SpawnBurst(World, Ground, Color, 120.f, 0.55f, 0.3f);
			}
			else if (EventName == FName(TEXT("Heal")))
			{
				SpawnBurst(World, Ground, Color, 120.f, 0.55f, 0.3f);
				SpawnHitSpark(World, Caster->GetActorLocation() + FVector(0.f, 0.f, 60.f), Color, 1.f);
				if (Level >= 3) SpawnShieldSphere(Caster, Color, 100.f, 0.3f, 3.f);
			}
			else if (EventName == FName(TEXT("Cleanse")))
			{
				SpawnBurst(World, Ground, Color, 150.f, 0.55f, 0.3f);
				SpawnShieldSphere(Caster, Color, 80.f, 0.18f, FMath::Max(0.1f, Cfg.EffectTime));
			}
			return;
		}
		if (GlyphID == FName(TEXT("Zephyr")))
		{
			if (EventName == FName(TEXT("Leap")))
			{
				SpawnLine(Caster, Forward, Color, FMath::Max(50.f, Cfg.MoveFactor), 60.f, 0.55f, 0.25f);
			}
			return;
		}
		if (GlyphID == FName(TEXT("Rift")))
		{
			if (EventName == FName(TEXT("Hit")))
			{
				if (Level >= 3) SpawnArc(Caster, Color, FMath::Max(100.f, Cfg.CollisionSize.X), 120.f, 0.5f, 0.2f);
				else SpawnLine(Caster, Forward, Color, FMath::Max(50.f, Cfg.CollisionSize.X), 60.f, 0.6f, 0.2f);
			}
			else if (EventName == FName(TEXT("Stage")))
			{
				SpawnLine(Caster, Forward, Color, FMath::Max(50.f, Cfg.MoveFactor), 60.f, 0.6f, 0.2f);
				if (Level >= 3) SpawnChargeRing(World, Ground, Color, 120.f, 0.4f);
			}
			else if (EventName == FName(TEXT("StrongAttack")))
			{
				SpawnHitSpark(World, Caster->GetActorLocation(), Color, 1.5f);
				SpawnLine(Caster, Forward, Color, 300.f, 60.f, 0.65f, 0.2f);
			}
			else if (EventName == FName(TEXT("Blink")))
			{
				SpawnHitSpark(World, Caster->GetActorLocation(), Color, 1.f);
				SpawnLine(Caster, Forward, Color, FMath::Max(50.f, Cfg.MoveFactor), 60.f, 0.6f, 0.15f);
			}
			return;
		}
		if (GlyphID == FName(TEXT("Gravel")))
		{
			if (EventName == FName(TEXT("Burrow")))
			{
				SpawnChargeRing(World, Ground, Color, 100.f, FMath::Max(0.2f, Cfg.EffectTime));
			}
			else if (EventName == FName(TEXT("Emerge")) || EventName == FName(TEXT("EmergeEarly")))
			{
				SpawnBurst(World, Ground, Color, Level >= 3 ? 200.f : 120.f, 0.55f, 0.3f);
			}
			return;
		}
		if (GlyphID == FName(TEXT("Slab")))
		{
			if (EventName == FName(TEXT("Guard")))
			{
				if (IsValid(Glyph->GreyVfxShield)) Glyph->GreyVfxShield->Destroy();
				Glyph->GreyVfxShield = SpawnShieldFan(Caster, Color, 80.f, 90.f, 60.f, 0.4f, 2.f);
			}
			else if (EventName == FName(TEXT("Bash")) || EventName == FName(TEXT("BashHit")))
			{
				if (IsValid(Glyph->GreyVfxShield)) Glyph->GreyVfxShield->Destroy();
				Glyph->GreyVfxShield = nullptr;
				SpawnArc(Caster, Color, FMath::Max(100.f, Cfg.CollisionSize.X), 90.f, 0.5f, 0.2f);
			}
			else if (EventName == FName(TEXT("Counter")) || EventName == FName(TEXT("Block")))
			{
				if (IsValid(Glyph->GreyVfxShield)) Glyph->GreyVfxShield->Destroy();
				Glyph->GreyVfxShield = SpawnShieldSphere(Caster, Color, 150.f, 0.35f, FMath::Max(0.1f, Cfg.EffectTime));
			}
			else if (EventName == FName(TEXT("CounterSuccess")))
			{
				if (IsValid(Glyph->GreyVfxShield)) Glyph->GreyVfxShield->Destroy();
				Glyph->GreyVfxShield = nullptr;
				SpawnBurst(World, Ground, Color, FMath::Max(100.f, Cfg.CollisionSize.X), 0.6f, 0.35f);
				if (Level >= 3) SpawnShieldSphere(Caster, Color, 100.f, 0.3f, 3.f);
			}
			else if (EventName == FName(TEXT("BlockSuccess")))
			{
				if (IsValid(Glyph->GreyVfxShield)) Glyph->GreyVfxShield->Destroy();
				Glyph->GreyVfxShield = nullptr;
				SpawnBurst(World, Ground, Color, 120.f, 0.6f, 0.35f);
				if (Level >= 3) SpawnShieldSphere(Caster, Color, 100.f, 0.3f, 3.f);
			}
			return;
		}
		if (GlyphID == FName(TEXT("Terracotta")))
		{
			if (EventName == FName(TEXT("Flip")))
			{
				SpawnLine(Caster, -Forward, Color, FMath::Max(50.f, Cfg.MoveFactor), 60.f, 0.55f, 0.25f);
			}
			return;
		}
		if (GlyphID == FName(TEXT("TideMist")))
		{
			if (EventName == FName(TEXT("Breath")))
			{
				static const float ConeAngles[3] = { 60.f, 90.f, 90.f };
				SpawnArc(Caster, Color, FMath::Max(100.f, Cfg.CollisionSize.X), ConeAngles[Level - 1], 0.25f, 0.5f);
			}
			else if (EventName == FName(TEXT("Ghost")))
			{
				SpawnShieldSphere(Caster, Color, 80.f, 0.3f, 0.5f);
				SpawnChargeRing(World, Ground, Color, 100.f, 0.5f);
			}
			else if (EventName == FName(TEXT("EmergeEarly")))
			{
				SpawnBurst(World, Ground, Color, 120.f, 0.4f, 0.3f);
			}
			return;
		}
		if (GlyphID == FName(TEXT("Echo")))
		{
			if (EventName == FName(TEXT("Wave")))
			{
				SpawnArc(Caster, Color, 200.f, 90.f, 0.4f, 0.15f);
			}
			else if (EventName == FName(TEXT("Blast")))
			{
				SpawnArc(Caster, Color, 200.f, 90.f, 0.5f, 0.2f);
				SpawnBurst(World, Ground, Color, 120.f, 0.5f, 0.3f);
			}
			else if (EventName == FName(TEXT("Backfly")))
			{
				SpawnLine(Caster, -Forward, Color, FMath::Max(50.f, Cfg.MoveFactor), 60.f, 0.55f, 0.25f);
			}
			return;
		}
		if (GlyphID == FName(TEXT("BeaconFire")))
		{
			if (EventName == FName(TEXT("Leap")))
			{
				SpawnLine(Caster, -Forward, Color, 300.f, 60.f, 0.55f, 0.25f);
			}
			else if (EventName == FName(TEXT("Missile")))
			{
				SpawnBurst(World, Ground, Color, 80.f, 0.55f, 0.3f);
			}
			return;
		}
	}
}
