// Fill out your copyright notice in the Description page of Project Settings.


#include "Settings/Config/PXGameDataAsset.h"

UPXGameDataAsset::UPXGameDataAsset()
{
	// 品阶颜色定稿值（提炼自 W_AbilityChoiceItem 蓝图 Color1 引脚默认值）：
	// 白银=Level1 / 黄金=Level2 / 紫金=Level3；Alpha 0.5 与蓝图原值一致
	AbilityQualityColors.Add(EAbilityQuality::Level1, FLinearColor(0.777941f, 0.963344f, 1.000000f, 0.5f));
	AbilityQualityColors.Add(EAbilityQuality::Level2, FLinearColor(1.000000f, 0.945561f, 0.518750f, 0.5f));
	AbilityQualityColors.Add(EAbilityQuality::Level3, FLinearColor(0.278602f, 0.176549f, 1.000000f, 0.5f));
}
