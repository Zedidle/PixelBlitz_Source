// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Character/BasePXCharacter.h"
#include "Enemy/BaseEnemy.h"
#include "Enemy/EnemySpawner.h"
#include "Platform/BasePlatform.h"
#include "Settings/PXSettingsShared.h"
#include "UI/Platform/PlatformFightCountWidget.h"
#include "Utilitys/PXGameplayStatics.h"
#include "PlatformFight.generated.h"


UCLASS()
class PIXELBLITZ_API APlatformFight : public ABasePlatform
{
	GENERATED_BODY()

	// 怪物死完了
	bool EnemiesClearEnd = false;
	
	float HorizontalInvert = 1;
	
	
	float InRangeA = 0.0f;
	float OutRangeB = -0.36f;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, meta = (AllowPrivateAccess = true))
	float FightCameraOffsetFactor = 0.6f;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, meta = (AllowPrivateAccess = true))
	float ViewRotateFactor = 0.15f;

	// 玩家在怪物未清空时逃出战斗区受到的伤害（0 = 不扣血）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0", AllowPrivateAccess = true))
	int EscapeDamage = 10;
	
	FGameplayMessageListenerHandle ListenerHandle_OnEnemyDie;
	
public:

	UPROPERTY(BlueprintReadWrite)
	ABasePXCharacter* PXCharacter;

	UPROPERTY(BlueprintReadOnly)
	TArray<ABaseEnemy*> Enemies;

	UPROPERTY(BlueprintReadWrite, EditAnywhere)
	TArray<AEnemySpawner*> EnemySpawners;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	
	virtual void Tick(float DeltaTime) override;

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
	void RegisterEnemies();
	
	UFUNCTION(BlueprintNativeEvent)
	void OnEnemyDie(FGameplayTag Channel, const FEnemyMessage& Message);

	// 战斗结束，触发条件之一：玩家死亡 || 玩家逃出 || 怪物清空
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent)
	void FightEnd();

	
	UPROPERTY(BlueprintReadOnly)
	UPlatformFightCountWidget* PlatformFightCountWidget;
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite)
	TSubclassOf<UPlatformFightCountWidget> PlatformFightCountWidgetClass;

	UFUNCTION(BlueprintCallable)
	void ShowCountWidget();
	UFUNCTION(BlueprintCallable)
	void HideCountWidget();

	// 玩家当前是否处于本战斗区内（怪物接敌门控使用）
	UFUNCTION(BlueprintPure, Category = "Fight")
	bool IsPlayerInside() const;
	
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent)
	bool ActivateFight(bool bActivate);

	virtual void NotifyActorBeginOverlap(AActor* OtherActor) override;
	virtual void NotifyActorEndOverlap(AActor* OtherActor) override;

	UFUNCTION(BlueprintNativeEvent)
	void OnPlayerIn();
	UFUNCTION(BlueprintNativeEvent)
	void OnPlayerOut();
};

inline void APlatformFight::OnPlayerOut_Implementation()
{
}

inline void APlatformFight::OnPlayerIn_Implementation()
{
	if (UPXGameplayStatics::IsGamepadControlling(GetWorld()))
	{
		HorizontalInvert = GetDefault<UPXSettingsShared>()->GetInvertHorizontalAxis_Gamepad() ? -1 : 1;
	}
	else
	{
		HorizontalInvert = GetDefault<UPXSettingsShared>()->GetViewPointSensitivityYaw_Mouse() ? -1 : 1;
	}
}
