// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "GameplayTagContainer.h"
#include "NiagaraComponent.h"
#include "TimerManager.h"
#include "Fight/Skills/BaseSkill.h"
#include "BaseDefenseSkill.generated.h"

class UBoxComponent;
class UNiagaraSystem;
class UPrimitiveComponent;
class USoundCue;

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

	// 护盾「可被攻击触发（Effective）」状态时常驻的 Niagara，由 C++ 基类生成/显隐/激活：
	// 触发进入 CD 后隐藏，CD 结束重新点亮。未配置时回退复用技能上已有的 NiagaraComponent。
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DefenseSkill")
	UNiagaraSystem* NiagaraOnActive;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DefenseSkill")
	UNiagaraSystem* NS_OnEffect;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DefenseSkill")
	USoundCue* SC_OnEffect;

	// 防御 Box 两次特效触发的最小间隔（秒），对应旧 BP 的 Effect Span / BeginTime 时间窗；
	// 0 = 不做节流，每次合法 Overlap 都触发。
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DefenseSkill")
	float EffectSpan = 1.0f;
};


UCLASS()
class PIXELBLITZ_API ABaseDefenseSkill : public ABaseSkill
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(BlueprintReadOnly, EditDefaultsOnly, Category = "DefenseSkill")
	UDefenseSkillDataAsset* DataAsset;

	/**
	 * 盾链入口。CD 中（!bEffective）直接放行、不派发 BP_OnBeAttacked；
	 * 可触发时转交 ABaseSkill::OnBeAttacked（ActivateTiming 闸门 + BP_OnBeAttacked），
	 * BP 确认本次触发（返回 true）后消费护盾并进入 CD。
	 *
	 * 内部自管伤害公式、不需要 CD 的盾（金币盾/金币替身）覆写本函数且不调 Super，
	 * 状态机不会落到它们身上。
	 */
	virtual bool OnBeAttacked(AActor* Maker, int InDamage, int& OutDamage) override;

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

protected:
	// 护盾是否处于「可被攻击触发」状态；触发后置 false，CD 结束由 MakeEffective 重新置 true
	UPROPERTY(BlueprintReadOnly, Category = "DefenseSkill")
	bool bEffective = true;

	// CD 刷新计时器（BeginPlay 生成、触发时 Clear 重设、EndPlay 清理）
	FTimerHandle EffectiveTimer;

	UPROPERTY()
	TObjectPtr<UNiagaraComponent> ActiveNiagaraComponent;

	// 上次防御特效触发的世界时间，配合 DataAsset->EffectSpan 做节流
	double LastDefenseEffectTime = -1.e30;

	// BeginPlay 一次性创建/确定 Niagara 组件来源（挂技能 Actor 自身，随其销毁）；
	// SetEffective 只做显隐/激活，不再查找或重复 Spawn
	void EnsureNiagaraOnActive();

	// 绑定技能 BP 组件面板里的 Box 的 Overlap（不新建组件，避免与 BP 组件重复）
	void BindDefenseBoxOverlap();

	// 替代旧 B_BaseDefenseSkill 的 On Component Begin Overlap 图：
	// Cast To BaseSkill → 取技能 Owner 做 CanDamageEffect 阵营过滤 → EffectSpan 时间窗 → OnDefenseEffect
	UFUNCTION()
	void OnDefenseBoxBeginOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);

	// 点亮/熄灭：BuffOnWidget 图标显示或移除 + 常驻 Niagara 显隐/激活
	void SetEffective(bool bNewEffective);

	// 触发后消费：熄灭 + 读 CD Tag（硬规定 AbilityTag + ".CD"）并起计时器
	void ConsumeEffective();

	// CD 结束回调：重新点亮
	void MakeEffective();
};
