// Fill out your copyright notice in the Description page of Project Settings.


#include "Utilitys/GoldEconomyFuncLib.h"

#include "Character/BasePXCharacter.h"
#include "Character/Components/AbilityComponent.h"
#include "Core/PXSaveGameSubSystemFuncLib.h"
#include "Engine/GameEngine.h"
#include "Engine/World.h"
#include "GameplayTagContainer.h"
#include "Item/PickupGoldCoin.h"
#include "SaveGame/PXBasicBuildSaveGame.h"
#include "SaveGame/PXMainSaveGame.h"
#include "Subsystems/DataTableSubsystem.h"
#include "Engine/DataTable.h"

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
	// 本局选中即生效（ChosenTalents）。Talent 表 Timing=BeAttacked 仅配表语义标注：
	// 实际拦截在盾链防御技能 ADefenseSkill_GoldSubstitute::OnBeAttacked（致命伤代扣保 1 HP）。
	return IsGoldTalentChosen(WorldContext, FName("Ability.GoldSubstitute"));
}

bool UGoldEconomyFuncLib::HasGoldShieldTalent(const UObject* WorldContext)
{
	// 本局选中即生效（ChosenTalents）；扣款拦截在盾链防御技能 ADefenseSkill_GoldShield::OnBeAttacked（非致命伤代扣 10%）
	return IsGoldTalentChosen(WorldContext, FName("Ability.GoldShield"));
}

int UGoldEconomyFuncLib::GetCarriedGold(const UObject* WorldContext)
{
	const UPXMainSaveGame* MainSave = UPXSaveGameSubSystemFuncLib::GetMainData(WorldContext);
	return MainSave ? MainSave->RoundGoldNum + MainSave->JustPickedGolds : 0;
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

	// 扣款成功 → 随身金币变化，立即重算金币为剑/风阶梯（用户定稿 2026-12-04：扣款/撒币即时跌档，
	// 不等下次拾币）。触发点归组件、知识归 GA：这里只派发，不感知任何具体天赋。
	// 撒币（金钱盾 ScatterGoldPickups）先走本函数扣款，跌档刷新同点收口。
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	// WorldContext 是 const UObject*，Cast 得到 const 指针；派发只调用组件的非 const 方法，
	// 不改角色自身状态，const_cast 安全（TrySpendGold 本就只被角色侧防御技能调用）
	ABasePXCharacter* Character = Cast<ABasePXCharacter>(const_cast<UObject*>(WorldContext));
	if (!Character && World && World->GetFirstPlayerController())
	{
		Character = Cast<ABasePXCharacter>(World->GetFirstPlayerController()->GetPawn());
	}
	if (Character && Character->AbilityComponent)
	{
		Character->AbilityComponent->DispatchCarriedGoldChanged();
	}
	return true;
}

EPXBuyResult UGoldEconomyFuncLib::TryBuyExtraLife(const UObject* WorldContext, int Price)
{
	UPXMainSaveGame* MainSave = UPXSaveGameSubSystemFuncLib::GetMainData(WorldContext);
	if (!MainSave)
	{
		return EPXBuyResult::InvalidSave;
	}

	// 命满先判：放在扣款之前，否则「钱够但命满」会被白扣一笔
	if (MainSave->RemLife >= MainSave->MaxLife)
	{
		UE_LOG(LogTemp, Log, TEXT("[GoldEconomy] 买命失败: 命已满 (%d/%d)"), MainSave->RemLife, MainSave->MaxLife);
		return EPXBuyResult::LivesFull;
	}

	// 事务扣款：不足时 TrySpendGold 内部整笔回滚，命不变
	if (!TrySpendGold(WorldContext, Price))
	{
		UE_LOG(LogTemp, Log, TEXT("[GoldEconomy] 买命失败: 金币不足 (价=%d 余额=%d)"),
			Price, GetCarriedGold(WorldContext));
		return EPXBuyResult::NotEnoughGold;
	}

	MainSave->RemLife++;
	UPXSaveGameSubSystemFuncLib::SaveMainData(WorldContext);

	// WorldContext 可能是对话装饰器等 UObject 而非角色：HUD 刷新按玩家 Pawn 兜底
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	ABasePXCharacter* Character = Cast<ABasePXCharacter>(const_cast<UObject*>(WorldContext));
	if (!Character && World && World->GetFirstPlayerController())
	{
		Character = Cast<ABasePXCharacter>(World->GetFirstPlayerController()->GetPawn());
	}
	if (Character)
	{
		Character->RefreshLifeHUD();
		Character->RefreshWalletHUD();
	}

	UE_LOG(LogTemp, Log, TEXT("[GoldEconomy] 买命成功: -%d 金, 命=%d/%d, 剩余=%d"),
		Price, MainSave->RemLife, MainSave->MaxLife, GetCarriedGold(WorldContext));
	return EPXBuyResult::Success;
}

