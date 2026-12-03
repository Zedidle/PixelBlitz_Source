// Fill out your copyright notice in the Description page of Project Settings.


#include "Item/PickupGoldCoin.h"

#include "Core/PXSaveGameSubSystemFuncLib.h"
#include "Interfaces/Fight_Interface.h"
#include "SaveGame/PXMainSaveGame.h"
#include "Utilitys/CommonFuncLib.h"


void APickupGoldCoin::BeginPlay()
{
	Super::BeginPlay();

	// 确定生成函数确定面额后回调 BP 表现层（Super 之后，组件/表现就绪），BP 用参数选翻书帧等表现分支
	BP_OnGoldNumDetermined(DetermineGoldNum());
}

int32 APickupGoldCoin::DetermineGoldNum()
{
	// 幂等：已确定直接返回，防重复调用导致面额漂移
	if (DeterminedGoldNum > 0)
	{
		return DeterminedGoldNum;
	}

	// 面额唯一输入 = RandomGoldNumRange（X==Y 即固定面额，金钱盾散落链用它精确指定；敌人掉金走默认 (1,10) 随机）。
	// 确定值记入 DeterminedGoldNum（经济真相源），入账/显示一律读它
	int32 Min = FMath::Max(1, static_cast<int32>(FMath::Min(RandomGoldNumRange.X, RandomGoldNumRange.Y)));
	int32 Max = FMath::Max(Min, static_cast<int32>(FMath::Max(RandomGoldNumRange.X, RandomGoldNumRange.Y)));

	DeterminedGoldNum = FMath::RandRange(Min, Max);
	return DeterminedGoldNum;
}

void APickupGoldCoin::OnApproachEffect_Implementation(AActor* OtherActor)
{
	// 防重入：金币「走近即拾取」，玩家进入碰撞盒即结算；基类 bInteracted 是 private 且归交互键路径，本类自持标志
	if (bPickedUp)
	{
		return;
	}
	bPickedUp = true;

	// Super：走近音效（Sound_OnApproach）。金币的拾取音效资产配在这个字段上（原交互音效路径不再触发）
	Super::OnApproachEffect_Implementation(OtherActor);

	// 入账（C++ 单一真相源）。与 TrySpendGold 同池：拾取只进 JustPickedGolds（小关结算 MergePickedGoldToWallet 并账）
	UPXMainSaveGame* MainSave = UPXSaveGameSubSystemFuncLib::GetMainData(this);
	if (MainSave && DeterminedGoldNum > 0)
	{
		MainSave->JustPickedGolds += DeterminedGoldNum;
	}

	// 转发 OnPickGold：内部已做 RefreshGoldNum + PlayerStatusWidget->OnPickGold（HUD 双刷新）
	if (OtherActor && OtherActor->GetClass()->ImplementsInterface(UFight_Interface::StaticClass()))
	{
		IFight_Interface::Execute_OnPickGold(OtherActor);
	}

	// 金色飘字 +N（颜色按 Gold 类型内部处理）
	UCommonFuncLib::SpawnFloatingCombatText(
		EFloatingTextType::Gold, FText::AsNumber(DeterminedGoldNum), nullptr, GetActorLocation());

	// 禁碰撞 + 销毁：overlap 通知内销毁安全，先禁碰撞防同帧重复重叠；
	// 玩家 InteractableItems 列表里的弱指针随之失效（交互键遍历有 IsValid 保护），无悬挂引用
	SetActorEnableCollision(false);
	Destroy();
}
