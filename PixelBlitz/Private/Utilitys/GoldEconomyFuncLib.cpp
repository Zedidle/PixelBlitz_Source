// Fill out your copyright notice in the Description page of Project Settings.


#include "Utilitys/GoldEconomyFuncLib.h"

#include "Core/PXSaveGameSubSystemFuncLib.h"
#include "GameplayTagContainer.h"
#include "SaveGame/PXBasicBuildSaveGame.h"
#include "SaveGame/PXMainSaveGame.h"

int UGoldEconomyFuncLib::GetBankGold(const UObject* WorldContext)
{
	const UPXBasicBuildSaveGame* BasicBuildSave = UPXSaveGameSubSystemFuncLib::GetBasicBuildData(WorldContext);
	return BasicBuildSave ? BasicBuildSave->RemainGoldNum : 0;
}

int UGoldEconomyFuncLib::GetCarryGoldCap(const UObject* WorldContext)
{
	const UPXBasicBuildSaveGame* BasicBuildSave = UPXSaveGameSubSystemFuncLib::GetBasicBuildData(WorldContext);
	return BasicBuildSave ? BasicBuildSave->DefaultCarryGoldCap : 0;
}

bool UGoldEconomyFuncLib::HasTaxEvadeTalent(const UObject* WorldContext)
{
	const UPXBasicBuildSaveGame* BasicBuildSave = UPXSaveGameSubSystemFuncLib::GetBasicBuildData(WorldContext);
	if (!BasicBuildSave)
	{
		return false;
	}

	// ErrorIfNotFound=false：天赋 GA 未实装/Tag 未注册时不刷错误日志，判定为未解锁
	const FGameplayTag TaxEvadeTag = FGameplayTag::RequestGameplayTag(FName("Ability.TaxEvade"), false);
	return TaxEvadeTag.IsValid() && BasicBuildSave->UnlockedTalents.Contains(TaxEvadeTag);
}

int UGoldEconomyFuncLib::CarryGoldFromBankAtRunStart(const UObject* WorldContext)
{
	UPXMainSaveGame* MainSave = UPXSaveGameSubSystemFuncLib::GetMainData(WorldContext);
	UPXBasicBuildSaveGame* BasicBuildSave = UPXSaveGameSubSystemFuncLib::GetBasicBuildData(WorldContext);
	if (!MainSave || !BasicBuildSave)
	{
		return 0;
	}

	// 带入 = 从罐取出：钱进入局内后即暴露于死亡税（带入 50 死亡只回 25），故开局即扣罐
	const int Carried = FMath::Min(BasicBuildSave->RemainGoldNum, FMath::Max(0, BasicBuildSave->DefaultCarryGoldCap));
	BasicBuildSave->RemainGoldNum -= Carried;
	MainSave->RoundGoldNum = Carried;
	MainSave->JustPickedGolds = 0;

	UPXSaveGameSubSystemFuncLib::SaveMainData(WorldContext);
	UPXSaveGameSubSystemFuncLib::SaveBasicBuildData(WorldContext);

	UE_LOG(LogTemp, Log, TEXT("[GoldEconomy] 开局带入: 罐余额=%d 上限=%d 带入=%d"),
		BasicBuildSave->RemainGoldNum + Carried, BasicBuildSave->DefaultCarryGoldCap, Carried);
	return Carried;
}

void UGoldEconomyFuncLib::MergePickedGoldToWallet(const UObject* WorldContext)
{
	UPXMainSaveGame* MainSave = UPXSaveGameSubSystemFuncLib::GetMainData(WorldContext);
	UPXBasicBuildSaveGame* BasicBuildSave = UPXSaveGameSubSystemFuncLib::GetBasicBuildData(WorldContext);
	if (!MainSave || !BasicBuildSave)
	{
		return;
	}

	MainSave->RoundGoldNum += MainSave->JustPickedGolds;
	BasicBuildSave->TotalPickupGolds += MainSave->JustPickedGolds; // 生命周期统计：只数局内拾取，带入部分不计
	MainSave->JustPickedGolds = 0;

	UPXSaveGameSubSystemFuncLib::SaveMainData(WorldContext);
	UPXSaveGameSubSystemFuncLib::SaveBasicBuildData(WorldContext);
}

int UGoldEconomyFuncLib::SettleRunGoldToBank(const UObject* WorldContext, bool bDeath)
{
	UPXMainSaveGame* MainSave = UPXSaveGameSubSystemFuncLib::GetMainData(WorldContext);
	UPXBasicBuildSaveGame* BasicBuildSave = UPXSaveGameSubSystemFuncLib::GetBasicBuildData(WorldContext);
	if (!MainSave || !BasicBuildSave)
	{
		return 0;
	}

	const int Wallet = MainSave->RoundGoldNum + MainSave->JustPickedGolds;
	if (Wallet <= 0)
	{
		return 0; // 幂等：零钱包/重复结算不产生入罐
	}

	// 死亡且未解锁逃税 → 50%；通关或已逃税 → 100%
	const bool bTaxed = bDeath && !HasTaxEvadeTalent(WorldContext);
	const int Deposit = FMath::RoundToInt(Wallet * (bTaxed ? 0.5f : 1.0f));

	BasicBuildSave->RemainGoldNum += Deposit;
	MainSave->RoundGoldNum = 0;
	MainSave->JustPickedGolds = 0;

	UPXSaveGameSubSystemFuncLib::SaveMainData(WorldContext);
	UPXSaveGameSubSystemFuncLib::SaveBasicBuildData(WorldContext);

	UE_LOG(LogTemp, Log, TEXT("[GoldEconomy] 局结束结算: 钱包=%d 税率=%s 入罐=%d 罐余额=%d"),
		Wallet, bTaxed ? TEXT("50%") : TEXT("100%"), Deposit, BasicBuildSave->RemainGoldNum);
	return Deposit;
}
