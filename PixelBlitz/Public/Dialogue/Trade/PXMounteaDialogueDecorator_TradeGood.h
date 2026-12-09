// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Decorators/MounteaDialogueDecoratorBase.h"
#include "Utilitys/GoldEconomyFuncLib.h"
#include "PXMounteaDialogueDecorator_TradeGood.generated.h"

class UMounteaDialogueContext;
class UMounteaDialogueGraphNode;
class UMounteaDialogueGraphNode_DialogueNodeBase;
class UDataTable;

/**
 * 对话装饰器：按 GoodID 走局内钱包购买商品（价格与效果配在 DT_TradeGoods）。
 *
 * - Instanced + EditInlineNew：每个对话节点持有独立实例，GoodID 按节点填；
 *   同一节点可挂多个本装饰器卖不同商品（IsDecoratorStackable = true）。
 * - EvaluateDecorator 隐藏本局已买过的选项；运行时给节点挂一份临时单行表，
 *   让选项标题显示 "[Price] 原标题"（价格只填 TradeGoods，DT_NPCTrade 资产不动）；满命/钱不够仍可进节点看提示。
 * - ExecuteDecorator  = TryBuyGood：成功照常走后续；失败时把当前行换成本类内硬编码提示
 *   （命满 / 钱不够 / 其它失败），时长用 Calculate 按字数算，播完回到购买列表（上一节点）。
 * - 购买规则只有 UGoldEconomyFuncLib 一份，本类只做「对话时机 → 购买调用 + 失败台词替换」接线；
 *   将来的摊位 UI 走同一个 TryBuyGood，不复制规则。
 */
UCLASS(BlueprintType, Blueprintable, EditInlineNew, ClassGroup = ("PixelBlitz|Dialogue"), AutoExpandCategories = ("Mountea", "Dialogue", "Trade"), DisplayName = "Trade Good")
class PIXELBLITZ_API UPXMounteaDialogueDecorator_TradeGood : public UMounteaDialogueDecoratorBase
{
	GENERATED_BODY()

public:
	virtual bool ValidateDecorator_Implementation(UPARAM(ref) TArray<FText>& ValidationMessages) override;
	virtual bool EvaluateDecorator_Implementation() override;
	virtual void ExecuteDecorator_Implementation() override;
	virtual void CleanupDecorator_Implementation() override;
	virtual bool IsDecoratorStackable_Implementation() const override { return true; }

protected:
	// 失败台词播完后回到这个节点（进入购买节点时的上一节点 = 购买列表）
	UPROPERTY()
	TObjectPtr<UMounteaDialogueGraphNode> ReturnTargetNode;

	UFUNCTION()
	void OnFailureRowFinished(UMounteaDialogueContext* Context);

	// 运行时给节点挂一份临时单行表，让 UI 读到 "[Price] 原标题"；DT_NPCTrade 资产不改
	void ApplyPriceToOptionTitle();

	UPROPERTY()
	TObjectPtr<UMounteaDialogueGraphNode_DialogueNodeBase> PricedNode;
	UPROPERTY()
	TObjectPtr<UDataTable> OriginalDataTable;
	UPROPERTY()
	TObjectPtr<UDataTable> PricedDataTable;


	// 商品行名（DT_TradeGoods 的行名），决定卖什么、卖多少钱、触发哪些效果
	UPROPERTY(SaveGame, Category = "Trade", EditAnywhere, BlueprintReadOnly, meta = (NoResetToDefault))
	FName GoodID;

	// 最近一次购买结果（只读输出；失败时已替换当前行文本 + 写 Warning 日志）
	UPROPERTY(BlueprintReadOnly, Transient, Category = "Trade")
	EPXBuyResult LastBuyResult = EPXBuyResult::InvalidGood;
};
