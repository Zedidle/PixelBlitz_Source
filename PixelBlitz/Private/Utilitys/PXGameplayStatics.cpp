// Fill out your copyright notice in the Description page of Project Settings.


#include "Utilitys/PXGameplayStatics.h"

#include "CommonInputSubsystem.h"
#include "CommonUIExtensions.h"
#include "DrawDebugHelpers.h"
#include "Engine/OverlapResult.h"
#include "Interfaces/Fight_Interface.h"
#include "PixelBlitz.h"
#include "Core/PXGameMode.h"
#include "Core/PXGameState.h"
#include "Controller/PXPlayerController.h"
#include "Core/PXSaveGameSubSystemFuncLib.h"
#include "Kismet/GameplayStatics.h"
#include "Player/PXLocalPlayer.h"
#include "Player/PXPlayerState.h"
#include "Settings/PXSettingsShared.h"
#include "Settings/Config/PXCustomSettings.h"
#include "Settings/Config/PXGameDataAsset.h"
#include "Utilitys/DebugFuncLab.h"

class APXPlayerController;

UPXGameInstance* UPXGameplayStatics::GetGameInstance(const UObject* WorldContextObject)
{
	if (UGameInstance* GameInstance = UGameplayStatics::GetGameInstance(WorldContextObject))
	{
		return Cast<UPXGameInstance>(GameInstance);
	}

	return nullptr;
}

APXGameMode* UPXGameplayStatics::GetGameMode(const UObject* WorldContextObject)
{
	if (AGameModeBase* GameMode = UGameplayStatics::GetGameMode(WorldContextObject))
	{
		return Cast<APXGameMode>(GameMode);
	}

	return nullptr;
}

APXGameState* UPXGameplayStatics::GetGameState(const UObject* WorldContextObject)
{
	if (AGameStateBase* GameState = UGameplayStatics::GetGameState(WorldContextObject))
	{
		return Cast<APXGameState>(GameState);
	}

	return nullptr;
}

APXPlayerState* UPXGameplayStatics::GetPlayerState(const UObject* WorldContextObject, int32 PlayerIndex)
{
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(WorldContextObject, PlayerIndex))
	{
		return Cast<APXPlayerState>(PC->PlayerState);
	}

	return nullptr;
}

APXPlayerController* UPXGameplayStatics::GetPlayerController(const UObject* WorldContextObject, int32 PlayerIndex)
{
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(WorldContextObject, PlayerIndex))
	{
		if (APXPlayerController* PxPlayerController = Cast<APXPlayerController>(PC))
		{
			return PxPlayerController;
		}
	}

	return nullptr;
}

ABasePXCharacter* UPXGameplayStatics::GetPlayerCharacter(const UObject* WorldContextObject, int32 PlayerIndex)
{
	if (ACharacter* Character = UGameplayStatics::GetPlayerCharacter(WorldContextObject, PlayerIndex))
	{
		if (ABasePXCharacter* PxCharacter = Cast<ABasePXCharacter>(Character))
		{
			return PxCharacter;
		}
	}

	return nullptr;
}

UPXLocalPlayer* UPXGameplayStatics::GetLocalPlayer(const UObject* WorldContextObject, int32 PlayerIndex)
{
	APXPlayerController* PC = GetPlayerController(WorldContextObject, 0);
	if (PC)
	{
		return Cast<UPXLocalPlayer>(PC->GetLocalPlayer());
	}

	return nullptr;
}

UPXSettingsShared* UPXGameplayStatics::GetSettingsShared(const UObject* WorldContextObject)
{
	UPXLocalPlayer* LP = GetLocalPlayer(WorldContextObject, 0);
	if (LP)
	{
		return LP->GetSharedSettings();
	}

	return nullptr;
}

bool UPXGameplayStatics::IsChosenTalent(const UObject* WorldContextObject, FGameplayTag Tag)
{
	if (UPXBasicBuildSaveGame* SG = UPXSaveGameSubSystemFuncLib::GetBasicBuildData(WorldContextObject))
	{
		return SG->ChosenTalents.Contains(Tag);		
	}
	return false;
}

