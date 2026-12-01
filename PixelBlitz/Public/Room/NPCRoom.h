// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NPCRoom.generated.h"

class UBoxComponent;
class USoundBase;
class ABasePXCharacter;

/**
 * NPC 房间（可嵌入任意关卡的缓冲区 Actor）。
 *
 * 定位：摆进流送子关（或 TestMap 常驻关）的一个区域容器，玩家进入即视为
 * 进入"缓冲区"——切换 BGM + 暂停顶部计时器（竞速秒表），离开后恢复。
 * 子关整体位移由流送 LevelTransform 完成，本类不需要 ABasePlatform 那套
 * SetLoadLevelLocationOffset 补偿（NPC/Spawner 同理）。
 *
 * 用法：关卡里摆蓝图派生（或直接用 C++ 类），拖 RoomBounds 的 Box Extent
 * 圈出房间范围；RoomBGM 填房内 BGM（为空则只暂停计时器不切 BGM）。
 * 离开后的恢复 BGM 默认自动取关卡行 FLevelData.BGM（行名来自
 * PXGameInstance::GetCurLevelName_Simple(false)），也可用 RestoreBGMOverride 强制指定。
 *
 * 注意：
 * ① 计时器是跨关累计的累加秒表，StartRaceTimer(true) 只恢复不清零，符合缓冲区语义；
 * ② PlayBGM 对同一音源会直接 return（不重播），故房内 BGM 与关卡 BGM 相同时进入无副作用；
 * ③ 离开恢复关卡 BGM 时会从头播放（AudioSubsystem 无断点续播接口），后续需要再加。
 */
UCLASS()
class PIXELBLITZ_API ANPCRoom : public AActor
{
	GENERATED_BODY()

public:

	ANPCRoom(const FObjectInitializer& ObjectInitializer);

	// ── 区域边界：玩家与它产生 Overlap 即进出房间，尺寸在蓝图/实例面板里拖 Box Extent ──
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPCRoom")
	TObjectPtr<UBoxComponent> RoomBounds;

	// ── 进入时播放的房内 BGM（为空则不切 BGM，只暂停计时器）──
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPCRoom|Audio")
	TSoftObjectPtr<USoundBase> RoomBGM;

	// ── 离开时是否恢复 BGM ──
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPCRoom|Audio", meta = (EditConditionHides))
	bool bRestoreBGMOnExit = true;

	// ── 恢复 BGM 手动覆盖项：为空时自动取关卡行 FLevelData.BGM ──
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPCRoom|Audio")
	TSoftObjectPtr<USoundBase> RestoreBGMOverride;

	// ── 进入时是否暂停顶部计时器（离开恢复）──
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPCRoom|Timer")
	bool bPauseRaceTimerOnEnter = true;

	// 当前在房间内的玩家（不在则为 null）
	UPROPERTY(BlueprintReadOnly, Category = "NPCRoom")
	TObjectPtr<ABasePXCharacter> PlayerCharacter;

	// 玩家当前是否在房间内
	UFUNCTION(BlueprintPure, Category = "NPCRoom")
	bool IsPlayerInside() const { return bPlayerInside; }

protected:

	virtual void NotifyActorBeginOverlap(AActor* OtherActor) override;
	virtual void NotifyActorEndOverlap(AActor* OtherActor) override;

	/**
	 * 玩家进入房间。C++ 默认实现 = 切 BGM + 暂停计时器。
	 * 蓝图覆写时记得调用 Parent: OnPlayerEnterRoom，否则默认逻辑被吞
	 * （同 Fight_Interface 覆写不调 Parent 的历史坑）。
	 */
	UFUNCTION(BlueprintNativeEvent, Category = "NPCRoom")
	void OnPlayerEnterRoom(ABasePXCharacter* Player);
	virtual void OnPlayerEnterRoom_Implementation(ABasePXCharacter* Player);

	/** 玩家离开房间。C++ 默认实现 = 恢复 BGM + 恢复计时器。 */
	UFUNCTION(BlueprintNativeEvent, Category = "NPCRoom")
	void OnPlayerExitRoom(ABasePXCharacter* Player);
	virtual void OnPlayerExitRoom_Implementation(ABasePXCharacter* Player);

	// ─────────────────────────────────────────────────────────────
	// 开放函数接口（占位声明，暂不实现；房间后续业务从这里扩）
	// ─────────────────────────────────────────────────────────────

	/** 打开商店/交易（交易房业务）。占位：暂未实现。 */
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "NPCRoom|Service")
	void OpenShop();
	virtual void OpenShop_Implementation();

	/** 播放剧情/发起对话（剧情点业务）。占位：暂未实现。 */
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "NPCRoom|Service")
	void StartStory();
	virtual void StartStory_Implementation();

private:

	bool bPlayerInside = false;

	/** 离开恢复用的 BGM：RestoreBGMOverride > 关卡行 FLevelData.BGM（查不到返回 null，不切）。 */
	USoundBase* ResolveRestoreBGM();
};
