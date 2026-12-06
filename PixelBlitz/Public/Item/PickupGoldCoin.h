// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Item/BaseInteractableItem.h"
#include "PickupGoldCoin.generated.h"

/**
 * 金币拾取物（2026-12-03 用户裁决：B_PickUpItem_Gold 改挂本 C++ 类，经济核心逻辑归 C++；
 * 拾取方式 = 走近自动拾取（OnApproachEffect），不走交互键 OnInteractEffect——原 BP 金币（敌人掉金）即此行为）：
 * - 面额确定在 BeginPlay 调用 DetermineGoldNum()（确定生成函数）：唯一输入 = RandomGoldNumRange
 *   （FVector2D，Editor/BP 可配；X==Y 即固定面额）——确定的最终值存入私有 DeterminedGoldNum（经济真相源）
 * - 拾取（OnApproachEffect_Implementation，玩家进入金币碰撞盒时由基类 NotifyActorBeginOverlap 自动触发）：
 *   防重入 → Super 接近音效 → JustPickedGolds += DeterminedGoldNum 入账 →
 *   IFight_Interface::Execute_OnPickGold（HUD 双刷新）→ 金色飘字 +N → 禁碰撞 + 销毁
 * - BeginPlay 确定面额后调用 BP_OnGoldNumDetermined(FinalGoldNum)，BP 在此按面额选翻书帧分支；
 *   也可用 GetDeterminedGoldNum() 查询
 * - BP（B_PickUpItem_Gold reparent 到本类）只保留表现：翻书帧等；BP 侧必须删除原拾取段
 *   （Event OnInteractEffect 里的入账/飘字/Destroy——入账与销毁已归 C++，保留即双份入账/双重销毁）
 */
UCLASS()
class PIXELBLITZ_API APickupGoldCoin : public ABaseInteractableItem
{
	GENERATED_BODY()

public:
	// 面额随机范围（X=最小，Y=最大），开放给编辑器/蓝图配置；X==Y 即固定面额。
	// 外部（如金钱盾散落）要指定面额：SpawnActorDeferred 延迟生成后设 RandomGoldNumRange=(N,N)，再 FinishSpawning
	// 触发 BeginPlay → 确定生成函数按范围生成（得到精确 N，守恒成立）；敌人掉金不设值则走默认 (1,10) 随机
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GoldCoin")
	FVector2D RandomGoldNumRange = FVector2D(1.0, 10.0);

	// 确定生成函数（BeginPlay 调用）：按「外部指定 / 范围随机」确定最终面额，幂等（已确定直接返回，防重复调用面额漂移）。
	// C++ 负责生成，BP 不调用它——BP 通过 On Gold Num Determined 事件或 GetDeterminedGoldNum() 拿确定值
	int32 DetermineGoldNum();

	// BeginPlay 确定的最终面额（纯查询，供 BP 表现层使用）
	UFUNCTION(BlueprintPure, Category = "GoldCoin")
	int GetDeterminedGoldNum() const { return DeterminedGoldNum; }

	// BeginPlay 确定面额后回调 BP：参数 FinalGoldNum 即按 RandomGoldNumRange 生成的最终确定值。
	// BP 在此事件里按面额选翻书帧（原 <3 / >5 分支），替换原 RandomIntegerInRange + SET GoldNum 段
	UFUNCTION(BlueprintImplementableEvent, Category = "GoldCoin", meta = (DisplayName = "On Gold Num Determined"))
	void BP_OnGoldNumDetermined(int FinalGoldNum);

protected:
	virtual void BeginPlay() override;
	// 走近自动拾取（BlueprintNativeEvent 实现）：玩家进入碰撞盒触发，C++ 全包入账/飘字/销毁。
	// 注意：不重写 OnInteractEffect——金币不走交互键路径
	virtual void OnApproachEffect_Implementation(AActor* OtherActor) override;

private:
	// 经济真相源：BeginPlay 确定后就固定
	int32 DeterminedGoldNum = 0;

	// 防重入标志（基类 bInteracted 是 private 且归交互键路径，本类自持）
	bool bPickedUp = false;
};
