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
 * 金币为剑 = Ability.GoldSword（携带量阶梯攻击加成，RefreshGoldSwordBuff 动态刷新）、
 * 金币为风 = Ability.GoldWind（携带量阶梯移速加成，RefreshGoldWindBuff 动态刷新）
 * 生效口径统一 = BasicBuildSave->ChosenTalents（本局选中，与 AbilityComponent::InitTalents 同源），
 * 天赋界面选中后即生效；Tag 未注册/未实装时静默判 false。
 * 注意：Talent 表 Timing 列（如金币替身填「死亡时」）仅作配表语义标注，判定代码不读 FTalent。
 */
// 金币为剑/风共用阶梯参数（2026-12-03 测试期：10 金币一档 +10%，30 币即封顶 30%；
// 正式版回 1%/档只改 PercentPerStep=0.01 与 MaxSteps=30，剑/风共用同参数）
namespace GoldCarryTuning
{
	constexpr int GoldPerStep = 10;         // 每档金币数
	constexpr float PercentPerStep = 0.10f; // 每档加成（测试期 10%，正式版改 0.01）
	constexpr int MaxSteps = 3;             // 封顶档数（测试期 3 档=30%；正式版改 30）
}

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

	// 金币为剑（Ability.GoldSword）：每携带 GoldPerStep 金币攻击力 +PercentPerStep（见 GoldCarryTuning，
	// 测试期 10 币+10%、30 币封顶 30%；正式版 1%/档）。在金币变动点调用（拾取/扣款/开局带入/角色就绪）；
	// 未选中天赋或携带量不足一档时清掉残留 Buff。
	UFUNCTION(BlueprintCallable, Category = "GoldEconomy", meta = (WorldContext = "WorldContext"))
	static void RefreshGoldSwordBuff(const UObject* WorldContext);

	// 金币为风（Ability.GoldWind）：每携带 GoldPerStep 金币移速 +PercentPerStep（与金币为剑共用参数，
	// 测试期 10 币+10%、30 币封顶 30%）。挂点与刷新逻辑同金币为剑，作用属性 = CurSpeed。
	UFUNCTION(BlueprintCallable, Category = "GoldEconomy", meta = (WorldContext = "WorldContext"))
	static void RefreshGoldWindBuff(const UObject* WorldContext);

	// 金钱盾散落：在 CenterLocation 周围随机散落金币拾取物（B_PickUpItem_Gold，须 reparent 到 C++
	// APickupGoldCoin：拾取入账 JustPickedGolds += DeterminedGoldNum 归 C++，面额/显示/入账三者一致），
	// 带弹跳物理（SetVelocityOnSpawn），1 秒后开碰撞防秒拾回。
	// 生成逻辑（逐枚掷骰+余量截断）：掷骰范围 = 金币类默认 RandomGoldNumRange（BP 可配，默认 1~10），
	// 每枚面额 = min(掷骰值, 剩余额)，余量归零为止（例：3 金 → 大概率一枚 3，也可能 1+2/2+1/1+1+1），
	// 散落总额严格等于 TotalGold（=被代扣额，拾回一致），返回实际撒到地上的数额。
	UFUNCTION(BlueprintCallable, Category = "GoldEconomy", meta = (WorldContext = "WorldContext"))
	static int ScatterGoldPickups(const UObject* WorldContext, int TotalGold, FVector CenterLocation);
};
