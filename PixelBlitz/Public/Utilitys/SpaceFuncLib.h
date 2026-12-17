// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "EngineUtils.h"
#include "PixelBlitz.h"
#include "Interfaces/Fight_Interface.h"
#include "SpaceFuncLib.generated.h"

class USceneComponent;

UENUM(BlueprintType)
enum EWorldDirection
{
	East,
	North,
	West,
	South
};



/**
 * 
 */
UCLASS(Abstract, MinimalAPI)
class USpaceFuncLib : public UObject
{
	GENERATED_BODY()
	
public:

	// 判断某个镜头中，A是否在B的右侧
	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Space")
	static bool ActorAtActorRight(AActor* A, AActor* B, const int PlayerIndex = 0);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Space")
	static bool ActorAtActorRightWithOffset(AActor* A, AActor* B, const int PlayerIndex = 0, FVector OffsetA = FVector(0), FVector OffsetB = FVector(0));

	// 获得某镜头中，A相对B的距离
	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Space")
	static FVector2D GetDistance2D_InScreen(AActor* A, AActor* B, const int PlayerIndex = 0, FVector OffsetA = FVector(0), FVector OffsetB = FVector(0));
	
	// 判断某个镜头中，A是否在B的前侧（离镜头更近）
	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Space")
	static bool ActorAtActorFront(AActor* A, AActor* B, const int PlayerIndex = 0);

	// 判断A、B的上下关系
	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Space")
	static bool ActorAtActorUP(AActor* A, AActor* B);

	// 计算A相对于B的世界方位
	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Space")
	static EWorldDirection ActorAtActorWorldDirection(AActor* A, AActor* B, const float OffsetRotation = 0);

	
	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Space")
	static float GetDistanceX(AActor* A, AActor* B, const int PlayerIndex = 0);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Space")
	static float GetDistanceY(AActor* A, AActor* B, const int PlayerIndex = 0);

	// 判断目标下方是否有悬崖
	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Space")
	static bool CheckCliff(const FVector& StartLocation, const float CliffHeight = 50);

	// 判断是否过程是否有悬崖
	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Space")
	static bool CheckCliffProcess(const FVector& StartLocation, const FVector& EndLocation, float CliffHeight = 50, float CheckRate = 0.8, float MinDirSwitchDistance = 5);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Space")
	static bool GetJumpPoints(TArray<FVector>& Points, const FVector& StartLocation, const FVector& TargetLocation, float MaxHorizontalDistance = 200, float HigherDistance = 100, float LowerDistance = 200, float PerCheckDistance = 30);

	// 获取同一平台某方向距离上可以移动的最远位置（检测 墙体 和 悬崖）
	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Space")
	static FVector GetHorizontalFarestPosition(const FVector& StartLocation, FVector& Direction, float RemDistance, float CliffHeight = 50, float PerCheckDistance = 20);
	
	
	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Space")
	static FVector GetDirection2DFromPlayerViewPoint(const int PlayerIndex = 0);


	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Space", meta = (WorldContext = "WorldContextObject"))
	static bool IsActorInScreen(const UObject* WorldContextObject, AActor* Actor, float BufferPercentage = 0.0f, FVector Offset = FVector(0));

	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Space", meta = (WorldContext = "WorldContextObject"))
	static bool IsPointInScreen(const UObject* WorldContextObject, const FVector& Point, float BufferPercentage = 0.0f);


	// bClamp 超出屏幕时是否按屏幕边界内的计算
	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Space", meta = (WorldContext = "WorldContextObject"))
	static FVector2D GetActorPositionInScreen(const UObject* WorldContextObject, AActor* Actor, FVector Offset = FVector(0), bool bClamp = false, float BufferPercentage = -0.02f);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Space")
	static float CalAngle(FVector A, FVector B);
	
	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Space")
	static float CalAngle2D(FVector2D A, FVector2D B);

	// 视角切：Sprite 朝向相对玩家视角水平转移角(CurBlendYaw)折返后是否落在切口区间 [80,100]。
	// 用于快速吸引怪物注意力、减少纸片侧立状态的显示机会。CurBlendYaw 内部取自玩家控制的 ABasePXCharacter。
	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Space")
	static bool InViewCut(USceneComponent* Sprite);

	// 心眼刀：把弱点刷新方位向玩家方位靠拢。偏离超过 BiasAngle 时收拢到边界，本来就在范围内则偏移 0；未学该天赋时原样返回 RandomYaw
	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Space")
	static float GetWeakPointBiasYaw(AActor* Enemy, float RandomYaw, int PlayerIndex = 0, float DefaultBiasAngle = 30.f);


