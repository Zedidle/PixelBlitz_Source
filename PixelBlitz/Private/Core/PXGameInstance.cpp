// Fill out your copyright notice in the Description page of Project Settings.


#include "Core/PXGameInstance.h"

#include "Core/PXSaveGameSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetStringLibrary.h"
#include "PixelBlitz/PixelBlitz.h"
#include "Settings/Config/PXCustomSettings.h"
#include "Settings/Config/PXResourceDataAsset.h"
#include "Sound/SoundCue.h"
#include "Subsystems/DataTableSubsystem.h"
#include "Utilitys/GoldEconomyFuncLib.h"
#include "Utilitys/PXGameplayStatics.h"
#include "Utilitys/SoundFuncLib.h"

bool UPXGameInstance::InGuideLevel()
{
	// 教程局与正式局共用 L_Main 地图，地图名无法区分，按 Main 存档归属域判定
	// （StartNewGuide 会把 OwnerDomain 置为 Guide，正式开局置为 Race/Arena）
	UPXSaveGameSubsystem* PXSG = GetSubsystem<UPXSaveGameSubsystem>();
	return PXSG && PXSG->GetMainData() && PXSG->GetMainData()->OwnerDomain == ESaveDomain::Guide;
}

bool UPXGameInstance::InHome()
{
	// 按当前世界名判定，不再读取 Main 存档（L_Home2/L_Home3 等主城变体一并命中）
	return UGameplayStatics::GetCurrentLevelName(this).Contains(HomeLevelName.ToString());
}

void UPXGameInstance::SettleWalletToBank()
{
	// 主动退出（ESC 回主菜单）：随身钱包 100% 入罐，无死亡税。
	// 走 UGoldEconomyFuncLib 统一结算，幂等——ToHome/通关/死亡那条链若已结算过（钱包清零），这里再调不会重复入账。
	UGoldEconomyFuncLib::SettleRunGoldToBank(this, false);
}

void UPXGameInstance::ToHome()
{
	UPXSaveGameSubsystem* PXSG = GetSubsystem<UPXSaveGameSubsystem>();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(PXSG)
	
	// 金币经济：任何「回到局外」路径都先把随身钱包全额入罐（100%，无死亡税）——
	// Main_TotalInit 会清空 Main 存档，不先结算会丢钱；钱包为 0 时幂等无副作用
	UGoldEconomyFuncLib::SettleRunGoldToBank(this, false);

	PXSG->Main_TotalInit(ESaveDomain::Home);
	PXSG->GetMainData()->RemLevels.Add(HomeLevelName);
	
	PXSG->SaveMainData();
	
	UGameplayStatics::OpenLevel(GetWorld(), "L_Home");
}

void UPXGameInstance::StartNewGuide()
{
	UPXSaveGameSubsystem* PXSG = GetSubsystem<UPXSaveGameSubsystem>();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(PXSG)
	
	// 金币经济：开始教程前先把旧局随身钱包全额入罐（Main_TotalInit 会清空钱包，幂等）
	UGoldEconomyFuncLib::SettleRunGoldToBank(this, false);

	PXSG->Main_TotalInit(ESaveDomain::Guide);
	PXSG->GetMainData()->RemLevels.Add(GuideLevelName);
	PXSG->GetMainData()->CurCharacterName = "1"; // 默认红发剑客作为新手角色
	
	PXSG->SaveMainData();
	
	UGameplayStatics::OpenLevel(GetWorld(), "L_Main");
}


