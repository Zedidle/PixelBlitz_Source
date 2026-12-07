// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GoldEconomyFuncLib.generated.h"

/**
 * 金币经济核心动作（局外存钱罐 + 随身钱包模型，2026-12 定稿）：
 * - 存钱罐   = BasicBuildSave->RemainGoldNum（局外总积蓄，师傅消费从此扣）
 * - 随身钱包 = MainSave->RoundGoldNum（带入 + 已并账拾取） + MainSave->JustPickedGolds（局内实时拾取）
 * - 带入上限 = BasicBuildSave->DefaultCarryGoldCap（默认 50；只约束带入，局内拾取无上限）
 * - 入罐只发生在局结束：通关（DealUI 关卡队列空）/ 5 命耗尽死亡（OnPlayerDead End=true）
 *   → SettleRunGoldToBank；死亡且未解锁逃税时钱包 ×50% 入罐，否则 100%
 * 天赋依赖：逃税 = Ability.TaxEvade、金币替身 = Ability.GoldSubstitute、金钱盾 = Ability.GoldShield、
 * 金币为剑/风 = Ability.GoldSword/GoldWind（携带量阶梯加成，走 GA 体系：
 * UGA_GoldSword/UGA_GoldWind，Timing=PickGold 拾取金币时触发 + 开局带入兜底，数值放 Talent 行 ExtendData）
 * 生效口径统一 = BasicBuildSave->ChosenTalents（本局选中，与 AbilityComponent::InitTalents 同源），
 * 天赋界面选中后即生效；Tag 未注册/未实装时静默判 false。
 * 注意：Talent 表 Timing 列（如金币替身填「死亡时」）仅作配表语义标注，判定代码不读 FTalent。
 */

UENUM(BlueprintType)
enum class EPXBuyResult : uint8
{
	Success			UMETA(DisplayName = "购买成功"),
	LivesFull		UMETA(DisplayName = "命已满"),
	NotEnoughGold	UMETA(DisplayName = "金币不足"),
	InvalidSave		UMETA(DisplayName = "存档无效")
};

UCLASS(Abstract)
class PIXELBLITZ_API UGoldEconomyFuncLib : public UObject
{
	GENERATED_BODY()

public:
	// 存钱罐余额（局外总积蓄）
	UFUNCTION(BlueprintPure, Category = "GoldEconomy", meta = (WorldContext = "WorldContext"))
	static int GetBankGold(const UObject* WorldContext);

	// 开局携带上限（只约束带入，局内拾取不受限）
	UFUNCTION(BlueprintPure, Category = "GoldEconomy", meta = (WorldContext = "WorldContext"))
	static int GetCarryGoldCap(const UObject* WorldContext);

	// 是否解锁逃税天赋（Ability.TaxEvade）：死亡结算 100% 带出
	UFUNCTION(BlueprintPure, Category = "GoldEconomy", meta = (WorldContext = "WorldContext"))
	static bool HasTaxEvadeTalent(const UObject* WorldContext);

	// 是否解锁金币替身天赋（Ability.GoldSubstitute）：致命伤时消耗金币抵缺口保 1 HP
	UFUNCTION(BlueprintPure, Category = "GoldEconomy", meta = (WorldContext = "WorldContext"))
	static bool HasGoldSubstituteTalent(const UObject* WorldContext);

	// 是否解锁金钱盾天赋（Ability.GoldShield）：受伤时伤害的 10% 由金币代扣，对应金币散落地面可拾回
	UFUNCTION(BlueprintPure, Category = "GoldEconomy", meta = (WorldContext = "WorldContext"))
	static bool HasGoldShieldTalent(const UObject* WorldContext);

	// 事务性扣款：从随身钱包（先 JustPickedGolds 后 RoundGoldNum）扣除 Amount。
	// 余额不足时不扣任何一分（整笔回滚）返回 false，由调用方决定走死亡等兜底。
	UFUNCTION(BlueprintCallable, Category = "GoldEconomy", meta = (WorldContext = "WorldContext"))
	static bool TrySpendGold(const UObject* WorldContext, int Amount);

	// 新局开局：从存钱罐带入 min(罐余额, 上限) 到随身钱包（罐同步扣减——局内持有期间暴露于死亡税），
	// 并清零局内实时拾取；返回带入数额。仅正式局（StartNewGame 的 Race/Arena）调用，教程/主城不带。
	UFUNCTION(BlueprintCallable, Category = "GoldEconomy", meta = (WorldContext = "WorldContext"))
	static int CarryGoldFromBankAtRunStart(const UObject* WorldContext);

	// 小关结算：局内实时拾取并入随身钱包（不入罐；TotalPickupGolds 生命周期统计照旧在此累计，只数局内拾取）
	UFUNCTION(BlueprintCallable, Category = "GoldEconomy", meta = (WorldContext = "WorldContext"))
	static void MergePickedGoldToWallet(const UObject* WorldContext);

	// 局结束结算：钱包 ×(100% 或 50%) 入罐，钱包清零，返回入罐数额。
	// bDeath=true（5 命耗尽退出）且未解锁逃税时税率 50%（带入部分同样吃税，51*0.5=25.5 取 26）；
	// 通关或已解锁逃税 100%。钱包为 0 时调用无副作用（幂等，可安全重复调用）。
	UFUNCTION(BlueprintCallable, Category = "GoldEconomy", meta = (WorldContext = "WorldContext"))
	static int SettleRunGoldToBank(const UObject* WorldContext, bool bDeath);

	// 随身携带量 = MainSave->RoundGoldNum + JustPickedGolds（与 HUD RefreshGoldNum 同口径）
	UFUNCTION(BlueprintPure, Category = "GoldEconomy", meta = (WorldContext = "WorldContext"))
	static int GetCarriedGold(const UObject* WorldContext);

	// 商人购买：补一条命（生命药水等）。判定顺序 = 命满 → 事务扣款 → RemLife++ → 存盘 → 刷心/钱包 HUD。
	// 命满（RemLife >= MaxLife，默认 5）或钱包不足时全额回滚：命不变、一分未扣，由调用方按返回值挑台词。
	// 购买规则只在这里一份，对话选项购买与将来的摊位 UI 都调它，换表现层不动规则。
	UFUNCTION(BlueprintCallable, Category = "GoldEconomy", meta = (WorldContext = "WorldContext"))
	static EPXBuyResult TryBuyExtraLife(const UObject* WorldContext, int Price);

	// 金钱盾散落：在 CenterLocation 周围随机散落金币拾取物（B_PickUpItem_Gold，须 reparent 到 C++
	// APickupGoldCoin：拾取入账 JustPickedGolds += DeterminedGoldNum 归 C++，面额/显示/入账三者一致），
	// 带弹跳物理（SetVelocityOnSpawn），1 秒后开碰撞防秒拾回。
	// 生成逻辑（逐枚掷骰+余量截断）：掷骰范围 = 金币类默认 RandomGoldNumRange（BP 可配，默认 1~10），
	// 每枚面额 = min(掷骰值, 剩余额)，余量归零为止（例：3 金 → 大概率一枚 3，也可能 1+2/2+1/1+1+1），
	// 散落总额严格等于 TotalGold（=被代扣额，拾回一致），返回实际撒到地上的数额。
	UFUNCTION(BlueprintCallable, Category = "GoldEconomy", meta = (WorldContext = "WorldContext"))
	static int ScatterGoldPickups(const UObject* WorldContext, int TotalGold, FVector CenterLocation);
};
