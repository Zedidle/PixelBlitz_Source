// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "PXCustomStruct.h"
#include "PXBasicBuildSaveGame.generated.h"

struct FGameplayTag;

UCLASS()
class PIXELBLITZ_API UPXBasicBuildSaveGame : public USaveGame
{
	GENERATED_BODY()
public:
	
	// 存钱罐剩余金币，默认为 0，Demo为 80
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicBuild")
	int RemainGoldNum = 80;

	// 金币经济：开局携带上限（默认 50；只约束从存钱罐带入，局内拾取无上限；未来钱包扩容天赋/升级直接改这里）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicBuild")
	int DefaultCarryGoldCap = 50;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicBuild")
	TArray<FGameplayTag> ChosenTalents;


	// 当前累计可用天赋点，默认为 10，Demo为 50
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicBuild")
	int TotalTalentPoint = 50;

	// 天赋点最高上限
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicBuild")
	int MaxTalentPoint = 100;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicBuild")
	TArray<FGameplayTag> UnlockedAbilities;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicBuild")
	TArray<FGameplayTag> UnlockedTalents;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicBuild")
	TMap<EWeather, int> KillBOSSNum_InWeatherType;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicBuild")
	int TotalPickupGolds = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicBuild")
	int TotalDeathNum = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicBuild")
	int TotalPerfectDodgeTimes = 0;
};
