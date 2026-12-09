// Fill out your copyright notice in the Description page of Project Settings.

#include "Dialogue/Trade/PXMounteaDialogueDecorator_TradeGood.h"

#include "Data/MounteaDialogueContext.h"
#include "Data/MounteaDialogueGraphDataTypes.h"
#include "Helpers/MounteaDialogueSystemBFC.h"
#include "Interfaces/Core/MounteaDialogueManagerInterface.h"
#include "Nodes/MounteaDialogueGraphNode_DialogueNodeBase.h"
#include "Settings/MounteaDialogueSystemSettings.h"

#define LOCTEXT_NAMESPACE "UPXMounteaDialogueDecorator_TradeGood"

namespace
{
	// 选项标题 = "[Price] 原标题"；先剥掉可能已有的 "[N] " 前缀，避免叠价
	FText MakePricedTitle(const FText& SourceTitle, int32 Price)
	{
		FString BaseTitle = SourceTitle.ToString();
		int32 CloseBracket = INDEX_NONE;
		if (BaseTitle.StartsWith(TEXT("[")) && BaseTitle.FindChar(TEXT(']'), CloseBracket))
		{
			const FString NumberPart = BaseTitle.Mid(1, CloseBracket - 1);
			if (NumberPart.IsNumeric())
			{
				BaseTitle = BaseTitle.Mid(CloseBracket + 1).TrimStartAndEnd();
			}
		}
		return FText::FromString(BaseTitle.IsEmpty()
			? FString::Printf(TEXT("[%d]"), Price)
			: FString::Printf(TEXT("[%d] %s"), Price, *BaseTitle));
	}

	// 购买失败台词：硬编码在本类，不走数据表/对话分支。
	FText GetFailureText(EPXBuyResult Result)
	{
		switch (Result)
		{
		case EPXBuyResult::LivesFull:
			return LOCTEXT("TradeGood_Fail_LivesFull", "你命满格无需补充");
		case EPXBuyResult::NotEnoughGold:
			return LOCTEXT("TradeGood_Fail_NoGold", "钱不够");
		default:
			return LOCTEXT("TradeGood_Fail_Generic", "购买失败");
		}
	}
}

bool UPXMounteaDialogueDecorator_TradeGood::ValidateDecorator_Implementation(UPARAM(ref) TArray<FText>& ValidationMessages)
{
	bool bSatisfied = Super::ValidateDecorator_Implementation(ValidationMessages);

	if (GoodID.IsNone())
	{
		bSatisfied = false;

		const FText Message = FText::Format(
			LOCTEXT("TradeGood_NoGoodID", "装饰器 {0}：GoodID 为空，该节点卖不出任何商品。"),
			GetDecoratorName());
		ValidationMessages.Add(Message);
	}

	return bSatisfied;
}

bool UPXMounteaDialogueDecorator_TradeGood::EvaluateDecorator_Implementation()
{
	if (!Super::EvaluateDecorator_Implementation())
	{
		return false;
	}

	// 已买过的商品直接隐藏选项：不进入节点、不播任何提示。
	// 满命/钱不够不过滤，仍进节点由 ExecuteDecorator 替换当前行文本。
	if (UGoldEconomyFuncLib::IsTradeGoodPurchased(GetOwningWorld(), GoodID))
	{
		return false;
	}

	// UI 还没读选项标题：给节点临时挂带价格的单行表；DT_NPCTrade 资产不动
	ApplyPriceToOptionTitle();
	return true;
}