namespace
{
	// 商品表加载：走 UDataTableSubsystem 统一入口（候选路径 /Game/Assets/Config[/Levels]/TradeGoods）。
	// 表未建/行缺失时统一返回 nullptr，由调用方转成 InvalidGood，不静默。
	const FTradeGood* FindTradeGood(const UObject* WorldContext, FName GoodID)
	{
		if (GoodID.IsNone())
		{
			return nullptr;
		}
		UDataTableSubsystem* DTS = UDataTableSubsystem::GetInstance(WorldContext);
		UDataTable* Table = DTS ? DTS->GetDataTable(TEXT("TradeGoods")) : nullptr;
		return Table ? Table->FindRow<FTradeGood>(GoodID, TEXT("FindTradeGood")) : nullptr;
	}

	// 已拥有检查：非重复购买商品，用 MainSave->PurchasedTradeGoods 去重；
	// 补命为可重复商品，不进入此分支，也不写这个数组。
	bool IsGoodAlreadyOwned(const UObject* WorldContext, FName GoodID)
	{
		const UPXMainSaveGame* MainSave = UPXSaveGameSubSystemFuncLib::GetMainData(WorldContext);
		return MainSave && MainSave->PurchasedTradeGoods.Contains(GoodID);
	}

	void MarkGoodOwned(const UObject* WorldContext, FName GoodID)
	{
		UPXMainSaveGame* MainSave = UPXSaveGameSubSystemFuncLib::GetMainData(WorldContext);
		if (MainSave)
		{
			MainSave->PurchasedTradeGoods.AddUnique(GoodID);
		}
	}

	// 效果分发（占位）：按 EffectID switch 到具体效果实现。
	// 新增商品：①在 DT_TradeGoods 加行填 EffectID；②在此加一个 case 调对应实现。
	// 约定：Can 阶段只判定不修改，Apply 阶段只改状态不再判钱（扣款已由调用方事务完成）。
	EPXBuyResult CanApplyEffect(const UObject* WorldContext, FName EffectID)
	{
		if (EffectID == FName(TEXT("ExtraLife")))
		{
			const UPXMainSaveGame* MainSave = UPXSaveGameSubSystemFuncLib::GetMainData(WorldContext);
			if (!MainSave)
			{
				return EPXBuyResult::InvalidSave;
			}
			return MainSave->RemLife >= MainSave->MaxLife ? EPXBuyResult::LivesFull : EPXBuyResult::Success;
		}
		// 占位商品未实装效果：直接拒绝，杜绝"扣了钱没效果"。实装后在下面 ApplyEffect 加 case 时同步放开这里。
		return EPXBuyResult::EffectNotImpl;
	}

	EPXBuyResult ApplyEffect(const UObject* WorldContext, FName EffectID, int32 Price)
	{
		if (EffectID == FName(TEXT("ExtraLife")))
		{
			return UGoldEconomyFuncLib::TryBuyExtraLife(WorldContext, Price);
		}
		// TODO: 其它商品效果的实际生效占位（扣款按统一流程由 TryBuyGood 完成，这里只加状态）
		// 新增效果时：在此加 case 并在 CanApplyEffect 里同步放开可购买判定。
		return EPXBuyResult::EffectNotImpl;
	}
}