void UPXGameInstance::StartNewGame(FString LevelTableName)
{
	UPXSaveGameSubsystem* PXSG = GetSubsystem<UPXSaveGameSubsystem>();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(PXSG)

	UDataTableSubsystem* DataTableSubsystem = GetSubsystem<UDataTableSubsystem>();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(DataTableSubsystem)
	
	UDataTable* LevelData = DataTableSubsystem->GetDataTable(LevelTableName);
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(LevelData)
	
	// 金币经济：开新局前先把旧局遗留的随身钱包全额入罐（幂等；正常通关/死亡流程钱包已清零，此处只兜「中途弃局再开局」的漏）
	UGoldEconomyFuncLib::SettleRunGoldToBank(this, false);

	PXSG->Main_TotalInit(LevelType == ELevelType::Arena ? ESaveDomain::Arena : ESaveDomain::Race);

	PXSG->GetMainData()->RemLevels.Empty();

	// 行 = 关卡序号（L1_Race…L5_Race），行内 LevelInstanceNames = 同规模/同难度候选池
	// 推进键 = 行名（候选池允许跨行重叠，实例名不能作键）；运行时加载该行时随机加载其一
	struct FLevelRowEntry
	{
		FName RowName;
		FLevelData Data;
	};
	TArray<FLevelRowEntry> LevelRows;
	for (const FName& RowName : LevelData->GetRowNames())
	{
		if (const FLevelData* RowData = LevelData->FindRow<FLevelData>(RowName, TEXT("StartNewGame")))
		{
			LevelRows.Add({RowName, *RowData});
		}
	}

	LevelRows.Sort([](const FLevelRowEntry& A, const FLevelRowEntry& B)
	{
		if (A.Data.LevelOrder != B.Data.LevelOrder)
		{
			if (A.Data.LevelOrder == INDEX_NONE)
			{
				return false;
			}

			if (B.Data.LevelOrder == INDEX_NONE)
			{
				return true;
			}

			return A.Data.LevelOrder < B.Data.LevelOrder;
		}

		return A.RowName.ToString() < B.RowName.ToString();
	});
	for (const FLevelRowEntry& Row : LevelRows)
	{
		if (Row.Data.LevelInstanceNames.IsEmpty())
		{
			UE_LOG(LogTemp, Warning, TEXT("[StartNewGame] 行无有效 LevelInstanceNames，跳过: %s"), *Row.RowName.ToString());
			continue;
		}
		PXSG->GetMainData()->RemLevels.Add(Row.RowName);
	}
	
	// 金币经济：新局开局从存钱罐带入随身钱包（受 DefaultCarryGoldCap 上限约束，罐同步扣减；教程/主城局不调用此函数故不带入）
	UGoldEconomyFuncLib::CarryGoldFromBankAtRunStart(this);

	PXSG->SaveMainData();
	PXSG->SaveBasicBuildData();

	StartGame();
}

void UPXGameInstance::StartGame()
{
	UGameplayStatics::OpenLevel(GetWorld(), "L_Main");
}

FName UPXGameInstance::GetCurLevelName(bool Continue)
{
	UPXSaveGameSubsystem* SaveGameSubsystem = GetSubsystem<UPXSaveGameSubsystem>();
	if (!SaveGameSubsystem) return FName();

	UPXMainSaveGame* MainSaveGame = SaveGameSubsystem->GetMainData();
	if (!MainSaveGame) return FName();

	
	if (Continue)
	{
		return MainSaveGame->CurLevelName;
	}

	if (MainSaveGame->RemLevels.Num() == 0) return "";
	
	if (MainSaveGame->RemLevels.Num() == 1)
	{
		MainSaveGame->CurLevelName = MainSaveGame->RemLevels[0];
	}
	else
	{
		const FString s0 = UKismetStringLibrary::GetSubstring(MainSaveGame->RemLevels[0].ToString(), 1, 1);
		float v0 = FCString::Atod(*s0);

		const FString s1 = UKismetStringLibrary::GetSubstring(MainSaveGame->RemLevels[1].ToString(), 1, 1);
		float v1 = FCString::Atod(*s1);

		// 行名第 2 位非数字时 v0/v1 为 0，分母为 0 会得到 NaN 使 FRand()>NaN 恒 false、总选第二项；回退等权重
		const float Denominator = v0 + v1;
		const float r = Denominator > 0.f ? v0 / Denominator : 0.5f;
		if (FMath::FRand() > r)
		{
			MainSaveGame->CurLevelName = MainSaveGame->RemLevels[0];
		}
		else
		{
			MainSaveGame->CurLevelName = MainSaveGame->RemLevels[1];
		}
	}
	
	MainSaveGame->CurLevel++;
	MainSaveGame->RemLevels.Remove(MainSaveGame->CurLevelName);
	return MainSaveGame->CurLevelName;
	
}

