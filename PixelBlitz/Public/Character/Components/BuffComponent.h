// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UI/Buff/BuffStateWidget.h"
#include "PXCustomStruct.h"
#include "GameplayEffect.h"
#include "NiagaraComponent.h"
#include "Character/BasePXCharacter.h"
#include "GAS/AttributeSet/PXAttributeSet.h"
#include "BuffComponent.generated.h"

class UPXASComponent;
// 针对PXAttributeSet设定的
USTRUCT(BlueprintType)
struct FAttributeEffectData
{
	GENERATED_BODY()

	TMap<FGameplayTag, FAttributeEffect> Tag2BuffEffect;

	float Percent;
	float Value;
	
	void AddBuffEffect(const FGameplayTag& Tag, const FAttributeEffect& Effect)
	{
		FAttributeEffect& E = const_cast<FAttributeEffect&>(Effect);
		
		if (FAttributeEffect* PreEffect = Tag2BuffEffect.Find(Tag))
		{
			Percent -= PreEffect->EffectedPercent;
			Value -= PreEffect->EffectedValue;
			
			E.EffectedPercent += PreEffect->EffectedPercent;
			E.EffectedValue += PreEffect->EffectedValue;
			E.EffectedDuration += PreEffect->GetRemainingTime();
		}
		E.CalculateEndTime();
		
		Tag2BuffEffect.Add(Tag, Effect);
		
		Percent += E.EffectedPercent;
		Value += E.EffectedValue;
	}
	
	void SetBuffEffect(const FGameplayTag& Tag, const FAttributeEffect& Effect)
	{
		if (FAttributeEffect* PreEffect = Tag2BuffEffect.Find(Tag))
		{
			Percent -= PreEffect->EffectedPercent;
			Value -= PreEffect->EffectedValue;
		}
		
		FAttributeEffect& E = const_cast<FAttributeEffect&>(Effect);
		E.CalculateEndTime();
		
		Tag2BuffEffect.Add(Tag, Effect);
		
		Percent += Effect.EffectedPercent;
		Value += Effect.EffectedValue;
	}

	void RemoveBuffEffect(const FGameplayTag& Tag)
	{
		if (FAttributeEffect* Effect = Tag2BuffEffect.Find(Tag))
		{
			Percent -= Effect->EffectedPercent;
			Value -= Effect->EffectedValue;
			Tag2BuffEffect.Remove(Tag);
		}
	}
};

// 当前生效 BUFF 的显示信息（暂停界面 BUFF 列等查询用）
USTRUCT(BlueprintType)
struct FBuffDisplayInfo
{
	GENERATED_BODY()

	FBuffDisplayInfo() = default;
	FBuffDisplayInfo(const FGameplayTag& InTag, const FString& InBuffName, const FLinearColor& InColor, bool bInPermanent, const FText& InBuffDesc = FText(), bool bInDisplayInfinite = false)
		: Tag(InTag), BuffName(FText::FromString(InBuffName)), Color(InColor), bPermanent(bInPermanent), BuffDesc(InBuffDesc), bDisplayInfinite(bInDisplayInfinite)
	{
	}

	UPROPERTY(BlueprintReadOnly, Category="Buff")
	FGameplayTag Tag;

	UPROPERTY(BlueprintReadOnly, Category="Buff")
	FText BuffName;

	// BuffOnWidget 表的专用简洁描述
	UPROPERTY(BlueprintReadOnly, Category="Buff")
	FText BuffDesc;

	UPROPERTY(BlueprintReadOnly, Category="Buff")
	FLinearColor Color = FLinearColor::White;

	// 剩余时长显示文本（GetActiveBuffInfos 格式化）：永久 / >900s → ∞；有剩余秒数 → 整数秒；纯展示型(取不到) → 留空
	UPROPERTY(BlueprintReadOnly, Category="Buff")
	FText RemainText;

	// ---- 内部计算用，蓝图不可见 ----
	bool bPermanent = false;
	bool bDisplayInfinite = false;
	float InternalRemainingTime = -1.f;
};

class UDataTableSettings;

UCLASS( ClassGroup=(Custom), meta=(BlueprintSpawnableComponent) )
class PIXELBLITZ_API UBuffComponent : public UActorComponent
{
	GENERATED_BODY()

	UPROPERTY()
	ACharacter* Owner;

	// Buff所影响的属性列表，这里没有的Key，AttributeEffects 则没影响
	TMap<FGameplayTag, TArray<EPXAttribute>> Tag2AttributeEnums;
	// 属性中被不同Buff的影响值
	TMap<EPXAttribute, FAttributeEffectData> AttributeEffects;
	

	// 配置针对每个属性的增减益状态效果
	UPROPERTY()
	TMap<EPXAttribute, TObjectPtr<UNiagaraComponent>> AttributeEnum2Niagara;

