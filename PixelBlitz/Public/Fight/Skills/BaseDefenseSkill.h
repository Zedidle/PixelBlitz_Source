// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "NiagaraComponent.h"
#include "Fight/Skills/BaseSkill.h"
#include "BaseDefenseSkill.generated.h"

UCLASS()
class PIXELBLITZ_API UDefenseSkillDataAsset : public UDataAsset
{
	GENERATED_BODY()

public:

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DefenseSkill")
	FGameplayTag AbilityTag;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DefenseSkill")
	int Priority = 1;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DefenseSkill")
	float DamageRemPercent = 1.0f;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DefenseSkill")
	UNiagaraSystem* NS_OnEffect;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DefenseSkill")
	USoundCue* SC_OnEffect;
};


UCLASS()
class PIXELBLITZ_API ABaseDefenseSkill : public ABaseSkill
{
	GENERATED_BODY()


	
public:
	virtual void BeginPlay() override;

	UPROPERTY(BlueprintReadOnly, EditDefaultsOnly, Category = "DefenseSkill")
	UDefenseSkillDataAsset* DataAsset;


	/**
	 * 盾实际触发（拦截了本次伤害，OnBeAttacked 返回 true）后，框架把本盾输出的 OutDamage
	 * 乘以本比例折算后传递给下一盾；四舍五入后剩余 <= 1 即终止传递。
	 * 默认读 DataAsset->DamageRemPercent（无 DataAsset 时返回 1.0 = 原样放行）。
	 * 伤害公式已在 OutDamage 内精确自管的盾（金币盾/金币替身）覆写为 1.0，避免被二次折算。
	 */
	virtual float GetDamageRemPercent() const;
	
	// 技能自身的防御 Box碰撞触发
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "DefenseSkill")
	void OnDefenseEffect(AActor* Actor);
	
};
