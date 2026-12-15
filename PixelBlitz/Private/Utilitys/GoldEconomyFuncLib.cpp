// Fill out your copyright notice in the Description page of Project Settings.


#include "Utilitys/GoldEconomyFuncLib.h"

#include "Character/BasePXCharacter.h"
#include "Character/Components/AbilityComponent.h"
#include "Character/Components/BuffComponent.h"
#include "Core/PXSaveGameSubSystemFuncLib.h"
#include "Engine/GameEngine.h"
#include "Engine/World.h"
#include "GameplayTagContainer.h"
#include "GameplayTagsManager.h"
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

	// 已拥有检查：所有商品一律一次性，用 MainSave->PurchasedTradeGoods 去重；
	// 数组随局内 MainSave 重置，下一局可重新购买。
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

	// WorldContext 可能是对话装饰器等 UObject：先直转角色，失败再按玩家 Pawn 兜底。
	ABasePXCharacter* ResolvePlayerCharacter(const UObject* WorldContext)
	{
		ABasePXCharacter* Character = Cast<ABasePXCharacter>(const_cast<UObject*>(WorldContext));
		if (Character)
		{
			return Character;
		}
		const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
		return (World && World->GetFirstPlayerController())
			? Cast<ABasePXCharacter>(World->GetFirstPlayerController()->GetPawn())
			: nullptr;
	}

	// 购买后刷新 HUD：走统一的角色解析，避免各处复制 const_cast 兜底。
	void RefreshTradeHUD(const UObject* WorldContext)
	{
		if (ABasePXCharacter* Character = ResolvePlayerCharacter(WorldContext))
		{
			Character->RefreshLifeHUD();
			Character->RefreshWalletHUD();
		}
	}

	// 药剂效果 → 目标属性 + buff 标识 Tag（不注册 GameplayTag，仅作 BuffComponent 内部聚合 key，不显示图标）。
	// 风行=移速、力量=攻击力；两条都是项目现成属性通道，Percent 走百分比、Value 走固定值。
	bool ResolvePotionBuff(const FTradeEffect& TradeEffect, EPXAttribute& OutAttribute, FGameplayTag& OutTag)
	{
		switch (TradeEffect.Effect)
		{
		case EPXTradeEffect::WindPotion:
			OutAttribute = EPXAttribute::CurSpeed;
			OutTag = UGameplayTagsManager::Get().RequestGameplayTag(FName("Buff.Trade.WindPotion"), false);
			return true;
		case EPXTradeEffect::PowerPotion:
			OutAttribute = EPXAttribute::CurAttackValue;
			OutTag = UGameplayTagsManager::Get().RequestGameplayTag(FName("Buff.Trade.PowerPotion"), false);
			return true;
		default:
			return false;
		}
	}

	// 效果前置判定（AND 合并中的一项）：只判定不修改。
	// None 忽略（占位）；未实装返回 EffectNotImpl，整单拒绝，杜绝"扣了钱没效果"。
	EPXBuyResult CanApplyEffect(const UObject* WorldContext, const FTradeEffect& TradeEffect)
	{
		switch (TradeEffect.Effect)
		{
		case EPXTradeEffect::None:
			return EPXBuyResult::Success; // 占位项忽略
		case EPXTradeEffect::ExtraLife:
		{
			const UPXMainSaveGame* MainSave = UPXSaveGameSubSystemFuncLib::GetMainData(WorldContext);
			if (!MainSave)
			{
				return EPXBuyResult::InvalidSave;
			}
			return MainSave->RemLife >= MainSave->MaxLife ? EPXBuyResult::LivesFull : EPXBuyResult::Success;
		}
		case EPXTradeEffect::WindPotion:
		case EPXTradeEffect::PowerPotion:
		{
			// 纯数值增益、无"满值"前置；但要能拿到玩家 BuffComponent，否则扣钱也没效果。
			// 至少要有一个非零加成字段，避免配表全 0 时白扣钱。
			if (FMath::IsNearlyZero(TradeEffect.Param.Percent) && FMath::IsNearlyZero(TradeEffect.Param.Value))
			{
				return EPXBuyResult::EffectNotImpl;
			}
			ABasePXCharacter* Character = ResolvePlayerCharacter(WorldContext);
			return (Character && Character->GetComponentByClass<UBuffComponent>())
				? EPXBuyResult::Success
				: EPXBuyResult::EffectNotImpl;
		}
		// TODO: 新效果在此加 case（前置判定）
		default:
			return EPXBuyResult::EffectNotImpl;
		}
	}

	// 效果实际生效：只改状态不扣钱（扣款由 TryBuyGood 在全部前置通过后统一事务完成）。
	// 每个效果自行解释 FTradeEffectParam 的各字段。
	EPXBuyResult ApplyEffect(const UObject* WorldContext, const FTradeEffect& TradeEffect)
	{
		switch (TradeEffect.Effect)
		{
		case EPXTradeEffect::None:
			return EPXBuyResult::Success;
		case EPXTradeEffect::ExtraLife:
		{
			UPXMainSaveGame* MainSave = UPXSaveGameSubSystemFuncLib::GetMainData(WorldContext);
			if (!MainSave)
			{
				return EPXBuyResult::InvalidSave;
			}
			// Value = 补命数，<=0 时保底 1；clamp 到 MaxLife 防溢出
			const int32 AddLives = FMath::Max(1, FMath::RoundToInt(TradeEffect.Param.Value));
			MainSave->RemLife = FMath::Min(MainSave->MaxLife, MainSave->RemLife + AddLives);
			return EPXBuyResult::Success;
		}
		case EPXTradeEffect::WindPotion:
		case EPXTradeEffect::PowerPotion:
		{
			EPXAttribute Attribute = EPXAttribute::CurSpeed;
			FGameplayTag BuffTag;
			if (!ResolvePotionBuff(TradeEffect, Attribute, BuffTag))
			{
				return EPXBuyResult::EffectNotImpl;
			}
			ABasePXCharacter* Character = ResolvePlayerCharacter(WorldContext);
			UBuffComponent* BuffComp = Character ? Character->GetComponentByClass<UBuffComponent>() : nullptr;
			if (!BuffComp)
			{
				return EPXBuyResult::EffectNotImpl;
			}
			// bSetDirectly=false → 叠加到已有加成；9999.f = 项目约定的"永久"（一次性购买、本局有效）。
			// 不调 AddBuffByTag：用户口径是不显示图标、不碰 BuffOnWidget/GameplayTag 注册表。
			BuffComp->AddAttributeEffect(BuffTag, Attribute, false,
				TradeEffect.Param.Percent, TradeEffect.Param.Value, 9999.f);
			UE_LOG(LogTemp, Log, TEXT("[GoldEconomy] 药剂生效: 效果=%d 属性=%d 百分比=%.3f 固定=%.1f"),
				(int32)TradeEffect.Effect, (int32)Attribute,
				TradeEffect.Param.Percent, TradeEffect.Param.Value);
			return EPXBuyResult::Success;
		}
		// TODO: 新效果在此加 case，并在 CanApplyEffect 同步加前置判定
		default:
			return EPXBuyResult::EffectNotImpl;
		}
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
	if (!Good || IsGoodAlreadyOwned(WorldContext, GoodID))
	{
		return false;
	}
	// AND 合并：所有效果前置都通过才可买（空数组视为可买，由配表约束别留空）
	for (const FTradeEffect& Effect : Good->Effects)
	{
		if (CanApplyEffect(WorldContext, Effect) != EPXBuyResult::Success)
		{
			return false;
		}
	}
	return GetCarriedGold(WorldContext) >= Good->Price;
}

