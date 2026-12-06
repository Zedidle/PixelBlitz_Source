// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Character/BasePXCharacter.h"
#include "Components/ActorComponent.h"
#include "GAS/PXASComponent.h"
#include "Interfaces/Fight_Interface.h"
#include "PixelBlitz/PixelBlitz.h"
#include "UI/QTE/ArrowLineWidget.h"
#include "UI/QTE/KeyPressCountDownWidget.h"
#include "PXCustomStruct.h"
#include "AbilityComponent.generated.h"


class ABaseDefenseSkill;
class ABasePXCharacter;
class ABaseEnemy;
class UInputAction;

UCLASS( ClassGroup=(Custom), meta=(BlueprintSpawnableComponent) )
class PIXELBLITZ_API UAbilityComponent : public UActorComponent, public IFight_Interface
{
	GENERATED_BODY()

	// 黄金品阶技能刷出的概率
	float GoldenRadio = 0.25;
	// 传说品阶技能刷出的概率
	float LegendRadio = 0.1;

	// 后续看如何扩展为怪物，角色通用
	UPROPERTY()
	ABasePXCharacter* PXCharacter;

	UPROPERTY()
	UKeyPressCountDownWidget* KeyPressCountDownWidget;

	UPROPERTY()
	UArrowLineWidget* ArrowLineWidget;
	

	// 当前可选的技能库
	UPROPERTY()
	TMap<FGameplayTag, FAbility> AbilitiesCanChoice;
	// 正在显示让选的技能（三个）
	UPROPERTY()
	TArray<FGameplayTag> AbilitiesShowing;

	bool TalentLoaded = false;

	
	UPROPERTY()
	TArray<ABaseDefenseSkill*> DefenseSkills;

	UPROPERTY()
	TMap<EAbilityTiming, FGameplayTagArray> AbilitiesTiming;

	// Skills attached to and owned by this character for the whole run. These are
	// event listeners / passive handlers, not pooled transient world skills.
	UPROPERTY()
	TArray<TWeakObjectPtr<ABaseSkill>> SkillsHolding;


public:
	// 最近一次触发的事件时机。ActivateAbilityByTiming 为同步派发，GA 在 ActivateAbility 内
	// 读取此字段即可区分自己被哪个事件激活（同一天赋多个触发事件时只需一个 GA）
	UPROPERTY(BlueprintReadOnly)
	EAbilityTiming LastActivatedTiming = EAbilityTiming::None;

	UFUNCTION(BlueprintPure)
	EAbilityTiming GetLastActivatedTiming() const { return LastActivatedTiming; }

	// Sets default values for this component's properties
	UAbilityComponent();
	
	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<UKeyPressCountDownWidget> KeyPressCountdownWidgetClass;
	
	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<UArrowLineWidget> ArrowLineWidgetClass;

	UPROPERTY()
	FEffectGameplayTags AbilityExtendData;

	UPROPERTY()
	TMap<FGameplayTag, FAttributeEffectArray> AbilityAttributeEffects;
	
	UPROPERTY(BlueprintReadOnly)
	AActor* HurtMaker;
	UPROPERTY(BlueprintReadOnly)
	int AcceptDamage;

	
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FGameplayTag> AbilitiesDefaultOwn;
	

	UFUNCTION(BlueprintCallable)
	FGameplayTagContainer CreateGameplayTagContainer(FName TagName, bool WithChildren = false);

	
protected:
	// Called when the game starts
	virtual void BeginPlay() override;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	
	UPROPERTY()
	UPXASComponent* CachedASC;

	
public:	
	// Called every frame
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// 开局初始化角色当前可以选择的技能
	UFUNCTION(BlueprintCallable)
	void RefreshAbilitiesCanChoice();

	UFUNCTION()
	void InitTalents();
	
	UFUNCTION()
	void InitAbilities();

	// Spawns a character-owned skill instance and attaches it to the current
	// character. This is intentionally separate from SkillManager's pooled skill flow.
	UFUNCTION()
	ABaseSkill* SpawnOwnedSkill(TSubclassOf<ABaseSkill> SkillClass, const FTransform& SpawnTransform = FTransform());

	UFUNCTION()
	void RegisterDefenseSkill(ABaseDefenseSkill* Skill);

	UFUNCTION()
	void RemoveDefenseSkill(const FGameplayTag& Tag);
	
	UFUNCTION(BlueprintPure, Blueprintable)
	FAbility GetAbilityToLearn();

	UFUNCTION(BlueprintCallable)
	void LearnAbility(const FGameplayTag& AbilityTag);
	
	UFUNCTION(BlueprintCallable)
	void LoadAbilities();

	// 角色就绪（ReadyToStart）时统一派发：遍历已授予 GA 调用 OnCharacterReadyToStart 虚函数。
	// 需要「开局兜底」的天赋 GA 自行重写（如金币为剑/风的带入金币阶梯检查）；
	// 触发点归组件、知识归 GA，ABasePXCharacter 不感知任何具体天赋。
	UFUNCTION()
	void DispatchCharacterReadyToStart();

