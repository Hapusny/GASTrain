// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "C_Pheromone.h"
#include "C_GameMode.generated.h"

class AC_EnemyBase;
class AC_EnemyCharacter;

/**
 * 
 */
UCLASS()
class GLYPH_API AC_GameMode : public AGameModeBase
{
	GENERATED_BODY()
	

public:
	virtual void BeginPlay()override;

	UFUNCTION(BlueprintCallable, Category = "C|GameMode|Enemy")
	AC_EnemyCharacter* SpawnEnemy(TSubclassOf<AC_EnemyCharacter> ActorClass,FVector Location, TArray<float>Values, TMap<TSubclassOf<UC_GlyphBase>, float>GlyphPool);

	UPROPERTY(EditDefaultsOnly, Category = "C|GameMode|Pheromone")
	TSubclassOf<AC_Pheromone> PheromoneClass;

	UFUNCTION(BlueprintCallable, Category = "C|GameMode|Pheromone")
	void SpawnPheromone(FVector Location, UClass* MarkedGlyphClass);

	UFUNCTION(BlueprintCallable, Category = "C|GameMode|Enemy")
	int32 GetEnemyCount()const;

	UFUNCTION(BlueprintCallable, Category = "C|GameMode|Enemy")
	void RemoveEnemy(AC_EnemyBase* Enemy);

	UFUNCTION(BlueprintImplementableEvent, Category = "C|GameMode|Enemy")
	void BP_WaveFinished();

private:
	//D1-1：计数覆盖小怪与刻印怪
	TArray<TWeakObjectPtr<AC_EnemyBase>>Enemys;

	//M-20：每个阶段只广播一次波次完成
	bool bWaveFinishedBroadcast = false;
};
