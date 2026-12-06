// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "HeartsWidget.h"
#include "GAS/AttributeSet/PXAttributeSet.h"
#include "BasePlayerStatusWidget.generated.h"

class UProgressBar;
class UTextBlock;

UCLASS(Abstract, Blueprintable)
class PIXELBLITZ_API UBasePlayerStatusWidget : public UUserWidget
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Player Status", meta = (AllowPrivateAccess = "true"))
	const UPXAttributeSet* PXAttributeSet;

	// 随身钱包（局内实时值 = MainData 的 RoundGoldNum[带入+已并账拾取] + JustPickedGolds[本小关实时拾取]），供 BP 直接绑定
	UPROPERTY(BlueprintReadOnly, Category = "Player Status", meta = (AllowPrivateAccess = "true"))
	int RoundGoldNum = 0;

protected:

	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	
	
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	UHeartsWidget* HeartsWidget;

	UPROPERTY(Transient, BlueprintReadOnly, meta = (BindWidgetAnimOptional))
	UWidgetAnimation* Anim_ShowIn;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	UProgressBar* ProgressBar_HP;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	UProgressBar* ProgressBar_EP;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	UTextBlock* TextBlock_HP;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	UTextBlock* TextBlock_EP;
	
	
public:

	UFUNCTION(BlueprintCallable, Category = "Player Status")
	void Init(const UPXAttributeSet* _PXAttributeSet);


	UFUNCTION(BlueprintCallable, BlueprintNativeEvent)
	void SetViewEffect(bool Show, FLinearColor Color, float LargeRadius, float VelocitySpeed);


	UFUNCTION(BlueprintCallable, BlueprintNativeEvent)
	void RefreshLife();

	UFUNCTION(BlueprintCallable, BlueprintNativeEvent)
	void UpdateDark(float ViewWeekEffectPercent);

	// 局内拾取金币时触发（由角色 OnPickGold 转发），BP 覆写刷新金币 UI；默认实现只刷新 RoundGoldNum
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent)
	void OnPickGold();

	// 从 MainData 刷新当局金币数（普通函数不可被 BP 覆写，保证计数一定更新）
	UFUNCTION(BlueprintCallable, Category = "Player Status")
	void RefreshGoldNum();

	UFUNCTION()
	void UpdateHP();

	UFUNCTION()
	void UpdateEP();

	UFUNCTION()
	void OnAttributeChanged(const FGameplayAttribute& Attribute, float  OldValue, float NewValue);
};
