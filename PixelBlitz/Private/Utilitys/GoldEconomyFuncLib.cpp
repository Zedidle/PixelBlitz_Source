// Fill out your copyright notice in the Description page of Project Settings.


#include "Utilitys/GoldEconomyFuncLib.h"

#include "Core/PXSaveGameSubSystemFuncLib.h"
#include "GameplayTagContainer.h"
#include "SaveGame/PXBasicBuildSaveGame.h"
#include "SaveGame/PXMainSaveGame.h"

namespace
{
	// 五个金币天赋统一的「是否生效」判定：本局选中（ChosenTalents），
	// 与 AbilityComponent::InitTalents() 遍历的数据源逐字一致。
	// 不读 UnlockedTalents（那是局外解锁，与本局是否携带无关）；不读 FTalent.Timing（表列仅配表语义）。
	bool IsGoldTalentChosen(const UObject* WorldContext, const FName TagName)
	{
		const UPXBasicBuildSaveGame* BasicBuildSave = UPXSaveGameSubSystemFuncLib::GetBasicBuildData(WorldContext);
		if (!BasicBuildSave)
		{
			return false;
		}
		const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(TagName, false);
		return Tag.IsValid() && BasicBuildSave->ChosenTalents.Contains(Tag);
	}
}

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
	// 本局选中即生效（ChosenTalents）；ErrorIfNotFound=false 避免 Tag 未注册时刷错误日志
	return IsGoldTalentChosen(WorldContext, FName("Ability.TaxEvade"));
}

bool UGoldEconomyFuncLib::HasGoldSubstituteTalent(const UObject* WorldContext)
{
	// 本局选中即生效（ChosenTalents）。Talent 表 Timing=死亡时 仅配表语义标注：
	// 标准 Dying 派发点在 SetDead(true) 之后且不带 HP 变化值，救不回死亡也算不出缺口，
	// 故实际拦截放在 OnHPChanged 致命伤分支之前。
	return IsGoldTalentChosen(WorldContext, FName("Ability.GoldSubstitute"));
}

bool UGoldEconomyFuncLib::TrySpendGold(const UObject* WorldContext, int Amount)
{
	UPXMainSaveGame* MainSave = UPXSaveGameSubSystemFuncLib::GetMainData(WorldContext);
	if (!MainSave)
	{
		return false;
	}
	if (Amount <= 0)
	{
		return true; // 无需扣款视为成功
	}

	// 事务性扣款：先实时拾取后随身钱包；不足时整笔回滚，一分不动
	const int OriginalJust = MainSave->JustPickedGolds;
	int Remaining = Amount;

	const int FromJust = FMath::Min(MainSave->JustPickedGolds, Remaining);
	MainSave->JustPickedGolds -= FromJust;
	Remaining -= FromJust;

	if (Remaining > MainSave->RoundGoldNum)
	{
		MainSave->JustPickedGolds = OriginalJust;
		UE_LOG(LogTemp, Log, TEXT("[GoldEconomy] 替身扣款失败: 需要=%d Just=%d Round=%d"),
			Amount, OriginalJust, MainSave->RoundGoldNum);
		return false;
	}
	MainSave->RoundGoldNum -= Remaining;

	UPXSaveGameSubSystemFuncLib::SaveMainData(WorldContext);
	UE_LOG(LogTemp, Log, TEXT("[GoldEconomy] 替身扣款: -%d (Just=%d Round=%d 余额=%d)"),
		Amount, MainSave->JustPickedGolds, MainSave->RoundGoldNum,
		MainSave->JustPickedGolds + MainSave->RoundGoldNum);
	return true;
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
