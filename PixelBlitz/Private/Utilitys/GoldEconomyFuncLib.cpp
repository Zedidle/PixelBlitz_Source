// Fill out your copyright notice in the Description page of Project Settings.


#include "Utilitys/GoldEconomyFuncLib.h"

#include "Character/BasePXCharacter.h"
#include "Character/Components/BuffComponent.h"
#include "Core/PXSaveGameSubSystemFuncLib.h"
#include "Engine/GameEngine.h"
#include "Engine/World.h"
#include "GameplayTagContainer.h"
#include "Item/PickupGoldCoin.h"
#include "Kismet/GameplayStatics.h"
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

	// 携带量阶梯 Buff 统一刷新（金币为剑=CurAttackValue，金币为风=CurSpeed）：
	// 目标加成 = min(携带量/GoldPerStep, MaxSteps) 档 × PercentPerStep
	// （测试期 10 币一档 +10%、30 币封顶 30%；正式版改 GoldCarryTuning 两常量即可，剑/风共用）。
	// Percent 语义走 BuffComponent::UpdateAttribute 重算（Cur = Basic×(1+Pct)+Val），与 Warmup/踏击同一条管线。
	// 百分比未变化时直接返回，防止每次拾币 RemoveBuff→Add 导致 Buff 图标闪烁。
	void RefreshGoldCarryBuff(const UObject* WorldContext, const FName TagName, const EPXAttribute Attribute)
	{
		UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
		ABasePXCharacter* PXCharacter = World ? Cast<ABasePXCharacter>(UGameplayStatics::GetPlayerCharacter(World, 0)) : nullptr;
		if (!PXCharacter || !PXCharacter->BuffComponent)
		{
			return; // 开局带入时角色可能尚未生成，等 ReadyToStart 兜底
		}

		const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(TagName, false);
		if (!Tag.IsValid())
		{
			return;
		}

		UBuffComponent* BuffComponent = PXCharacter->BuffComponent;

		// 天赋未选中 → 清残留（选中状态中途改存档等边缘情况）
		if (!IsGoldTalentChosen(WorldContext, TagName))
		{
			if (BuffComponent->BuffExist(Tag))
			{
				BuffComponent->RemoveBuff(Tag);
			}
			return;
		}

		const UPXMainSaveGame* MainSave = UPXSaveGameSubSystemFuncLib::GetMainData(WorldContext);
		const int Carried = MainSave ? MainSave->RoundGoldNum + MainSave->JustPickedGolds : 0;
		const int Steps = FMath::Min(GoldCarryTuning::MaxSteps, Carried / GoldCarryTuning::GoldPerStep);
		const float TargetPercent = Steps * GoldCarryTuning::PercentPerStep;

		const float CurrentPercent = BuffComponent->GetAttributeEffectByTag(Tag, Attribute).EffectedPercent;
		if (FMath::IsNearlyEqual(CurrentPercent, TargetPercent, KINDA_SMALL_NUMBER))
		{
			return;
		}

		// 全量重挂：RemoveBuff 同步清图标 + 属性注册表，再按新百分比施加（Value=0 纯百分比加成）
		BuffComponent->RemoveBuff(Tag);
		if (Steps > 0)
		{
			BuffComponent->AddAttributeEffect(Tag, Attribute, false, TargetPercent, 0.f);
			BuffComponent->AddBuffByTag(Tag); // BuffOnWidget 表无该 Tag 行时静默无图标，不报错
		}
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

bool UGoldEconomyFuncLib::HasGoldShieldTalent(const UObject* WorldContext)
{
	// 本局选中即生效（ChosenTalents）；扣款拦截在 OnHPChanged 非致命伤分支（BasePXCharacter）
	return IsGoldTalentChosen(WorldContext, FName("Ability.GoldShield"));
}

int UGoldEconomyFuncLib::GetCarriedGold(const UObject* WorldContext)
{
	const UPXMainSaveGame* MainSave = UPXSaveGameSubSystemFuncLib::GetMainData(WorldContext);
	return MainSave ? MainSave->RoundGoldNum + MainSave->JustPickedGolds : 0;
}

void UGoldEconomyFuncLib::RefreshGoldSwordBuff(const UObject* WorldContext)
{
	RefreshGoldCarryBuff(WorldContext, FName("Ability.GoldSword"), EPXAttribute::CurAttackValue);
}

void UGoldEconomyFuncLib::RefreshGoldWindBuff(const UObject* WorldContext)
{
	RefreshGoldCarryBuff(WorldContext, FName("Ability.GoldWind"), EPXAttribute::CurSpeed);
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

	// 携带量下降 → 金币为剑/风阶梯加成可能跌档
	RefreshGoldCarryBuff(WorldContext, FName("Ability.GoldSword"), EPXAttribute::CurAttackValue);
	RefreshGoldCarryBuff(WorldContext, FName("Ability.GoldWind"), EPXAttribute::CurSpeed);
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

	// 带入金币即时参与阶梯加成（角色未生成时内部 no-op，ReadyToStart 兜底）
	RefreshGoldCarryBuff(WorldContext, FName("Ability.GoldSword"), EPXAttribute::CurAttackValue);
	RefreshGoldCarryBuff(WorldContext, FName("Ability.GoldWind"), EPXAttribute::CurSpeed);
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

int UGoldEconomyFuncLib::ScatterGoldPickups(const UObject* WorldContext, int TotalGold, FVector CenterLocation)
{
	if (TotalGold <= 0 || !WorldContext)
	{
		return 0;
	}

	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	// 金币拾取物走敌人掉金同一个 BP 类（B_PickUpItem_Gold，须 reparent 到 C++ APickupGoldCoin：
	// 拾取入账 JustPickedGolds += DeterminedGoldNum 在 C++；面额唯一输入 = RandomGoldNumRange，
	// 本函数对每枚设 (N,N) 精确指定，敌人掉金不设值走默认 (1,10) 随机）。
	// BP 未 reparent 时撒币失败只报错不崩溃——先改 BP 父类再测试金钱盾
	UClass* CoinClass = LoadObject<UClass>(nullptr, TEXT("/Game/Pixel2D/Blueprints/Items/Pickup/B_PickUpItem_Gold.B_PickUpItem_Gold_C"));
	if (!World || !CoinClass)
	{
		UE_LOG(LogTemp, Error, TEXT("[GoldEconomy] 金钱盾散落金币失败: World=%s CoinClass=%s"),
			*GetNameSafe(World), *GetNameSafe(CoinClass));
		return 0;
	}
	if (!CoinClass->IsChildOf(APickupGoldCoin::StaticClass()))
	{
		UE_LOG(LogTemp, Error, TEXT("[GoldEconomy] %s 未 reparent 到 APickupGoldCoin（拾取入账在 C++），先在编辑器改 BP 父类再测"),
			*CoinClass->GetName());
		return 0;
	}

	// 生成逻辑（2026-12-03 用户定稿，逐枚掷骰+余量截断）：掷骰范围 = 金币类默认 RandomGoldNumRange
	// （BP 可配，默认 1~10，从 CDO 读），每枚面额 = min(掷骰值, 剩余额)，扣完为止。
	// 例：3 金 → 3（8/10 概率一枚搞定）或 1+2 / 2+1 / 1+1+1；总额由构造严格守恒（余量归零才停）
	const APickupGoldCoin* CoinCDO = Cast<APickupGoldCoin>(CoinClass->GetDefaultObject());
	const FVector2D RollRange = CoinCDO ? CoinCDO->RandomGoldNumRange : FVector2D(1.0, 10.0);
	const int RollMin = FMath::Max(1, static_cast<int32>(FMath::Min(RollRange.X, RollRange.Y)));
	const int RollMax = FMath::Max(RollMin, static_cast<int32>(FMath::Max(RollRange.X, RollRange.Y)));

	int Remaining = TotalGold;
	int SpawnedGold = 0;
	int NumCoins = 0;
	while (Remaining > 0)
	{
		const int CoinValue = FMath::Min(FMath::RandRange(RollMin, RollMax), Remaining);
		// 玩家脚下随机圆环散开；物品自带上抛弹跳物理（SetVelocityOnSpawn）与落地贴地（Tick 模拟）
		const float Angle = FMath::FRandRange(0.f, UE_DOUBLE_PI);
		const float Radius = FMath::FRandRange(20.f, 60.f);
		const FVector SpawnLoc = CenterLocation + FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 30.f);
		const FTransform SpawnTransform(SpawnLoc);

		// Deferred：BeginPlay 前把面额指定为固定值（RandomGoldNumRange=(N,N)，X==Y 即固定），
		// FinishSpawning 触发 BeginPlay → 确定生成函数按范围生成精确 N，金币 BP 经事件回调按数额选翻书帧
		APickupGoldCoin* Coin = World->SpawnActorDeferred<APickupGoldCoin>(
			CoinClass, SpawnTransform, nullptr, nullptr,
			ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (!Coin)
		{
			continue;
		}
		Coin->RandomGoldNumRange = FVector2D(CoinValue, CoinValue);

		Coin->FinishSpawning(SpawnTransform);
		Coin->SetVelocityOnSpawn();
		Remaining -= CoinValue;
		SpawnedGold += CoinValue;
		++NumCoins;
	}

	UE_LOG(LogTemp, Log, TEXT("[GoldEconomy] 金钱盾散落: 总额=%d 实撒=%d 枚数=%d"), TotalGold, SpawnedGold, NumCoins);
	return SpawnedGold;
}