void UPXGameplayStatics::ChoiceTalent(const UObject* WorldContextObject, FGameplayTag Tag)
{
	if (UPXBasicBuildSaveGame* SG = UPXSaveGameSubSystemFuncLib::GetBasicBuildData(WorldContextObject))
	{
		SG->ChosenTalents.AddUnique(Tag);		
	}
}

void UPXGameplayStatics::UnChoiceTalent(const UObject* WorldContextObject, FGameplayTag Tag)
{
	if (UPXBasicBuildSaveGame* SG = UPXSaveGameSubSystemFuncLib::GetBasicBuildData(WorldContextObject))
	{
		SG->ChosenTalents.Remove(Tag);
	}
}

FLinearColor UPXGameplayStatics::GetAbilityQualityColor(EAbilityQuality Quality)
{
	// 纯取配置，不需要 WorldContext；配置链与 PXGameMode 一致：Settings → GameDataAsset.LoadSynchronous
	if (const UPXGameDataAsset* GameData = GetDefault<UPXCustomSettings>()->GameDataAsset.LoadSynchronous())
	{
		if (const FLinearColor* Found = GameData->AbilityQualityColors.Find(Quality))
		{
			return *Found;
		}
		UE_LOG(LogTemp, Warning, TEXT("[PXGameplayStatics] AbilityQualityColors 缺少品阶 %d 的配置项，返回白色兜底"), (int32)Quality);
	}
	return FLinearColor::White;
}

int32 UPXGameplayStatics::GetAbilityLevel(const FGameplayTag& AbilityTag)
{
	// 与 AbilityComponent 里设置 Skill->SetLevel 的解析口径一致：按 ".Level" 拆分，尾部数字即等级
	FString Parent;
	FString Level;
	if (!AbilityTag.ToString().Split(TEXT(".Level"), &Parent, &Level))
	{
		return 1;
	}
	return FCString::Atoi(*Level);
}

void UPXGameplayStatics::SpawnForceFeedbackAttached(const UObject* WorldContextObject, UForceFeedbackEffect* ForceFeedbackEffect, USceneComponent* AttachToComponent)
{
	if (!IsGamepadControlling(WorldContextObject)) return;

	bool bForceFeedBack =  GetDefault<UPXSettingsShared>()->GetForceFeedbackEnabled();

	UDebugFuncLab::ScreenMessage(FString::Printf(TEXT("bForceFeedBack: %s"), bForceFeedBack ? TEXT("ForceFeedBack Open") : TEXT("ForceFeedBack Close")));
	if (bForceFeedBack)
	{
		UGameplayStatics::SpawnForceFeedbackAttached(ForceFeedbackEffect, AttachToComponent);
	}
}

bool UPXGameplayStatics::IsGamepadControlling(const UObject* WorldContextObject)
{
	APXPlayerController* PXPlayerController = GetPlayerController(WorldContextObject);
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN_VAL(PXPlayerController, false)
	if(!PXPlayerController->IsLocalController()) return false;

	const UCommonInputSubsystem* InputSubsystem = UCommonInputSubsystem::Get(PXPlayerController->GetLocalPlayer());
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN_VAL(PXPlayerController, false)

	return InputSubsystem->GetCurrentInputType() == ECommonInputType::Gamepad;
}

// ---- 圆柱环碰撞检测（临时查询）----

bool UPXGameplayStatics::IsLocationInRing(const FVector& Center, const FVector& Point,
	float InnerRadius, float OuterRadius, float HalfHeight, bool bIgnoreHeight)
{
	// XY 平面环判定（DistXY 自动忽略 Z）
	const float DistXY = FVector::DistXY(Center, Point);
	const float Inner = (InnerRadius >= OuterRadius) ? 0.f : InnerRadius;
	if (DistXY <= Inner || DistXY > OuterRadius)
	{
		return false;
	}

	// 高度判定
	if (!bIgnoreHeight && FMath::Abs(Point.Z - Center.Z) > HalfHeight)
	{
		return false;
	}

	return true;
}

