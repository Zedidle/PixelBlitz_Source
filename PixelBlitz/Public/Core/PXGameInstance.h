// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "PXGameInstance.generated.h"


UENUM(BlueprintType)
enum class ELevelType : uint8
{
	None UMETA(DisplayName = "无"),
	Race UMETA(DisplayName = "战斗竞速"),
	Arena UMETA(DisplayName = "竞技场")
};


UCLASS()
class PIXELBLITZ_API UPXGameInstance : public UGameInstance
{
	GENERATED_BODY()

	FName GuideLevelName = "L_NewGuide";
	FName HomeLevelName = "L_Home";
	
public:

	UFUNCTION(BlueprintCallable, BlueprintPure, Category=GameplayFlow)
	bool InGuideLevel();
	
	UFUNCTION(BlueprintCallable, BlueprintPure, Category=GameplayFlow)
	bool InHome();
	
	UPROPERTY(BlueprintReadWrite, Category = "Game")
	bool bGameStarted = false;

	UPROPERTY(BlueprintReadWrite, Category = "Game")
	ELevelType LevelType = ELevelType::Race;
	
	// 金币经济：离开关卡回主菜单前的幂等结算入口。供 W_GameToMainMenu 的 ToMainMenu 在切关卡前调用——
	// ESC 暂停菜单退出原本直接 OpenLevel(L_Begin)，绕过 ToHome/通关结算，钱包里的金币不进罐。
	// 只做结算不改关卡流程：钱包（Round+Just）×100% 入罐并清零（主动退出无死亡税）；
	// 幂等（Wallet<=0 时无副作用），即使与其它结算点（通关/死亡/ToHome）重复调用也不会双入账。
	UFUNCTION(BlueprintCallable, Category="GoldEconomy")
	void SettleWalletToBank();

	UFUNCTION(BlueprintCallable, Category=GameplayFlow)
	void ToHome();
	
	UFUNCTION(BlueprintCallable, Category=GameplayFlow)
	void StartNewGuide();
	
	UFUNCTION(BlueprintCallable, Category=GameplayFlow)
	void StartNewGame(FString LevelTableName);

	UFUNCTION(BlueprintCallable, Category=GameplayFlow)
	void StartGame();

	
	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Game")
	FName GetCurLevelName(bool Continue);
	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Game")
	FName GetCurLevelName_Simple(bool Next);
	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Game")
	FName GetCurLevelNameByNum(int Num);



	
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Game")
	void GetTotalUseTime(float& usetime, bool& newrecord);
	
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "Game")
	void OnPlayerDead(bool& End);
	
};