	// 当前显示中的 BUFF 注册表（AddBuffOnWidget/RemoveBuffOnWidget 维护；与 HUD widget 是否存在无关）
	TMap<FGameplayTag, FBuffDisplayInfo> ActiveBuffInfos;
	
public:	
	// Sets default values for this component's properties
	UBuffComponent();

	virtual void DestroyComponent(bool bPromoteChildren = false) override;

	UFUNCTION()
	void InitData();
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite)
	TSubclassOf<UBuffStateWidget> BuffStateWidgetClass;
	UPROPERTY()
	UBuffStateWidget* BuffStateWidget = nullptr;

	FName TimerName_CheckBuffEnd;
	UFUNCTION()
	void CheckBuffExpire();

protected:
	// Called when the game starts
	virtual void BeginPlay() override;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY()
	UPXASComponent* CachedASC;

	
public:	
	// Called every frame
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	
	UFUNCTION(BlueprintCallable, BlueprintPure)
	bool BuffExist(FGameplayTag Tag) const;

	// 查询某 Tag 当前登记在某属性上的效果；未登记返回全零效果。
	// 金币为剑/风这类「按持有量动态刷新」的增益用它做变更检测，避免每次拾币 RemoveBuff→Add 造成图标闪烁
	FAttributeEffect GetAttributeEffectByTag(const FGameplayTag& Tag, EPXAttribute Attribute) const;

	// 暂停界面 BUFF 列查询：返回当前全部生效 BUFF，剩余时长已格式化为 RemainText（∞ / 秒数）
	UFUNCTION(BlueprintPure, Category="Buff")
	TArray<FBuffDisplayInfo> GetActiveBuffInfos() const;


	UFUNCTION(BlueprintCallable)
	void SetBuffStateWidgetVisibility(ESlateVisibility InVisibility);

	UFUNCTION()
	void OnGameplayEffectApplied(UAbilitySystemComponent* AbilitySystemComponent, const FGameplayEffectSpec& GameplayEffectSpec, FActiveGameplayEffectHandle Handle);

	UFUNCTION()
	void OnGameplayEffectRemoved(const FActiveGameplayEffect& GameplayEffect);
	
	UFUNCTION(BlueprintCallable)
	void RemoveBuff(const FGameplayTag& Tag, bool OnlySelf=true);
	void RemoveBuffEffects(const TMap<FGameplayTag, TArray<EPXAttribute>>& Effects);
	void RemoveBuff(const FName& TagName);

	
	
	UFUNCTION(BlueprintCallable)
	void AddBuffOnWidget(FGameplayTag Tag, const FString& BuffName, FLinearColor TextColor, bool Permanent, const FText& BuffDesc = FText(), bool bShowInfinite = false);
	void RemoveBuffOnWidget(FGameplayTag Tag, bool OnlySelf);

	
	UFUNCTION(BlueprintCallable, Category="Buff | BuffText")
	void AddBuffByTagOverrideName(FGameplayTag Tag, bool bNeedPermanent = false, FString OverrideName = "");
	
	UFUNCTION(BlueprintCallable, Category="Buff | BuffText")
	void AddBuffByTag(FGameplayTag Tag, bool bNeedPermanent = false);

	UFUNCTION(BlueprintCallable, Category="Buff | BuffText")
	void ExpireBuff(FGameplayTag Tag);

	
	
	
	UFUNCTION(BlueprintCallable)
	void AddAttributeEffect(const FGameplayTag& Tag, EPXAttribute Attribute, bool bSetDirectly = false, float Percent = 0.0f, float Value = 1.f, float Duration = 9999.f);
	void AddAttributeEffect(const FGameplayTag& Tag, const FAttributeEffect& Effect, bool bSetDirectly = false);
	
	// bSetDirectly 直接设置还是叠加
	void AddAttributeEffects(const FGameplayTag& Tag, const TArray<FAttributeEffect>& Effects, bool bSetDirectly = false);

	
	// 针对性属性处理
	FAttributeEffect DealEffectInternal(const FAttributeEffect& Effect);
	
	UFUNCTION(BlueprintCallable)
	void RemoveAttributeEffect(EPXAttribute AttributeEnum, const FGameplayTag& Tag);

	UFUNCTION(BlueprintCallable)
	void RemoveAttributeEffectsByTag(const FGameplayTag& Tag);

	void UpdateAttribute(const FString& AttributeName);
	void UpdateAttribute(EPXAttribute AttributeEnum);

	
	UFUNCTION(BlueprintCallable, BlueprintPure)
	FString GetAttributeNameByEnum(EPXAttribute AttributeName) const;

	void AddBuffNS(EPXAttribute AttributeEnum, bool bPlus = true);
	void RemoveBuffNS(EPXAttribute AttributeEnum, bool bPlus = true);
};
