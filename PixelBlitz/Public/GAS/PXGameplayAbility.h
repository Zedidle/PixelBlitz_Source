// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "PXCustomStruct.h"
#include "PXGameplayAbility.generated.h"

class ABasePXCharacter;

/**
 * 
 */
UCLASS()
class PIXELBLITZ_API UPXGameplayAbility : public UGameplayAbility
{
	GENERATED_BODY()

	// 组件派发钩子的唯一授权调用方：UAbilityComponent::DispatchCharacterReadyToStart /
	// DispatchCarriedGoldChanged 需要在类外调用 protected 虚钩子（OnCharacterReadyToStart / OnCarriedGoldChanged）
	friend class UAbilityComponent;
public:
	// 冷却时长（可随等级缩放）
	UPROPERTY(BlueprintReadOnly, EditAnywhere, Category = "Cooldown")
	FScalableFloat CooldownDuration; 

	UPROPERTY(BlueprintReadOnly, EditAnywhere, Category = "Cost")
	TMap<FGameplayTag, FScalableFloat> Cost;

	
	// 技能专属冷却标签
	UPROPERTY(BlueprintReadOnly, EditAnywhere, Category = "Cooldown")
	FGameplayTagContainer CooldownTags; 
	
	UPROPERTY(Transient)
	mutable FGameplayTagContainer TempCooldownTags;

	/** 额外触发时机：天赋授予时（AbilityComponent::InitTalents）会把本 GA 的 AssetTag 注册进这些时机的触发表。
	 *  Talent.csv 的 Timing 列只负责主触发时机；同一天赋需要响应多个事件时在此声明（如"落地加增益/攻击结束消耗增益"）。 */
	UPROPERTY(EditDefaultsOnly, Category = "PXGameplayAbility | Trigger")
	TArray<EAbilityTiming> ExtraTriggerTimings;
	
	UFUNCTION(BlueprintCallable, BlueprintPure, BlueprintNativeEvent, Category = "Cooldown")
	float GetCooldownDuration() const;

	UFUNCTION(BlueprintCallable, BlueprintPure, BlueprintNativeEvent, Category = "Cost")
	float GetCostEP() const;
	
	virtual void ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const override;

	virtual bool CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, OUT FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const override;

	
	virtual const FGameplayTagContainer* GetCooldownTags() const override;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "PXGameplayAbility | GAS")
	APawn* GetPawn() const;


protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual bool ActivatePreCheck();
	UFUNCTION(BlueprintNativeEvent, Category = "PXGameplayAbility | GAS", DisplayName="ActivatePreCheck")
	bool BP_ActivatePreCheck();

protected:
	/** 角色就绪（ReadyToStart）兜底钩子：UAbilityComponent::DispatchCharacterReadyToStart 会对每个已授予 GA 调用。
	 *  默认空实现；需要「开局初始化」的天赋 GA 自行重写（如金币为剑/风按带入金币挂阶梯加成）。
	 *  与 ActivateAbility 的区别：本钩子不走激活流程，仅供开局等非事件触发场景的一次性初始化，
	 *  不需要的天赋（如赏金猎人）不重写即无副作用。 */
	virtual void OnCharacterReadyToStart(ABasePXCharacter* Character) {}

	/** 随身金币变化（扣款/撒币成功）兜底钩子：UAbilityComponent::DispatchCarriedGoldChanged 会对每个已授予 GA 调用。
	 *  默认空实现；需要按携带金币即时重算的天赋 GA 自行重写（如金币为剑/风的阶梯跌档）。
	 *  与 PickGold Timing 的区别：本钩子不走激活流程，不会误触发赏金猎人等其它 PickGold 天赋。 */
	virtual void OnCarriedGoldChanged(ABasePXCharacter* Character) {}
};