bool UGoldEconomyFuncLib::IsTradeGoodPurchased(const UObject* WorldContext, FName GoodID)
{
	return IsGoodAlreadyOwned(WorldContext, GoodID);
}

int UGoldEconomyFuncLib::GetTradeGoodPrice(const UObject* WorldContext, FName GoodID)
{
	const FTradeGood* Good = FindTradeGood(WorldContext, GoodID);
	return Good ? Good->Price : -1;
}

EPXBuyResult UGoldEconomyFuncLib::TryBuyGood(const UObject* WorldContext, FName GoodID)
{
	const FTradeGood* Good = FindTradeGood(WorldContext, GoodID);
	if (!Good)
	{
		UE_LOG(LogTemp, Warning, TEXT("[GoldEconomy] TryBuyGood: 商品ID无效或表未建 (%s)"), *GoodID.ToString());
		return EPXBuyResult::InvalidGood;
	}

	// 所有商品一律一次性：已拥有直接拒绝（不扣款）
	if (IsGoodAlreadyOwned(WorldContext, GoodID))
	{
		return EPXBuyResult::AlreadyOwned;
	}

	// 阶段一：遍历所有效果做前置判定（AND）。任一失败即整单拒绝，一分不扣。
	for (const FTradeEffect& Effect : Good->Effects)
	{
		const EPXBuyResult PreCheck = CanApplyEffect(WorldContext, Effect);
		if (PreCheck != EPXBuyResult::Success)
		{
			UE_LOG(LogTemp, Log, TEXT("[GoldEconomy] TryBuyGood: 前置不满足 (%s 效果=%d 结果=%d)"),
				*GoodID.ToString(), (int32)Effect.Effect, (int32)PreCheck);
			return PreCheck;
		}
	}

	// 阶段二：余额检查（与 TrySpendGold 同口径，先判后扣，失败时一分不动）
	if (GetCarriedGold(WorldContext) < Good->Price)
	{
		UE_LOG(LogTemp, Log, TEXT("[GoldEconomy] TryBuyGood: 金币不足 (%s 价=%d 余额=%d)"),
			*GoodID.ToString(), Good->Price, GetCarriedGold(WorldContext));
		return EPXBuyResult::NotEnoughGold;
	}

	// 阶段三：统一扣款一次（所有效果共用这一笔，杜绝多效果重复扣款）
	if (!TrySpendGold(WorldContext, Good->Price))
	{
		return EPXBuyResult::NotEnoughGold;
	}

	// 阶段四：逐个应用效果（只改状态，不扣钱）。前置已全通过，这里理论上不会失败；
	// 万一失败（如效果实现变更导致），记错误日志但不回滚已扣款——避免状态错乱扩大。
	for (const FTradeEffect& Effect : Good->Effects)
	{
		const EPXBuyResult Result = ApplyEffect(WorldContext, Effect);
		if (Result != EPXBuyResult::Success)
		{
			UE_LOG(LogTemp, Error, TEXT("[GoldEconomy] TryBuyGood: 效果应用失败但已扣款 (%s 效果=%d 结果=%d)，请检查配置"),
				*GoodID.ToString(), (int32)Effect.Effect, (int32)Result);
		}
	}

	MarkGoodOwned(WorldContext, GoodID);
	UPXSaveGameSubSystemFuncLib::SaveMainData(WorldContext);

	// 统一在整单成功后刷一次 HUD（钱包 + 命）：所有效果共用此出口，避免补命在 ApplyEffect 内单独刷、
	// 药剂漏刷的问题。RefreshWalletHUD → RefreshGoldNum/OnPickGold 更新 C++ 侧 RoundGoldNum。
	RefreshTradeHUD(WorldContext);

	UE_LOG(LogTemp, Log, TEXT("[GoldEconomy] TryBuyGood 成功: %s (-%d 金, %d 个效果, 余额=%d)"),
		*GoodID.ToString(), Good->Price, Good->Effects.Num(), GetCarriedGold(WorldContext));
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
	// 防御：生成持续失败或余量异常时必须退出，避免 Remaining 不减导致死循环卡死游戏线程
	const int32 MaxIterations = FMath::Max(TotalGold, 0) + 32;
	int32 IterationCount = 0;
	while (Remaining > 0 && IterationCount < MaxIterations)
	{
		++IterationCount;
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

	if (Remaining > 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("[GoldEconomy] 金钱盾散落提前终止（生成失败/迭代上限）: 总额=%d 未撒=%d 枚数=%d"), TotalGold, Remaining, NumCoins);
	}
	UE_LOG(LogTemp, Log, TEXT("[GoldEconomy] 金钱盾散落: 总额=%d 实撒=%d 枚数=%d"), TotalGold, SpawnedGold, NumCoins);
	return SpawnedGold;
}