	template<typename T>
	static T* FindActorInRangeClosest(const UObject* WorldContextObject, AActor* A, const TArray<AActor*>& ActorsToIgnore, FVector2D InRange = {0, 1000}, bool bAlive = true);
	template<typename T>
	static T* FindActorInRangeFarthest(const UObject* WorldContextObject, AActor* A, const TArray<AActor*>& ActorsToIgnore, FVector2D InRange = {0, 1000}, bool bAlive = true);
	template<typename T>
	static T* FindActorInRangeRandomOne(const UObject* WorldContextObject, AActor* A, const TArray<AActor*>& ActorsToIgnore,  FVector2D InRange = {0, 1000}, bool bAlive = true);
	template<typename T>
	static TArray<T*> FindActorsInRange(const UObject* WorldContextObject, AActor* A, const TArray<AActor*>& ActorsToIgnore,  FVector2D InRange = {0, 1000}, bool bAlive = true);
	
	
	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Space", meta = (WorldContext = "WorldContextObject", AutoCreateRefTerm="ActorsToIgnore"))
	static ABaseEnemy* FindEnemyInRangeClosest(const UObject* WorldContextObject, AActor* A, const TArray<AActor*>& ActorsToIgnore, FVector2D InRange = FVector2D(0, 1000));
	
	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Space", meta = (WorldContext = "WorldContextObject", AutoCreateRefTerm="ActorsToIgnore"))
	static ABaseEnemy* FindEnemyInRangeFarthest(const UObject* WorldContextObject, AActor* A, const TArray<AActor*>& ActorsToIgnore, FVector2D InRange = FVector2D(0, 1000));

	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Space", meta = (WorldContext = "WorldContextObject", AutoCreateRefTerm="ActorsToIgnore"))
	static ABaseEnemy* FindEnemyInRangeRandomOne(const UObject* WorldContextObject, AActor* A, const TArray<AActor*>& ActorsToIgnore, FVector2D InRange = FVector2D(0, 1000));

	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Space", meta = (WorldContext = "WorldContextObject", AutoCreateRefTerm="ActorsToIgnore"))
	static TArray<ABaseEnemy*> FindEnemiesInRange(const UObject* WorldContextObject, AActor* A, const TArray<AActor*>& ActorsToIgnore, FVector2D InRange = FVector2D(0, 1000));

	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Space", meta = (WorldContext = "WorldContextObject", AutoCreateRefTerm="ActorsToIgnore"))
	static TArray<FVector> GetRadialDirections(const UObject* WorldContextObject, AActor* A, int DirectionNum);
	
};

template <typename T>
T* USpaceFuncLib::FindActorInRangeClosest(const UObject* WorldContextObject, AActor* A, const TArray<AActor*>& ActorsToIgnore, FVector2D InRange, bool bAlive)
{
	TArray<T*> TmpTargets = FindActorsInRange<T>(WorldContextObject, A, ActorsToIgnore, InRange, bAlive);
	if (TmpTargets.IsEmpty()) return nullptr;
	
	T* Result = nullptr;
	float TmpCurDistance = BIG_NUMBER;
	
	for (T* B : TmpTargets)
	{
		float Distance = A->GetDistanceTo(B);
		if (Distance < TmpCurDistance)
		{
			TmpCurDistance = Distance;
			Result = B;
		}
	}
	
	return Result;
}

template <typename T>
T* USpaceFuncLib::FindActorInRangeFarthest(const UObject* WorldContextObject, AActor* A, const TArray<AActor*>& ActorsToIgnore, FVector2D InRange, bool bAlive)
{
	TArray<T*> TmpTargets = FindActorsInRange<T>(WorldContextObject, A, ActorsToIgnore, InRange, bAlive);
	if (TmpTargets.IsEmpty()) return nullptr;
	
	T* Result = nullptr;
	float TmpCurDistance = 0;
	
	for (T* B : TmpTargets)
	{
		float Distance = A->GetDistanceTo(B);
		if (Distance > TmpCurDistance)
		{
			TmpCurDistance = Distance;
			Result = B;
		}
	}
	
	return Result;
}

template <typename T>
T* USpaceFuncLib::FindActorInRangeRandomOne(const UObject* WorldContextObject, AActor* A,const TArray<AActor*>& ActorsToIgnore,  FVector2D InRange, bool bAlive)
{
	TArray<T*> TmpTargets = FindActorsInRange<T>(WorldContextObject, A, ActorsToIgnore, InRange, bAlive);
	if (TmpTargets.IsEmpty()) return nullptr;
	
	return TmpTargets[FMath::RandHelper(TmpTargets.Num())];
}

template <typename T>
TArray<T*> USpaceFuncLib::FindActorsInRange(const UObject* WorldContextObject, AActor* A,
	const TArray<AActor*>& ActorsToIgnore, FVector2D InRange, bool bAlive)
{
	TArray<T*> TmpTargets;
	
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN_VAL(A, TmpTargets)
	UWorld* World = WorldContextObject->GetWorld();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN_VAL(World, TmpTargets)
	
	for (TActorIterator<T> It(World); It; ++It)
	{
		T* B = *It;
		if (A == B) continue;
		if (!IsValid(B)) continue;
		if (ActorsToIgnore.Contains(B)) continue;
		
		if (bAlive)
		{
			if (!B->template Implements<UFight_Interface>() || !IFight_Interface::Execute_IsAlive(B))
			{
				continue;
			}
		}

		float Distance = A->GetDistanceTo(B);
		if (Distance < InRange.X || Distance > InRange.Y) continue;

		TmpTargets.Add(B);
	}

	return TmpTargets;
}