FName UPXGameInstance::GetCurLevelName_Simple(bool Next)
{
	UPXSaveGameSubsystem* SaveGameSubsystem = GetSubsystem<UPXSaveGameSubsystem>();
	if (!SaveGameSubsystem) return FName();

	UPXMainSaveGame* MainSaveGame = SaveGameSubsystem->GetMainData();
	if (!MainSaveGame) return FName();
	
	if (MainSaveGame->RemLevels.Num() == 0) return FName();

	if (Next)
	{
		MainSaveGame->CurLevel++;
		MainSaveGame->RemLevels.RemoveAt(0);
	}

	if (!MainSaveGame->RemLevels.IsValidIndex(0)) return FName();
	
	MainSaveGame->CurLevelName = MainSaveGame->RemLevels[0];
	return MainSaveGame->CurLevelName;
}

FName UPXGameInstance::GetCurLevelNameByNum(int Num)
{
	UPXSaveGameSubsystem* SaveGameSubsystem = GetSubsystem<UPXSaveGameSubsystem>();
	if (!SaveGameSubsystem) return FName();

	UPXMainSaveGame* MainSaveGame = SaveGameSubsystem->GetMainData();
	if (!MainSaveGame) return FName();

	FName NewLevelName = FName();
	
	for (auto& LevelName : MainSaveGame->RemLevels)
	{
		if (LevelName.ToString().Contains( FString::FromInt(Num) ))
		{
			MainSaveGame->CurLevel++;
			NewLevelName = LevelName;
			break;
		}
	}
	
	MainSaveGame->RemLevels.Remove(NewLevelName);
	return NewLevelName;
}

void UPXGameInstance::GetTotalUseTime(float& usetime, bool& newrecord)
{
	UPXSaveGameSubsystem* SaveGameSubsystem = GetSubsystem<UPXSaveGameSubsystem>();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(SaveGameSubsystem)
	UPXMainSaveGame* MainSaveGame = SaveGameSubsystem->GetMainData();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(MainSaveGame)
	UPXAchievementsSaveGame* AchievementsSaveGame = SaveGameSubsystem->GetAchievementsData();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(AchievementsSaveGame);
	
	float Time = 0;
	for (float r : MainSaveGame->Results)
	{
		Time += r;
	}

	if (MainSaveGame->Results.IsEmpty())
	{
		newrecord = false;
		usetime = 0.0f;
		return;
	}

	newrecord = AchievementsSaveGame->TotalUseTime < 0.0f || AchievementsSaveGame->TotalUseTime > Time;
	if (newrecord)
	{
		AchievementsSaveGame->TotalUseTime = Time;
	}
	usetime = Time;
}

void UPXGameInstance::OnPlayerDead_Implementation(bool& End)
{
	UPXSaveGameSubsystem* SaveGameSubsystem = GetSubsystem<UPXSaveGameSubsystem>();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(SaveGameSubsystem);
	UPXMainSaveGame* MainSaveGame = SaveGameSubsystem->GetMainData();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(MainSaveGame);
	
	const UPXCustomSettings* Settings = GetDefault<UPXCustomSettings>();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(Settings)

	const UPXResourceDataAsset* ResourceDataAsset = Settings->ResourceDataAsset.LoadSynchronous();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(ResourceDataAsset)
	

	if (USoundCue* SC_OnDie = ResourceDataAsset->SC_OnDie.LoadSynchronous())
	{
		USoundFuncLib::PlaySound2D(SC_OnDie);
	}
	
	
	MainSaveGame->DieTimes++;
	MainSaveGame->RemLife--;

	End = MainSaveGame->RemLife == -1;

	if (End)
	{
		// 5 命耗尽退出闯关：死亡结算——随身钱包(含带入部分)按 50% 入罐；解锁逃税天赋(Ability.TaxEvade)后 100%
		UGoldEconomyFuncLib::SettleRunGoldToBank(this, true);
	}
}
