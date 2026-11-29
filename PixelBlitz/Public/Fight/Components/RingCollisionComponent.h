// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Components/SceneComponent.h"
#include "RingCollisionComponent.generated.h"

class UCapsuleComponent;

// 环内有 Actor 进入（事件模式，需先 EnableRingCapsuleProxy）
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnRingActorEnter, AActor*, Actor);

// 环内有 Actor 离开（事件模式，需先 EnableRingCapsuleProxy）
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnRingActorExit, AActor*, Actor);

/**
 * 圆柱环碰撞检测（Annulus / Ring）
 *
 * 形状：以组件世界位置为轴心的圆柱环——XY 平面上内半径(InnerRadius)~外半径(OuterRadius)
 * 之间的圆环区域，Z 方向 ±HalfHeight。
 * 继承 USceneComponent，可直接挂在 Boss 根组件或任意 Socket 上（带相对偏移），环心 = 组件世界位置。
 *
 * 实现：外圆用 Sphere Overlap 做粗筛（查询模式）或 UCapsuleComponent 代理做重叠事件
 * （事件模式），再用纯数学剔除内半径，得到真正的"环"。内圈是安全区（贴身打不到）。
 *
 * 两种用法：
 * 1. 查询模式（推荐 BOSS 旋风斩分次判定）：GetActorsInRing / IsLocationInRing，
 *    由技能计时器/AnimNotify 按段调用，每段之间用 ActorsToIgnore 或上层去重控制"每段只打一次"。
 * 2. 事件模式：EnableRingCapsuleProxy 创建 UCapsuleComponent 代理（QueryOnly），
 *    通过 OnRingActorEnter/OnRingActorExit 感知进出，进出的判定同样经过环剔除。
 */
UCLASS(BlueprintType, ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class PIXELBLITZ_API URingCollisionComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	URingCollisionComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// ---- 环形状参数（轴心 = 组件自身世界位置，可挂在 Boss 的 Socket 上）----

	// 外半径，环外边界
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Components|RingCollision", meta=(ClampMin=0.0))
	float OuterRadius = 300.f;

	// 内半径，环内安全区（>= OuterRadius 时按 0 处理，退化为实心圆盘）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Components|RingCollision", meta=(ClampMin=0.0))
	float InnerRadius = 100.f;

	// 圆柱半高，|目标Z - 环心Z| 超出即不命中
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Components|RingCollision", meta=(ClampMin=0.0))
	float HalfHeight = 150.f;

	// 忽略 Z 高度，只做 XY 平面环判定（强俯视角战斗可开）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Components|RingCollision")
	bool bIgnoreHeight = false;

	// ---- 检测配置 ----

	// 粗筛检测通道（查询模式的 Overlap 通道 / 事件模式代理胶囊的响应通道）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Components|RingCollision")
	TEnumAsByte<ECollisionChannel> DetectionChannel = ECC_Pawn;

	// 是否按阵营过滤（Owner 需实现 IFight_Interface 提供 GetEnemyCamp，同 FightComponent 规则）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Components|RingCollision")
	bool bUseCampFilter = true;

	// Owner 的敌方阵营（BeginPlay 时自动从 IFight_Interface::GetEnemyCamp 填充）
	UPROPERTY(BlueprintReadOnly, Category="Components|RingCollision")
	FGameplayTagContainer EnemyTags;

	// ---- 调试绘制 ----

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Components|RingCollision")
	bool bDrawDebug = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Components|RingCollision", meta=(EditCondition=bDrawDebug, EditConditionHides))
	int32 DebugSegments = 32;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Components|RingCollision", meta=(EditCondition=bDrawDebug, EditConditionHides))
	float DebugThickness = 2.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Components|RingCollision", meta=(EditCondition=bDrawDebug, EditConditionHides))
	float DebugLifeTime = 0.f;

	// ---- 结果 ----

	UPROPERTY(BlueprintAssignable, Category="Components|RingCollision")
	FOnRingActorEnter OnRingActorEnter;

	UPROPERTY(BlueprintAssignable, Category="Components|RingCollision")
	FOnRingActorExit OnRingActorExit;

	/** 当前处于环内的 Actor（事件模式维护；查询模式不写入） */
	UPROPERTY(BlueprintReadOnly, Category="Components|RingCollision")
	TArray<AActor*> CurrentRingActors;

	// ---- 查询模式 API ----

	/** 世界坐标点是否在环内（内半径 < XY距离 <= 外半径 且 Z 在高度范围内） */
	UFUNCTION(BlueprintCallable, Category="Components|RingCollision")
	bool IsLocationInRing(const FVector& WorldLocation) const;

	/** Actor 是否在环内（按 Actor 位置判定） */
	UFUNCTION(BlueprintCallable, Category="Components|RingCollision")
	bool IsActorInRing(AActor* Actor) const;

	/**
	 * 获取环内所有 Actor（粗筛：以环心为中心做外半径球体 Overlap；精筛：内半径剔除 + 高度 + 阵营）
	 * @param ActorsToIgnore 额外忽略的 Actor（Owner 自身自动忽略）
	 */
	UFUNCTION(BlueprintCallable, Category="Components|RingCollision")
	TArray<AActor*> GetActorsInRing(const TArray<AActor*>& ActorsToIgnore);

	/** 环心世界坐标 */
	UFUNCTION(BlueprintPure, Category="Components|RingCollision")
	FVector GetRingCenter() const;

	/** 内半径（做了退化保护：>= OuterRadius 时返回 0） */
	UFUNCTION(BlueprintPure, Category="Components|RingCollision")
	float GetEffectiveInnerRadius() const;

	// ---- 事件模式 API（UCapsuleComponent 代理）----

	/**
	 * 在 Owner 上创建 UCapsuleComponent 代理（半径=OuterRadius，半高=HalfHeight，QueryOnly），
	 * 挂到 AttachParent 的 SocketName 上，进出环通过 OnRingActorEnter/OnRingActorExit 广播。
	 * 已存在代理时重复调用返回现有代理。
	 */
	UFUNCTION(BlueprintCallable, Category="Components|RingCollision")
	UCapsuleComponent* EnableRingCapsuleProxy(USceneComponent* NewAttachParent, FName NewSocketName = NAME_None);

	/** 销毁事件模式的胶囊代理 */
	UFUNCTION(BlueprintCallable, Category="Components|RingCollision")
	void DisableRingCapsuleProxy();

private:
	// 事件模式胶囊代理
	UPROPERTY()
	TObjectPtr<UCapsuleComponent> RingCapsuleProxy;

	// 阵营过滤（同 FightComponent：目标 GetOwnCamp 与 Owner 的 GetEnemyCamp 有交集）
	bool PassesCampFilter(AActor* Actor) const;

	void HandleProxyBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	void HandleProxyEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

	// 调试绘制：上下双圈 + 内外环 + 竖向连线
	void DrawRingDebug();
};