void UPXMounteaDialogueDecorator_TradeGood::ApplyPriceToOptionTitle()
{
	UMounteaDialogueGraphNode_DialogueNodeBase* DialogueNode = Cast<UMounteaDialogueGraphNode_DialogueNodeBase>(GetOwningNode());
	if (!DialogueNode)
	{
		return;
	}

	UDataTable* CurrentTable = DialogueNode->GetDataTable();
	if (!CurrentTable)
	{
		return;
	}

	const FName RowName = DialogueNode->GetRowName();
	if (RowName.IsNone())
	{
		return;
	}

	const int32 Price = UGoldEconomyFuncLib::GetTradeGoodPrice(GetOwningWorld(), GoodID);
	if (Price < 0)
	{
		return; // 表/GoodID 无效：不动标题，交给 Validate 报错
	}

	// 已挂过临时表：只更新临时表里的标题（价格可能在两次列选项之间改了）
	if (PricedDataTable && CurrentTable == PricedDataTable)
	{
		if (FDialogueRow* Row = PricedDataTable->FindRow<FDialogueRow>(RowName, TEXT("TradeGoodPriceTitle"), false))
		{
			Row->RowTitle = MakePricedTitle(Row->RowTitle, Price);
		}
		return;
	}

	const FDialogueRow* SourceRow = CurrentTable->FindRow<FDialogueRow>(RowName, TEXT("TradeGoodPriceTitle"), false);
	if (!SourceRow)
	{
		return;
	}

	// 运行时造一份单行临时表，只改标题；原表资产完全不碰
	FDialogueRow PricedRow = *SourceRow;
	PricedRow.RowTitle = MakePricedTitle(SourceRow->RowTitle, Price);

	UDataTable* NewTable = NewObject<UDataTable>(this, UDataTable::StaticClass(), TEXT("DT_TradeGoodOptionPriced"), RF_Transient);
	NewTable->RowStruct = CurrentTable->RowStruct;
	NewTable->AddRow(RowName, PricedRow);

	OriginalDataTable = CurrentTable;
	PricedDataTable = NewTable;
	PricedNode = DialogueNode;
	DialogueNode->SetDataTable(NewTable);
}

void UPXMounteaDialogueDecorator_TradeGood::ExecuteDecorator_Implementation()
{
	Super::ExecuteDecorator_Implementation();

	UWorld* World = GetOwningWorld();
	if (!World)
	{
		UE_LOG(LogTemp, Warning, TEXT("[TradeGood] 执行失败：OwningWorld 为空 (GoodID=%s)"), *GoodID.ToString());
		return;
	}

	LastBuyResult = UGoldEconomyFuncLib::TryBuyGood(World, GoodID);
	if (LastBuyResult == EPXBuyResult::Success)
	{
		return;
	}

	UE_LOG(LogTemp, Warning, TEXT("[TradeGood] 购买失败：GoodID=%s 结果=%d，改播失败台词"),
		*GoodID.ToString(), static_cast<int32>(LastBuyResult));

	// 与 Mountea 原生 OverrideDialogue 装饰器同一手法：改写 Context 当前行文本。
	// Manager 在 ProcessNode（装饰器执行）之后才 ProcessDialogueRow → ShowDialogueRow，
	// 所以 UI 会显示这里替换后的台词，之后照常走原节点分支。
	UMounteaDialogueContext* Context = GetContext();
	if (!Context || !UMounteaDialogueSystemBFC::IsContextValid(Context))
	{
		return;
	}

	FDialogueRow Row = Context->GetActiveDialogueRow();
	FDialogueRowData FailureData;
	if (Row.DialogueRowData.Num() > 0)
	{
		FailureData = Row.DialogueRowData.Array()[0]; // 保留原行的展示配置，再改文本
	}

	FailureData.RowText = GetFailureText(LastBuyResult);
	FailureData.RowSound = nullptr;
	// Calculate 按字数算时长（"你命满了" 四个字 < 2 秒），不要用固定 3 秒
	FailureData.RowDurationMode = ERowDurationMode::ERDM_AutoCalculate;
	FailureData.RowDuration = 0.f;
	FailureData.RowDurationOverride = 0.f;
	FailureData.RowExecutionBehaviour = ERowExecutionMode::EREM_Automatic;

	Row.DialogueRowData.Empty();
	Row.DialogueRowData.Add(FailureData);
	Context->UpdateActiveDialogueRow(Row);
	Context->UpdateActiveDialogueRowDataIndex(0);

	// 缓存「购买列表」节点：本行播完后 Manager 会把 ActiveNode 往后推，
	// 到那时只能靠这里缓存的指针跳回去（PreviousActiveNode 会被改写）。
	ReturnTargetNode = nullptr;
	if (UMounteaDialogueGraphNode* ActiveNode = Context->GetActiveNode())
	{
		ReturnTargetNode = UMounteaDialogueSystemBFC::FindNodeByGUID(ActiveNode->GetGraph(), Context->PreviousActiveNode);
	}
	if (!ReturnTargetNode)
	{
		UE_LOG(LogTemp, Warning, TEXT("[TradeGood] 找不到上一节点，失败台词播完后无法跳回购买列表"));
	}
	if (ReturnTargetNode && OwningManager)
	{
		OwningManager->GetDialogueRowFinishedEventHandle().AddUniqueDynamic(this, &UPXMounteaDialogueDecorator_TradeGood::OnFailureRowFinished);
	}

	// DialogueNodeBase 在装饰器执行前已用原行广播过 Context 更新，Widget 可能缓存了原台词时长；
	// 主动重发 ShowDialogueRow，让 UI 用替换后的行（Calculate 时长）重建。只调公开接口，不动插件源码。
	if (OwningManager)
	{
		FString ResultMessage;
		OwningManager->Execute_UpdateDialogueUI(OwningManager.GetObject(), ResultMessage, MounteaDialogueWidgetCommands::ShowDialogueRow);
	}
}