FText UGoldEconomyFuncLib::GetTradeGoodDisplayName(const UObject* WorldContext, FName GoodID)
{
	const FTradeGood* Good = FindTradeGood(WorldContext, GoodID);
	return Good ? Good->DisplayName : FText::GetEmpty();
}

bool UGoldEconomyFuncLib::CanBuyGood(const UObject* WorldContext, FName GoodID)
{
	const FTradeGood* Good = FindTradeGood(WorldContext, GoodID);
	if (!Good || !Good->bRepeatable && IsGoodAlreadyOwned(WorldContext, GoodID))
	{
		return false;
	}
	if (CanApplyEffect(WorldContext, Good->EffectID) != EPXBuyResult::Success)
	{
		return false;
	}
	return GetCarriedGold(WorldContext) >= Good->Price;
}

EPXBuyResult UGoldEconomyFuncLib::TryBuyGood(const UObject* WorldContext, FName GoodID)
{
	const FTradeGood* Good = FindTradeGood(WorldContext, GoodID);
	if (!Good)
	{
		UE_LOG(LogTemp, Warning, TEXT("[GoldEconomy] TryBuyGood: 商品ID无效或表未建 (%s)"), *GoodID.ToString());
		return EPXBuyResult::InvalidGood;
	}

	// 一次性商品：已拥有直接拒绝（不扣款）
	if (!Good->bRepeatable && IsGoodAlreadyOwned(WorldContext, GoodID))
	{
		return EPXBuyResult::AlreadyOwned;
	}

	// 效果前置判定（命满等）：放在扣款之前，避免白扣
	const EPXBuyResult PreCheck = CanApplyEffect(WorldContext, Good->EffectID);
	if (PreCheck != EPXBuyResult::Success)
	{
		return PreCheck;
	}

	// 余额检查：与 TrySpendGold 同口径，先判后扣，失败时一分不动
	if (GetCarriedGold(WorldContext) < Good->Price)
	{
		UE_LOG(LogTemp, Log, TEXT("[GoldEconomy] TryBuyGood: 金币不足 (%s 价=%d 余额=%d)"),
			*GoodID.ToString(), Good->Price, GetCarriedGold(WorldContext));
		return EPXBuyResult::NotEnoughGold;
	}

	// 效果生效：补命复用既有 TryBuyExtraLife（内部扣款+存盘+刷HUD）；
	// 其它效果占位函数只改状态，统一由这里按 EffectID 分发，装饰器不感知商品细节。
	const EPXBuyResult Result = ApplyEffect(WorldContext, Good->EffectID, Good->Price);
	if (Result != EPXBuyResult::Success)
	{
		return Result;
	}

	// 非补命效果走通用扣款（补命已在 TryBuyExtraLife 内扣过，避免重复扣款）
	if (Good->EffectID != FName(TEXT("ExtraLife")))
	{
		if (!TrySpendGold(WorldContext, Good->Price))
		{
			return EPXBuyResult::NotEnoughGold;
		}
		if (!Good->bRepeatable)
		{
			MarkGoodOwned(WorldContext, GoodID);
		}
		UPXSaveGameSubSystemFuncLib::SaveMainData(WorldContext);
	}

	UE_LOG(LogTemp, Log, TEXT("[GoldEconomy] TryBuyGood 成功: %s (-%d 金, 余额=%d)"),
		*GoodID.ToString(), Good->Price, GetCarriedGold(WorldContext));
	return EPXBuyResult::Success;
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

	// 带入金币的剑/风阶梯加成由 ABasePXCharacter::ReadyToStart 调 GoldCarryStair::RefreshStairBuff 兜底
	// （此处角色可能尚未生成；GA 触发时机=拾取金币，开局无人拾币）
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
