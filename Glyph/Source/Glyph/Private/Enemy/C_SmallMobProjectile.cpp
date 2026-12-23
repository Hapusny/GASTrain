// Fill out your copyright notice in the Description page of Project Settings.


#include "Enemy/C_SmallMobProjectile.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Ability/C_Tags.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Glyph/VFX/GreyVfx.h"
#include "GlyphLog.h"
#include "Materials/MaterialInterface.h"
#include "Player/C_PlayerCharacter.h"
#include "UObject/ConstructorHelpers.h"

AC_SmallMobProjectile::AC_SmallMobProjectile()
{
	PrimaryActorTick.bCanEverTick = false;
	InitialLifeSpan = 5.f;

	Collision = CreateDefaultSubobject<USphereComponent>("Collision");
	Collision->InitSphereRadius(16.f);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Collision->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Collision->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	Collision->OnComponentBeginOverlap.AddDynamic(this, &ThisClass::HandleOverlap);
	Collision->OnComponentHit.AddDynamic(this, &ThisClass::HandleHit);
	RootComponent = Collision;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>("Mesh");
	Mesh->SetupAttachment(Collision);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetRelativeScale3D(FVector(0.15f));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereMesh.Succeeded())Mesh->SetStaticMesh(SphereMesh.Object);

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (BasicMaterial.Succeeded())Mesh->SetMaterial(0, BasicMaterial.Object);

	ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>("ProjectileMovement");
	ProjectileMovement->UpdatedComponent = Collision;
	ProjectileMovement->InitialSpeed = 0.f;
	ProjectileMovement->MaxSpeed = 4000.f;
	ProjectileMovement->bRotationFollowsVelocity = true;
	ProjectileMovement->ProjectileGravityScale = 0.f;
}

void AC_SmallMobProjectile::InitProjectile(float InDamage, EGlyphAttribute InAttribute,
	TSubclassOf<UGameplayEffect> InDamageEffect, AActor* InSource, float InSpeed, const FLinearColor& InColor)
{
	Damage = FMath::Max(0.f, InDamage);
	Attribute = InAttribute;
	DamageEffect = InDamageEffect;
	SourceActor = InSource;

	//敌人开发：弹体按射手类型色上色（灰盒 Unlit 材质；材质缺失自动回退）
	if (IsValid(Mesh))
	{
		GreyVfx::MakeGreyMID(Mesh, EGreyMaterialKind::Unlit, InColor, 1.f, 3.f);
	}

	if (IsValid(ProjectileMovement))
	{
		const float Speed = FMath::Max(0.f, InSpeed);
		ProjectileMovement->InitialSpeed = Speed;
		ProjectileMovement->MaxSpeed = Speed;
		ProjectileMovement->Velocity = GetActorForwardVector() * Speed;
	}
}

void AC_SmallMobProjectile::HandleOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	//只伤害玩家，避免小怪之间误伤
	AC_PlayerCharacter* Player = Cast<AC_PlayerCharacter>(OtherActor);
	if (!IsValid(Player))return;

	if (IsValid(DamageEffect))
	{
		UAbilitySystemComponent* TargetASC = Player->GetAbilitySystemComponent();
		if (IsValid(TargetASC))
		{
			FGameplayEffectContextHandle ContextHandle = TargetASC->MakeEffectContext();
			ContextHandle.AddSourceObject(SourceActor.IsValid() ? static_cast<UObject*>(SourceActor.Get()) : this);

			FGameplayEffectSpecHandle SpecHandle = TargetASC->MakeOutgoingSpec(DamageEffect, 1.f, ContextHandle);
			if (SpecHandle.IsValid())
			{
				UAbilitySystemBlueprintLibrary::AssignTagSetByCallerMagnitude(SpecHandle, CTags::Datas::Damage, Damage);

				FGameplayTag ElementTag;
				switch (Attribute)
				{
				case EGlyphAttribute::Fire:  ElementTag = CTags::Datas::Elements::Fire; break;
				case EGlyphAttribute::Water: ElementTag = CTags::Datas::Elements::Water; break;
				case EGlyphAttribute::Wind:  ElementTag = CTags::Datas::Elements::Wind; break;
				case EGlyphAttribute::Soil:  ElementTag = CTags::Datas::Elements::Soil; break;
				default: break;
				}
				if (ElementTag.IsValid())SpecHandle.Data->DynamicAssetTags.AddTag(ElementTag);

				TargetASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
			}
		}
	}
	else
	{
		UE_LOG(LogGlyph, Warning, TEXT("%s hit player but DamageEffect is not configured"), *GetNameSafe(this));
	}

	UE_LOG(LogGlyph, Verbose, TEXT("%s projectile hit %s (Damage=%.1f)"), *GetNameSafe(this), *GetNameSafe(Player), Damage);
	Destroy();
}

void AC_SmallMobProjectile::HandleHit(UPrimitiveComponent* HitComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComponent, FVector NormalImpulse, const FHitResult& Hit)
{
	UE_LOG(LogGlyph, Verbose, TEXT("%s projectile blocked by %s; destroyed"), *GetNameSafe(this), *GetNameSafe(OtherActor));
	Destroy();
}
