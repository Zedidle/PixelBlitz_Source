// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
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
	InvalidSave		UMETA(DisplayName = "存档无效"),
	InvalidGood		UMETA(DisplayName = "商品ID无效"),
	AlreadyOwned	UMETA(DisplayName = "已拥有"),
	EffectNotImpl	UMETA(DisplayName = "效果未实装")
};

// 商品效果类型（局内 Trade 专用）：每个值对应代码侧一个效果实现分支。
// 新增效果 = 加枚举项 + 在 CanApplyEffect/ApplyEffect 各加一个 case + 重编译。
// 用枚举而非 FName：拼错在编译期/导入期暴露，且 DataTable 里是下拉选择。
UENUM(BlueprintType)
enum class EPXTradeEffect : uint8
{
	None			UMETA(DisplayName = "无（占位，忽略）"),
	ExtraLife		UMETA(DisplayName = "补命（Value=命数）"),
	WindPotion		UMETA(DisplayName = "风行药剂（Percent=移速加成，Value=移速固定值）"),
	PowerPotion		UMETA(DisplayName = "力量药剂（Percent=攻击加成，Value=攻击固定值）"),
	// TODO: 新效果在此追加（同步 CanApplyEffect / ApplyEffect）
};

// 效果参数（统一结构，效果类型自行解释用到的字段；表/CSV 可直接配）。
// 不设"份数/层数"字段：一次购买只触发一份效果，多份由效果自身参数表达（商品一律不可重复购买）。
// 双数值通道对齐 FAttributeEffect（EffectedPercent + EffectedValue）：百分比走 Percent，固定值走 Value。
USTRUCT(BlueprintType)
struct FTradeEffectParam
{
	GENERATED_BODY()

	// 百分比通道（0.1 = +10%）：补命不用；风行/力量药剂 = 属性加成百分比
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TradeEffect")
	float Percent = 0.f;

	// 固定值通道：补命语义 = 命数（Value=1 即补一条命）；风行/力量药剂 = 属性固定加成
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TradeEffect")
	float Value = 0.f;

	// 持续秒数：补命是即时效果不用；药剂按「本一次性永久」口径忽略此字段（填 0 即可）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TradeEffect")
	float Duration = 0.f;
};

// 单个效果 = 类型 + 参数
USTRUCT(BlueprintType)
struct FTradeEffect
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TradeEffect")
	EPXTradeEffect Effect = EPXTradeEffect::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TradeEffect")
	FTradeEffectParam Param;
};

// 通用商品表行（DT_TradeGoods）：一个 GoodID 对应一条购买规则 + 一组效果。
// 所有商品一律一次性：购买后写 MainSave->PurchasedTradeGoods，再买走 AlreadyOwned；不设"可重复"开关。
// 只描述"是什么/卖多少钱/触发哪些效果"，不含效果实现——实现在代码侧按 Effect 枚举占位。
USTRUCT(BlueprintType)
struct FTradeGood : public FTableRowBase
{
	GENERATED_BODY()

	// 商品显示名（台词/UI 用）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TradeGood")
	FText DisplayName;

	// 价格（随身钱包扣款）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TradeGood")
	int32 Price = 0;

	// 效果列表：一个商品可挂多个效果（补命 Value=命数；风行=Percent/Value 移速；力量=Percent/Value 攻击）。
	// CanBuy 按 AND 合并（全部效果前置满足才可买）；Apply 整单原子（任一失败则回滚）。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TradeGood")
	TArray<FTradeEffect> Effects;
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

	// 通用购买入口（配 MDD_TradeGood 的 GoodID 实例变量用）：按 GoodID 查 DT_TradeGoods →
	// 读 Price/Effects[] → 走统一购买规则 → 逐个 Effect 分发到具体效果占位函数。
	// CanBuy 按 AND 合并、Apply 整单原子；商品只增表行，不动装饰器/对话图。
	// 返回 Success 表示扣款与全部效果均完成；调用方（对话装饰器）按返回值挑台词。
	UFUNCTION(BlueprintCallable, Category = "GoldEconomy", meta = (WorldContext = "WorldContext"))
	static EPXBuyResult TryBuyGood(const UObject* WorldContext, FName GoodID);

	// 商品是否仍可购买（供 UI 置灰/提示用，不扣款不改状态）：
	// 查表 → 已拥有检查（所有商品一次性）→ 委托各效果的 CanBuy 判定（如补命看 RemLife < MaxLife）→ 钱包余额检查。
	// 对话装饰器只用它之外的 IsTradeGoodPurchased 隐藏已买选项；满命/钱不够仍可进节点看提示。
	UFUNCTION(BlueprintPure, Category = "GoldEconomy", meta = (WorldContext = "WorldContext"))
	static bool CanBuyGood(const UObject* WorldContext, FName GoodID);

	// 本局是否已买过该商品（一次性去重）：供对话选项直接隐藏已购商品，不给任何提示。
	UFUNCTION(BlueprintPure, Category = "GoldEconomy", meta = (WorldContext = "WorldContext"))
	static bool IsTradeGoodPurchased(const UObject* WorldContext, FName GoodID);

	// 供 UI/台词读取商品展示名（查不到返回 NAME_None 对应空 FText）
	UFUNCTION(BlueprintPure, Category = "GoldEconomy", meta = (WorldContext = "WorldContext"))
	static FText GetTradeGoodDisplayName(const UObject* WorldContext, FName GoodID);

	// 供对话选项标题拼接价格用：查不到商品/表未建返回 -1（价格本身允许 0）
	UFUNCTION(BlueprintPure, Category = "GoldEconomy", meta = (WorldContext = "WorldContext"))
	static int GetTradeGoodPrice(const UObject* WorldContext, FName GoodID);

	// 金钱盾散落：在 CenterLocation 周围随机散落金币拾取物（B_PickUpItem_Gold，须 reparent 到 C++
	// APickupGoldCoin：拾取入账 JustPickedGolds += DeterminedGoldNum 归 C++，面额/显示/入账三者一致），
	// 带弹跳物理（SetVelocityOnSpawn），1 秒后开碰撞防秒拾回。
	// 生成逻辑（逐枚掷骰+余量截断）：掷骰范围 = 金币类默认 RandomGoldNumRange（BP 可配，默认 1~10），
	// 每枚面额 = min(掷骰值, 剩余额)，余量归零为止（例：3 金 → 大概率一枚 3，也可能 1+2/2+1/1+1+1），
	// 散落总额严格等于 TotalGold（=被代扣额，拾回一致），返回实际撒到地上的数额。
	UFUNCTION(BlueprintCallable, Category = "GoldEconomy", meta = (WorldContext = "WorldContext"))
	static int ScatterGoldPickups(const UObject* WorldContext, int TotalGold, FVector CenterLocation);
};
