// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "NiagaraSystem.h"
#include "Fight/Skills/BaseSkill.h"
#include "BaseRingSkill.generated.h"

// 每段环打击触发时广播，SegmentIndex 为该段在 Segments 数组中的下标
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnRingStrikeTriggered, int32, SegmentIndex);

/**
 * 分段环打击配置
 * Delay 为该段相对技能启动的延时；环半径 <=0 时回退到技能默认值
 */
USTRUCT(BlueprintType)
struct FRingStrikeSegment
{
	GENERATED_BODY()

	// 该段相对 StartRingStrikes 的延时（秒）
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Delay = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int Damage = 10;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FVector Knockback = FVector(100, 100, 100);

	// 环内半径（<=0 时用技能的 DefaultInnerRadius）
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float InnerRadius = -1.f;

	// 环外半径（<=0 时用技能的 DefaultOuterRadius）
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float OuterRadius = -1.f;

	// 圆柱半高（<=0 时用技能的 DefaultHalfHeight）
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float HalfHeight = -1.f;

	// 该段生成的环状斩击 Niagara（每段各自一份，段触发时生成）
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	UNiagaraSystem* RingNiagara = nullptr;

	// 生成时的缩放（直接作为 SpawnSystemAtLocation 的 Scale）
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FVector Scale3D = FVector::OneVector;
};

/**
 * 圆柱环分段打击技能基类（BOSS 旋风斩等范围技能）
 *
 * 不挂常驻碰撞组件：每段通过 UPXGameplayStatics::GetActorsInRing 做一次临时
 * 环查询（球形 Overlap 粗筛 + 内半径剔除），命中走 BaseSkill 既有伤害管线
 * （CanDamageEffect → UStateComponent::DecreaseHP → OnAttackHit）。
 *
 * BP 子类用法：配置 Segments 分段 → 触发时（BP_OnSkillStart 等）调 StartRingStrikes；
 * 段间表现钩子：BP_OnRingStrikeBegin（每段起手，放 VFX/预备特效）、BP_OnRingStrikeHit（每个目标命中后）。
 */
UCLASS()
class PIXELBLITZ_API ABaseRingSkill : public ABaseSkill
{
	GENERATED_BODY()

public:
	ABaseRingSkill();

	// ---- 分段配置 ----

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Skill|Ring", meta=(AllowPrivateAccess=true))
	TArray<FRingStrikeSegment> Segments;

	// ---- 默认环参数（各段未覆盖时生效）----

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Skill|Ring", meta=(AllowPrivateAccess=true))
	float DefaultInnerRadius = 100.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Skill|Ring", meta=(AllowPrivateAccess=true))
	float DefaultOuterRadius = 300.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Skill|Ring", meta=(AllowPrivateAccess=true))
	float DefaultHalfHeight = 150.f;

	// ---- 环心 ----

	// 环心跟随 Owner（BOSS 移动中旋风判定跟着走）；false = 固定在技能 Actor 位置
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Skill|Ring", meta=(AllowPrivateAccess=true))
	bool bCenterFollowOwner = true;

	// 环心相对跟随基准的偏移
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Skill|Ring", meta=(AllowPrivateAccess=true))
	FVector CenterOffset = FVector::ZeroVector;

	// ---- 去重与调试 ----

	// 整个技能生命期内每个目标只结算一次（跨段去重）；false = 每段都可重复命中
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Skill|Ring", meta=(AllowPrivateAccess=true))
	bool bHitEachActorOnce = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Skill|Ring")
	bool bDrawDebugRing = false;

	UPROPERTY(BlueprintReadWrite, Category="Skill|Ring", meta=(ExposeOnSpawn))
	float DebugDrawDuration = 3.f;

	// 生成后自动按各段 Delay 启动；BP 里再调 StartRingStrikes 会被忽略，避免重复触发
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Skill|Ring")
	bool bAutoStartOnBeginPlay = true;

	// ---- API ----

	// 启动全部分段：按各段 Delay 设定时器，到点各执行一次环打击
	UFUNCTION(BlueprintCallable, Category="Skill|Ring")
	void StartRingStrikes();

	// 停止所有未触发的分段（OnSkillEnd/回收时自动调用）
	UFUNCTION(BlueprintCallable, Category="Skill|Ring")
	void StopRingStrikes();

	// 立即执行第 SegmentIndex 段；由 StartRingStrikes 按各段 Delay 定时调用
	UFUNCTION(BlueprintCallable, Category="Skill|Ring")
	void ExecuteRingStrike(int SegmentIndex);

	// 每段触发时广播，参数为该段在 Segments 数组中的下标（0,1,2...）
	UPROPERTY(BlueprintAssignable, Category="Skill|Ring")
	FOnRingStrikeTriggered OnRingStrikeTriggered;

	// 当前正在触发的段索引（Segments 数组下标；-1 = 尚未触发）
	UPROPERTY(BlueprintReadOnly, Category="Skill|Ring")
	int32 CurrentRingStrikeIndex = INDEX_NONE;

	// 当前环心（bCenterFollowOwner 时取 Owner 位置，否则技能 Actor 位置）
	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Skill|Ring")
	FVector GetRingCenter() const;

	// 读取当前段索引（Segments 数组下标；-1 = 尚未触发）
	UFUNCTION(BlueprintPure, Category="Skill|Ring")
	int32 GetCurrentRingStrikeIndex() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// 已启动标记（防止 BeginPlay 自动启动与 BP 手动调用重复触发）
	bool bRingStrikesStarted = false;

	// 跨段去重记录（bHitEachActorOnce=true 时生效）
	UPROPERTY(BlueprintReadOnly)
	TArray<AActor*> ActorsEffected;

	UPROPERTY()
	TArray<FTimerHandle> SegmentTimers;

	// 每段起手钩子（放 VFX / 挥砍表现）
	UFUNCTION(BlueprintImplementableEvent, DisplayName="OnRingStrikeBegin")
	void BP_OnRingStrikeBegin(int SegmentIndex);

	// 每个目标命中后钩子（可叠加自定义表现/GAS 效果）
	UFUNCTION(BlueprintImplementableEvent, DisplayName="OnRingStrikeHit")
	void BP_OnRingStrikeHit(AActor* HitTarget, int SegmentIndex);
};
