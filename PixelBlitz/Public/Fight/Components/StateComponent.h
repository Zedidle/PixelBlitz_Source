// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTags.h"
#include "StateComponent.generated.h"


class UPXASComponent;

UENUM(BlueprintType)
enum class EStatChange : uint8
{
	Increase UMETA(DisplayName = "Increase"),
	Decrease UMETA(DisplayName = "Decrease"),
	Reset    UMETA(DisplayName = "Reset")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FOnHPChangedSignature, 
	int32,                 
	OldValue,               
	int32,                     
	NewValue                   
);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FOnMaxHPChanged,
	int32,
	OldValue,
	int32,
	NewValue
);


UCLASS(BlueprintType, ClassGroup=(Custom), meta=(BlueprintSpawnableComponent) )
class UStateComponent : public UActorComponent
{
	GENERATED_BODY()

	bool bOwnerIsPlayer;

	UPROPERTY()
	UPXASComponent* CachedASC;

	float HPRecoverInterval = 5;
	float EPRecoverInterval = 2;

	void InitRepelResistanceFromASC();
	
public:

	/** 从 Owner 重新解析 ASC（幂等，已解析成功则直接返回）。 */
	UFUNCTION(BlueprintCallable, Category = "StateComponent")
	void RefreshASC();

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "StateComponent")
	bool HasASC() const { return CachedASC != nullptr; }
	
	UPROPERTY(BlueprintReadWrite, Category = "StateComponent")
	bool DieByFalling = false;

	// 本次扣血的真实伤害值（DecreaseHP 在把 HP floor 到 0 之前记录，经 OnBeAttacked/护甲/防御修正后的最终伤害）。
	// 属性层只能看到 floor 后的减量，超额伤害信息在此保留；非致命伤自动清零。
	// （金币替身 v1 曾在 OnHPChanged 读它算缺口后清零；v2 已迁移为盾类技能在盾链内拦截，伤害在入 HP 前就被改写，
	// 致命不会发生 → 本字段自动归 0，现无消费者，仅作调试观察用。）
	int PendingLethalDamage = 0;
	
	// 受到伤害后的一段时候才会触发无敌帧，支持短时间内的连击，后续考虑拉长并多段连击，攻击命中后会续时
	float OnHurtInvulnerableDelay = 0.15;  
	float InvulnerableDuration = 0.5; // 无敌帧时间

	bool bFlashing = false; // 是否在受伤闪烁

	UPROPERTY(BlueprintReadWrite, Category = "StateComponent")
	FVector RepelResistance = FVector(10, 10, 10); // 各个方向的击退抵抗

	float KnockBackMultiplier = 1.f; // 受力缩放
	float MinPowerRepelForceValue = 300.f; // 强效击退触发的阈值
	
	int CalAcceptDamage(int InDamage, AActor* Maker);
	void OnHurtInvulnerable();
	
	FVector CalRepel(FVector& IncomeRepel, const AActor* Instigator) const;
	
	UPROPERTY(BlueprintAssignable, Category = "StateComponent|Health")
	FOnHPChangedSignature OnHPChanged;
	
	// Sets default values for this component's properties
	UStateComponent();
	
	UPROPERTY(BlueprintReadOnly)
	bool bInvulnerable = false; // 是否处于无敌帧

	UFUNCTION(BlueprintCallable, Category="StateComponent")
	void InvulnerableForDuration(float duration);

	UFUNCTION(BlueprintCallable, Category="StateComponent")
	void FlashForDuration(float Duration = 0.4f, float FlashRate = 0.1f, FLinearColor FlashColor = FLinearColor(0.9, 0.1, 0.1, 0.6)) ;

	
	UFUNCTION(BlueprintCallable, Category="StateComponent")
	virtual void SetInvulnerable(const bool v);

	UFUNCTION(BlueprintCallable, Category="StateComponent")
	virtual void SetHP(const int32 value);
	
protected:
	// Called when the game starts
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION()
	void Event_OnHPChanged(int OldValue, int NewValue);

public:	
	// Called every frame
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "StateComponent")
	int GetHP();
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "StateComponent")
	int GetMaxHP();
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "StateComponent")
	float GetHPPercent();
	
	UFUNCTION(BlueprintCallable, Category="StateComponent")
	virtual void DecreaseHP(int Damage, AActor* Maker, const FVector KnockbackForce = FVector(50), bool bForce = false);

	UFUNCTION(BlueprintCallable, Category="StateComponent")
	virtual void IncreaseHP(int32 value, AActor* Instigator);
	
	UFUNCTION(BlueprintCallable, Category="StateComponent | Movement")
	void KnockBack(FVector Repel, AActor* Maker);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category="StateComponent")
	float CalHurtDuration(int32 ChangedHP);
	
	int32 CalEPCustomInFact(int32 Amount);
	
	UFUNCTION(BlueprintCallable, Category="StateComponent")
	bool DecreaseEP(int32 Amount);

	UFUNCTION(BlueprintCallable, Category="StateComponent")
	void IncreaseEP(int32 Amount);

	UFUNCTION(BlueprintCallable, Category="StateComponent")
	void SetEP(int32 NewValue);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category="StateComponent")
	int32 GetCurrentEP();

	UFUNCTION(BlueprintCallable, BlueprintPure, Category="StateComponent")
	int32 GetMaxEP();

	UFUNCTION(BlueprintCallable, Category="StateComponent")
	void SetMaxEP(int32 NewValue);
	
	UFUNCTION(BlueprintCallable, BlueprintPure, Category="StateComponent")
	bool IsEPEnough(int32 Cost, bool bNeedTip = false);
};
