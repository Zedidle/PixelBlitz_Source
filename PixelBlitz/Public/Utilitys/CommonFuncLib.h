// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "PaperSprite.h"
#include "CommonFuncLib.generated.h"


struct FLocalizedTableData;

UENUM(BlueprintType)
enum class EFloatingTextType : uint8
{
	Damage,
	Heal,
	Energy,
	Gold,
	Item,
	Experience
};

UENUM(BlueprintType)
enum class EFloatingTextAnimType : uint8
{
	Shaking UMETA(DisplayName = "抖动"),
	Floatup UMETA(DisplayName = "浮动"),
};

#pragma region EChineseHour
// 十二时辰：每个时辰 2 小时（子时跨零点）
// 用途：EWeatherTime 组合项的第二维（时辰）；经 ChineseHourToTime 换算成 PassDayTime 的 Time
// 注：旧 LevelWeatherRate.TimeOfDayRate 独立权重表已废弃，改为 EWeatherTime 原子组合表
UENUM(BlueprintType)
enum class EChineseHour : uint8
{
	Zi UMETA(DisplayName = "子时 23:00-01:00"),
	Chou UMETA(DisplayName = "丑时 01:00-03:00"),
	Yin UMETA(DisplayName = "寅时 03:00-05:00"),
	Mao UMETA(DisplayName = "卯时 05:00-07:00"),
	Chen UMETA(DisplayName = "辰时 07:00-09:00"),
	Si UMETA(DisplayName = "巳时 09:00-11:00"),
	Wu UMETA(DisplayName = "午时 11:00-13:00"),
	Wei UMETA(DisplayName = "未时 13:00-15:00"),
	Shen UMETA(DisplayName = "申时 15:00-17:00"),
	You UMETA(DisplayName = "酉时 17:00-19:00"),
	Xu UMETA(DisplayName = "戌时 19:00-21:00"),
	Hai UMETA(DisplayName = "亥时 21:00-23:00"),
};
#pragma endregion

#pragma region EWeatherTime
// 关卡级"天气×时辰"原子组合白名单（2026-12-18 用户定稿）。
// 一个枚举值 = 一个已校准安全组合；LevelWeatherRate 只抽这一个维度，杜绝旧版"天气池 × 时辰池"
// 两个独立概率表交叉时撞出禁玩极端组合（夜×暴风雪近全黑、正午晴×雪过曝）的问题——表即白名单。
// 枚举项名 = <天气>_<时辰>；映射 WeatherTimeUtil::Parse（见 PXCustomStruct.h）还原成 (EWeatherDetail, EChineseHour)。
// 精选原则：只收录 Lighting_Direction_Presets_v1.0.md 各主题主导/备选 + 已验证安全档；
// 通用禁忌（夜×大雨/雷阵雨/暴风雪/沙暴/大雾、白天晴×雪、夜雷阵雨闪电过曝）一律不入。
// 定义放在本文件（与 EChineseHour 同域）：CommonFuncLib 的 UFUNCTION 用它作参数，UHT 需完整定义，
// 若放在 PXCustomStruct.h（反向 include 本文件）会触发循环依赖。枚举项因 UHT 限制须手写。
UENUM(BlueprintType, meta = (ScriptName = "WeatherTime"))
enum class EWeatherTime : uint8
{
	None UMETA(DisplayName = "无"),
	// —— 夜（潜行 / 险线）——
	ClearSky_Zi   UMETA(DisplayName = "万里无云 | 子时 23:00-01:00"),
	ClearSky_Hai  UMETA(DisplayName = "万里无云 | 亥时 21:00-23:00"),
	FewClouds_Zi  UMETA(DisplayName = "少云 | 子时 23:00-01:00"),
	FewClouds_Hai UMETA(DisplayName = "少云 | 亥时 21:00-23:00"),
	Cloudy_Hai    UMETA(DisplayName = "多云 | 亥时 21:00-23:00"),
	QuietRain_Hai UMETA(DisplayName = "静雨 | 亥时 21:00-23:00"),
	// —— 黎明 / 白天（启程 / 对峙）——
	FewClouds_Mao    UMETA(DisplayName = "少云 | 卯时 05:00-07:00"),
	ClearSky_Mao     UMETA(DisplayName = "万里无云 | 卯时 05:00-07:00"),
	QuietRain_Chen   UMETA(DisplayName = "静雨 | 辰时 07:00-09:00"),
	ClearSky_Wu      UMETA(DisplayName = "万里无云 | 午时 11:00-13:00"),
	FewClouds_Wu     UMETA(DisplayName = "少云 | 午时 11:00-13:00"),
	Cloudy_Wu        UMETA(DisplayName = "多云 | 午时 11:00-13:00"),
	DenseOvercast_Wu UMETA(DisplayName = "乌云密布 | 午时 11:00-13:00"),
	// —— 黄昏（决战前压）——
	FewClouds_You     UMETA(DisplayName = "少云 | 酉时 17:00-19:00"),
	DenseOvercast_You UMETA(DisplayName = "乌云密布 | 酉时 17:00-19:00"),
	SandDust_You      UMETA(DisplayName = "风沙尘 | 酉时 17:00-19:00"),
};
#pragma endregion

