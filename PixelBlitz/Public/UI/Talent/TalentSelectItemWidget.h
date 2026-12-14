// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UI/Foundation/PXButtonBase.h"
#include "PXCustomStruct.h"
#include "Components/Border.h"
#include "TalentSelectItemWidget.generated.h"


class UTextBlock;
class UImage;
class UTalentTipWidget;
class UCommonTextBlock;
class SButton;

UCLASS()
class PIXELBLITZ_API UTalentSelectItemWidget : public UPXButtonBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TalentSelectItemWidget", meta = (AllowPrivateAccess = "true"))
	FVector2D TipOffset = {-420, -400};

	UPROPERTY(BlueprintReadOnly, Category = "TalentSelectItemWidget", meta = (AllowPrivateAccess = "true"))
	UTalentTipWidget* TalentTipWidget;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "TalentSelectItemWidget", meta = (AllowPrivateAccess = "true"))
	TSubclassOf<UTalentTipWidget> TalentTipWidgetClass;

	
protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	virtual void NativeOnSelected(bool bBroadcast) override;
	virtual void NativeOnDeselected(bool bBroadcast) override;

	// 抓取内部 SButton，用于逐实例设置背景色（SetBorderBackgroundColor 只影响背景画刷，不影响文字）
	virtual TSharedRef<SWidget> RebuildWidget() override;

	void ApplyTalentBGColor();

	TWeakPtr<SButton> CachedSButton;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	UBorder* Border_TalentColor;
	
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	UCommonTextBlock* TextBlock_TalentName;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	UTextBlock* TextBlock_Price;
	
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	UImage* Image_TalentIcon;

	
public:

	UPROPERTY(BlueprintReadOnly, Category = "TalentSelectItemWidget")
	FGameplayTag TalentTag;

	// BuffOnWidget 表中该天赋对应 Buff 的颜色（用于选中色泽）
	UPROPERTY(BlueprintReadOnly, Category = "TalentSelectItemWidget")
	FLinearColor TalentColor = FLinearColor::White;
	
	UPROPERTY(BlueprintReadWrite, Category = "TalentSelectItemWidget", meta = (ExposeOnSpawn = true))
	FTalent TalentData;


	UFUNCTION()
	void Event_OnHovered();
	UFUNCTION()
	void Event_OnUnhovered();
	
	
};