	// 随身金币变化（TrySpendGold 扣款/撒币成功）时统一派发：遍历已授予 GA 调用 OnCarriedGoldChanged 虚函数。
	// 需要「扣款/撒币即时重算」的天赋 GA 自行重写（如金币为剑/风的阶梯跌档）；
	// 触发点归组件、知识归 GA，经济函数库不感知任何具体天赋。
	UFUNCTION()
	void DispatchCarriedGoldChanged();

	UFUNCTION(BlueprintCallable, BlueprintPure)
	bool HasChosenAbility(const FGameplayTag& AbilityTag);

	UFUNCTION(BlueprintCallable, BlueprintPure)
	bool CanLearnAbility(const FAbility& Ability);

	UFUNCTION(BlueprintCallable)
	void OnItemRefresh(const FGameplayTag& NewTag, const FGameplayTag& PreShowingAbility, int& RemRefreshPoints);

	
	UFUNCTION(BlueprintCallable)
	bool ChoiceAbility(const FGameplayTag& Tag, int& RemSkillPoints);

	

	UFUNCTION()
	void OnLanding();// 后续可能会补充参数

	UFUNCTION()
	void OnCrossPlatformLanding();

	UFUNCTION()
	void OnSkillStart();// 后续可能会补充参数

	// 专门处理实时变化的攻击附加
	UFUNCTION(BlueprintCallable, BlueprintPure)
	int GetAttackDamagePlusRealtime();

	UFUNCTION()
	void OnAttackStart(EAttackType Type, FVector Direction);
	
	UFUNCTION()
	void OnAttackSkillStart();
	
	UFUNCTION()
	void OnAttackSkillEnd();
	
	UFUNCTION()
	void OnSkillEndTrigger();
	
	UFUNCTION()
	void OnKillEnemy(); // 后续可能会补充参数

	UFUNCTION(BlueprintCallable)
	void OnBuffCalDamage();
	
	UFUNCTION(BlueprintCallable)
	void OnDying(int& RemReviveTimes);
	
	UFUNCTION()
	void ActivateAbilityByTiming(EAbilityTiming Timing);

	// 技能结束后的 0.3s 内，处于可触发 SkillEndTrigger 的状态（燕返等连段技）
	UPROPERTY(BlueprintReadOnly, Category = "Ability | SkillEndTrigger")
	bool bSkillEndTriggerWindowOpen = false;
	
	UFUNCTION(BlueprintCosmetic, BlueprintCallable)
	void CreateQTE(float _SustainTime = 1.5f, float _Scale = 1.0f);
	
	void RemoveQTE();

	UFUNCTION(BlueprintCallable)
	void OnInteract(bool& Keep);

	UFUNCTION(BlueprintCallable)
	void OnHurtInstigatorDead(FGameplayTag Channel, const FEnemyMessage& Message);

#pragma region Massage
	
	FGameplayMessageListenerHandle ListenerHandle_OnEnemyDie;
	
#pragma endregion
	
	UFUNCTION()
	void ListenHurtInstigatorDead();

	UFUNCTION()
	FGameplayAbilitySpecHandle GetGameplayAbilityWithTag(const FGameplayTag& Tag);

	FGameplayAbilitySpec* GetAbilitySpec(FName TagName);

	UFUNCTION(BlueprintCallable)
	bool HasExtendData(FGameplayTag Tag);
	
	UFUNCTION(BlueprintCallable)
	bool FindExtendData(FGameplayTag Tag, float& Result);

	UFUNCTION(BlueprintCallable)
	bool FindAttributeEffects(FGameplayTag Tag, FAttributeEffectArray& Result);

	UFUNCTION(BlueprintCallable)
	void ApplyAttributeEffects(FGameplayTag Tag);
	
	
#pragma region IFight_Interface
	virtual bool GetIsAttacking() override;
	virtual bool GetIsDefending() override;
	virtual void OnAttackHit_Implementation(AActor* Receiver) override;
	virtual void OnSkillHit_Implementation() override;
	virtual void OnBeAttacked_Implementation(AActor* Maker, int InDamage, int& OutDamage, bool bForce) override;
	virtual void OnBeAttacked_Invulnerable_Implementation() override;
	virtual void OnAttackEffect_Implementation() override;
	virtual void OnAttackWeakPoint_Implementation(AActor* Receiver) override;
	virtual void OnPickGold_Implementation() override;
	virtual void OnSkillEffectEnd_Implementation() override;
	virtual void OnAttackEffectEnd_Implementation() override;
#pragma endregion


	
};

inline FGameplayAbilitySpec* UAbilityComponent::GetAbilitySpec(FName TagName)
{
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN_VAL(CachedASC, nullptr)
	
	const FGameplayAbilitySpecHandle AbilitySpecHandle = GetGameplayAbilityWithTag(FGameplayTag::RequestGameplayTag(TagName));
	if (!AbilitySpecHandle.IsValid()) return nullptr;

	return CachedASC->FindAbilitySpecFromHandle(AbilitySpecHandle);
}