UCLASS(Abstract, MinimalAPI)
class UCommonFuncLib : public UObject
{
	GENERATED_BODY()

public:
	
	UFUNCTION(BlueprintCallable, Category="Common | FloatingText")
	static void SpawnFloatingCombatText(EFloatingTextType TextType, FText Text,
		UPaperSprite* Icon, FVector WorldLocation, FVector2D Scale = FVector2D(1.0f, 1.0f), FLinearColor ColorMulti = FLinearColor::White);

	UFUNCTION(BlueprintCallable, Category="Common | FloatingText")
	static void SpawnFloatingText(FText Text, FVector WorldLocation, FLinearColor TextColor = FLinearColor::White, FVector2D RenderScale = FVector2D(1,1),
		UPaperSprite* Icon = nullptr);


	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Common | Time")
	static float DealDeltaTime(float Seconds);

	UFUNCTION(BlueprintCallable, Category="Common | UserWidget")
	static void SpawnCenterTip(FText _Tip, FLinearColor _Color = FLinearColor::White, FVector2D _Translation = FVector2D(0,0),
		FVector2D _Scale = FVector2D(1.0f, 1.0f), float _PlaybackSpeed = 1.0f, EFloatingTextAnimType _AnimType = EFloatingTextAnimType::Shaking);


	template<typename T>
	static bool CalRandomMap(const TMap<T, int32>& M, T& Result);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Common | Math")
	static bool CalRandMap_Float(const TMap<float, int32>& M, float& Result);
	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Common | Math")
	static bool CalRandMap_Int(const TMap<int, int32>& M, int& Result);
	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Common | Math")
	static bool CalRandMap_Vector2D(const TMap<FVector2D, int32>& M, FVector2D& Result);

	// 十二时辰权重表随机
	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Common | Weather")
	static bool CalRandMap_ChineseHour(const TMap<EChineseHour, int32>& M, EChineseHour& Result);

	// 十二时辰 → 该时辰在 PassDayTime.Time 刻度（HHMM，如 1930 = 19:30）上的区间
	// 子时跨零点：[23:00, 24:00) 或 [00:00, 01:00)，bRandomRange 决定取哪一半
	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Common | Weather")
	static FVector2D GetChineseHourRange(EChineseHour Hour, bool bRandomRange = true);

	// 十二时辰 → 具体时间（HHMM 刻度）；bRandom=true 时段内随机，false 取时段中点
	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Common | Weather")
	static float ChineseHourToTime(EChineseHour Hour, bool bRandom = true);

	// 一步到位：从"天气×时辰"组合权重表抽一个组合，取其时辰在时段内随机，直接得到 PassDayTime 的 Time。
	// 入参为 EWeatherTime 组合表（LevelWeatherRate.WeatherTimeRate）；旧 TMap<EChineseHour,int> 独立时辰表已废弃。
	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Common | Weather")
	static float CalRandTimeByChineseHourRate(const TMap<EWeatherTime, int32>& M, bool& bSuccess);


	template<typename T>
	static bool CalAverageByArray(const TArray<T>& Array, T& Result);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category="Common | Time")
	static float CalEndTime(float Duration);
};

template <typename T>
bool UCommonFuncLib::CalRandomMap(const TMap<T, int32>& M, T& Result)
{
	if (M.IsEmpty()) return false;
	
	int Total = 0;
	for (const auto& Pair : M)
	{
		Total += Pair.Value;
	}
	if (Total <= 0) return false;

	const int32 R = FMath::RandHelper(Total);
	int V = 0;
	for (const auto& Pair : M)
	{
		V += Pair.Value;
		if (V>R)
		{
			Result = Pair.Key;
			return true;
		}
	}
	return false;
}

template <typename T>
bool UCommonFuncLib::CalAverageByArray(const TArray<T>& Array, T& Result)
{
	if (Array.IsEmpty()) return false;
	
	T TmpValue = {};
	for (const auto& Item : Array)
	{
		TmpValue += Item;
	}

	
	Result = TmpValue / Array.Num();
	
	return true;
}