TArray<AActor*> UPXGameplayStatics::GetActorsInRing(const UObject* WorldContextObject, const FVector& Center,
	float InnerRadius, float OuterRadius, float HalfHeight, bool bIgnoreHeight,
	const TArray<AActor*>& ActorsToIgnore, TEnumAsByte<ECollisionChannel> DetectionChannel,
	AActor* CampFilterOwner, bool bDrawDebug, float DebugDrawDuration)
{
	TArray<AActor*> OutActors;
	UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull);
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN_VAL(World, OutActors)

	// 粗筛：外半径球体 Overlap
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams QueryParams(TEXT("GetActorsInRing"), false);
	QueryParams.AddIgnoredActors(ActorsToIgnore);
	if (CampFilterOwner)
	{
		QueryParams.AddIgnoredActor(CampFilterOwner);
	}

	World->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity,
		FCollisionObjectQueryParams(DetectionChannel), FCollisionShape::MakeSphere(OuterRadius), QueryParams);

	// 精筛：环剔除（内半径 + 高度）+ 阵营（同 FightComponent 规则）
	FGameplayTagContainer EnemyTags;
	if (CampFilterOwner && CampFilterOwner->Implements<UFight_Interface>())
	{
		EnemyTags = IFight_Interface::Execute_GetEnemyCamp(CampFilterOwner);
	}

	TSet<AActor*> UniqueActors;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* HitActor = Overlap.GetActor();
		if (!HitActor || UniqueActors.Contains(HitActor) || !IsLocationInRing(Center, HitActor->GetActorLocation(), InnerRadius, OuterRadius, HalfHeight, bIgnoreHeight))
		{
			continue;
		}

		if (!EnemyTags.IsEmpty())
		{
			if (!HitActor->Implements<UFight_Interface>() ||
				!IFight_Interface::Execute_GetOwnCamp(HitActor).HasAny(EnemyTags))
			{
				continue;
			}
		}

		UniqueActors.Add(HitActor);
		OutActors.Add(HitActor);
	}

	if (bDrawDebug)
	{
		// 外圈（红）+ 内圈（黄）+ 上下双圈标圆柱高度
		const FVector Top = Center + FVector(0.f, 0.f, HalfHeight);
		const FVector Bottom = Center - FVector(0.f, 0.f, HalfHeight);
		const float Inner = (InnerRadius >= OuterRadius) ? 0.f : InnerRadius;
		DrawDebugCircle(World, Center, OuterRadius, 32, FColor::Red, false, DebugDrawDuration, 0, 2.f, FVector(0, 1, 0), FVector(1, 0, 0), false);
		DrawDebugCircle(World, Top, OuterRadius, 32, FColor::Red, false, DebugDrawDuration, 0, 2.f, FVector(0, 1, 0), FVector(1, 0, 0), false);
		DrawDebugCircle(World, Bottom, OuterRadius, 32, FColor::Red, false, DebugDrawDuration, 0, 2.f, FVector(0, 1, 0), FVector(1, 0, 0), false);
		if (Inner > 0.f)
		{
			DrawDebugCircle(World, Center, Inner, 32, FColor::Yellow, false, DebugDrawDuration, 0, 2.f, FVector(0, 1, 0), FVector(1, 0, 0), false);
			DrawDebugCircle(World, Top, Inner, 32, FColor::Yellow, false, DebugDrawDuration, 0, 2.f, FVector(0, 1, 0), FVector(1, 0, 0), false);
			DrawDebugCircle(World, Bottom, Inner, 32, FColor::Yellow, false, DebugDrawDuration, 0, 2.f, FVector(0, 1, 0), FVector(1, 0, 0), false);
		}
		// 柱壁竖线：每 90° 一根（0/90/180/270）
		for (int32 i = 0; i < 4; ++i)
		{
			const float AngleRad = FMath::DegreesToRadians(90.f * i);
			const FVector DirXY(FMath::Cos(AngleRad), FMath::Sin(AngleRad), 0.f);
			DrawDebugLine(World, Bottom + DirXY * OuterRadius, Top + DirXY * OuterRadius, FColor::Green, false, DebugDrawDuration, 0, 2.f);
		}
	}

	return OutActors;
}