void UPXMounteaDialogueDecorator_TradeGood::OnFailureRowFinished(UMounteaDialogueContext* Context)
{
	// 只处理本次失败行，播完立刻解绑
	if (OwningManager)
	{
		OwningManager->GetDialogueRowFinishedEventHandle().RemoveDynamic(this, &UPXMounteaDialogueDecorator_TradeGood::OnFailureRowFinished);
	}

	if (!Context || !ReturnTargetNode)
	{
		return;
	}

	// 与 Mountea 自带 ReturnToNode 节点同样的跳转手法：回到进入购买节点前的列表节点。
	// 不要在这里调 NodeProcessed：Manager 广播完本事件后会自己走 NodeProcessed，
	// 那时 ActiveNode 已被我们改成购买列表，正好列出购买选项。
	Context->SetDialogueContext(Context->DialogueParticipant, ReturnTargetNode, UMounteaDialogueSystemBFC::GetAllowedChildNodes(ReturnTargetNode));

	if (UMounteaDialogueGraphNode_DialogueNodeBase* DialogueNode = Cast<UMounteaDialogueGraphNode_DialogueNodeBase>(ReturnTargetNode))
	{
		FDataTableRowHandle Handle;
		Handle.DataTable = DialogueNode->GetDataTable();
		Handle.RowName = DialogueNode->GetRowName();
		Context->UpdateActiveDialogueTable(Handle);
		Context->UpdateActiveDialogueRow(UMounteaDialogueSystemBFC::FindDialogueRow(Handle.DataTable, Handle.RowName));
	}
	Context->ActiveDialogueRowDataIndex = 0;
	ReturnTargetNode = nullptr;
}

void UPXMounteaDialogueDecorator_TradeGood::CleanupDecorator_Implementation()
{
	// Super 会把 OwningManager 置空，所以先解绑
	if (OwningManager)
	{
		OwningManager->GetDialogueRowFinishedEventHandle().RemoveDynamic(this, &UPXMounteaDialogueDecorator_TradeGood::OnFailureRowFinished);
	}
	ReturnTargetNode = nullptr;

	// 还原运行时挂的临时价格表：节点重新指回原表资产，临时表 RF_Transient 随 GC 回收。
	// 原表资产从始至终未被写入，"[Price]" 只存在于临时表，不落盘。
	if (PricedNode && OriginalDataTable)
	{
		PricedNode->SetDataTable(OriginalDataTable);
	}
	PricedNode = nullptr;
	OriginalDataTable = nullptr;
	PricedDataTable = nullptr;

	Super::CleanupDecorator_Implementation();
}

#undef LOCTEXT_NAMESPACE
