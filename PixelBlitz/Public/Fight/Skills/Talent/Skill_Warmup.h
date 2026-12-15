// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Fight/Skills/BaseSkill.h"
#include "Skill_Warmup.generated.h"

UCLASS()
class PIXELBLITZ_API ASkill_Warmup : public ABaseSkill
{
	GENERATED_BODY()

	// 热身
	int WarmUP_Power = 0;
	int WarmUP_MoveDistance = 0;
	FVector OwnerPreLocation;

	// 本实例定时器名（按 Owner/自身唯一化），BeginPlay 设置、EndPlay 用同一键取消
	FName WarmUpTimerName;

public:
	// Sets default values for this actor's properties
	ASkill_Warmup();

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

public:
	// Called every frame
	virtual void Tick(float DeltaTime) override;

	virtual bool OnAttackFinish() override;
	virtual bool OnAttackSkillEnd() override;

	void MoveWarmingUP();
};
