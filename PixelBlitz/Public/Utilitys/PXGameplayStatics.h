// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Core/PXGameInstance.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "PXCustomStruct.h"
#include "PXGameplayStatics.generated.h"


class UPXLocalPlayer;
class UPXSettingsShared;
class APXGameState;
class APXPlayerState;
class APXPlayerController;

UCLASS()
class PIXELBLITZ_API UPXGameplayStatics : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "PXGameplayStatics", meta=(WorldContext="WorldContextObject"))
	static UPXGameInstance* GetGameInstance(const UObject* WorldContextObject);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "PXGameplayStatics", meta=(WorldContext="WorldContextObject"))
	static APXGameMode* GetGameMode(const UObject* WorldContextObject);


	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "PXGameplayStatics", meta=(WorldContext="WorldContextObject"))
	static APXGameState* GetGameState(const UObject* WorldContextObject);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "PXGameplayStatics", meta=(WorldContext="WorldContextObject"))
	static APXPlayerState* GetPlayerState(const UObject* WorldContextObject, int32 PlayerIndex = 0);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "PXGameplayStatics", meta=(WorldContext="WorldContextObject"))
	static APXPlayerController* GetPlayerController(const UObject* WorldContextObject, int32 PlayerIndex = 0);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "PXGameplayStatics", meta=(WorldContext="WorldContextObject"))
	static ABasePXCharacter* GetPlayerCharacter(const UObject* WorldContextObject, int32 PlayerIndex = 0);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "PXGameplayStatics", meta=(WorldContext="WorldContextObject"))
	static UPXLocalPlayer* GetLocalPlayer(const UObject* WorldContextObject, int32 PlayerIndex = 0);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "PXGameplayStatics", meta=(WorldContext="WorldContextObject"))
	static UPXSettingsShared* GetSettingsShared(const UObject* WorldContextObject);


	template <typename T>
	static void GetAllActorsOfClass(const UObject* WorldContextObject, TSubclassOf<T> ActorClass, TArray<T*>& OutArray)
	{
		OutArray.Reset();

		if (ActorClass)
		{
			if (UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull))
			{
				for (TActorIterator<T> It(World, ActorClass); It; ++It)
				{
					OutArray.Add(*It);
				}
			}
		}
	}


#pragma region Gameplay Talent
	UFUNCTION(BlueprintCallable, BlueprintPure, Category="PXGameplayStatics | Talent", meta=(WorldContext="WorldContextObject"))
	static bool IsChosenTalent(const UObject* WorldContextObject, FGameplayTag Tag);

	UFUNCTION(BlueprintCallable, Category="PXGameplayStatics | Talent", meta=(WorldContext="WorldContextObject"))
	static void ChoiceTalent(const UObject* WorldContextObject, FGameplayTag Tag);

	UFUNCTION(BlueprintCallable, Category="PXGameplayStatics | Talent", meta=(WorldContext="WorldContextObject"))
	static void UnChoiceTalent(const UObject* WorldContextObject, FGameplayTag Tag);

	// 技能品阶颜色（白银/黄金/传说），配置在 PXGameDataAsset 的 AbilityQualityColors（Ability 分类）
	UFUNCTION(BlueprintPure, Category="PXGameplayStatics | Talent")
	static FLinearColor GetAbilityQualityColor(EAbilityQuality Quality);

	// 从技能 Tag 尾部 .Levelx 取等级（如 Ability.Blackthorn.Level2 → 2）；无 .Level 段或无效 Tag 默认返回 1
	UFUNCTION(BlueprintPure, Category="PXGameplayStatics | Talent")
	static int32 GetAbilityLevel(const FGameplayTag& AbilityTag);
#pragma endregion



	UFUNCTION(BlueprintCallable, Category = "PXGameplayStatics", meta=(WorldContext="WorldContextObject"))
	static void SpawnForceFeedbackAttached(const UObject* WorldContextObject, UForceFeedbackEffect* ForceFeedbackEffect, USceneComponent* AttachToComponent);


	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "PXGameplayStatics", meta=(WorldContext="WorldContextObject"))
	static bool IsGamepadControlling(const UObject* WorldContextObject);

	// ---- 圆柱环碰撞检测（临时查询：调用时才算、算完即走，无常驻组件/无 Tick）----

	// 世界坐标点是否在圆柱环内（InnerRadius < XY距离 <= OuterRadius，且 |Z-环心Z| <= HalfHeight）
	// InnerRadius >= OuterRadius 时按实心圆盘处理
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "PXGameplayStatics|Fight")
	static bool IsLocationInRing(const FVector& Center, const FVector& Point,
		float InnerRadius, float OuterRadius, float HalfHeight = 150.f, bool bIgnoreHeight = false);

	// 获取圆柱环内所有 Actor：以 Center 为心做 OuterRadius 球体 Overlap 粗筛，
	// 再做环剔除（内半径 + 高度）精筛；CampFilterOwner 实现 IFight_Interface 时按其 GetEnemyCamp 过滤阵营
	// （ActorsToIgnore 需显式传入，与 SphereTraceMulti 风格一致）
	UFUNCTION(BlueprintCallable, Category = "PXGameplayStatics|Fight", meta=(WorldContext="WorldContextObject"))
	static TArray<AActor*> GetActorsInRing(const UObject* WorldContextObject, const FVector& Center,
		float InnerRadius, float OuterRadius, float HalfHeight, bool bIgnoreHeight,
		const TArray<AActor*>& ActorsToIgnore, TEnumAsByte<ECollisionChannel> DetectionChannel = ECC_Pawn,
		AActor* CampFilterOwner = nullptr, bool bDrawDebug = false, float DebugDrawDuration = 3.f);

	
};
