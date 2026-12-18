// Fill out your copyright notice in the Description page of Project Settings.


#include "Core/PXGameState.h"

#include "EngineUtils.h"
#include "Controller/PXPlayerController.h"
#include "Core/PXGameInstance.h"
#include "Core/PXGameMode.h"
#include "Core/PXSaveGameSubsystem.h"
#include "Core/PXSaveGameSubSystemFuncLib.h"
#include "Enemy/EnemySpawner.h"
#include "Kismet/GameplayStatics.h"
#include "PixelBlitz/PixelBlitz.h"
#include "Platform/PlatformFight.h"
#include "Subsystems/AchievementSubsystem.h"
#include "Subsystems/DataTableSubsystem.h"
#include "Subsystems/PXAudioSubsystem.h"
#include "Subsystems/TimerManagerFuncLib.h"
#include "Subsystems/WeatherSubsystem.h"
#include "UI/UIManager.h"
#include "Utilitys/CommonFuncLib.h"
#include "Utilitys/GoldEconomyFuncLib.h"
#include "Utilitys/PXGameplayStatics.h"

void APXGameState::BeginPlay()
{
	Super::BeginPlay();
}

void APXGameState::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Super::EndPlay(EndPlayReason);
	
	UTimerManagerFuncLib::CancelDelay(GetWorld(), "APXGameState.RaceTimer");
}

void APXGameState::EventOnDayTimeTypeChanged_Implementation()
{
	// H3（2026-12-18）：天气已改为关卡级组合白名单、进关时抽一次并锁定。
	// 旧的"每次跨档 RandWeatherTime 重抽"是正常游玩中天气/明暗突变的直接元凶，已移除。
	// 仅保留 ForceWeather 演出钩子（PassDayTime 传入的临时强制天气，如禁玩组合演出段）。
	if (!bAbortWeatherChange && ForceWeather != EWeatherDetail::None)
	{
		CurWeatherDetail = ForceWeather;
		SetWeather(CurWeatherDetail);
	}

	// 时辰档变化后仍需刷新环境 BUFF（黎明/白天/黄昏/黑夜的视距属性不同）。
	// MakeWeatherEffect 幂等：天气没变则不会重施加天气 BUFF，只更新时辰 BUFF。
	if (UWeatherSubsystem* WeatherSubsystem = UWeatherSubsystem::GetInstance(this))
	{
		WeatherSubsystem->MakeWeatherEffect();
	}
}

float APXGameState::GetEPConsumePlusPercent()
{
	return WeatherEffect.EPConsumePercent;
}

float APXGameState::GetDamagePlusPercent()
{
	return WeatherEffect.DamagePlusPercent;
}

EDayTimeType APXGameState::CalDayTimeType(float NewTimeOfDay) const
{
	// 归一到 [0, 2400)
	auto Norm = [](float V)
	{
		return FMath::Fmod(FMath::Fmod(V, 2400.f) + 2400.f, 2400.f);
	};
	// 环形窗口判定 [Min, Max)，允许跨零点（如黑夜窗口）
	auto InWindow = [](float V, float Min, float Max)
	{
		return Min <= Max ? (V >= Min && V < Max) : (V >= Min || V < Max);
	};

	const float T = Norm(NewTimeOfDay);
	const float DawnStart = Norm(DawnTime - DawnDuskExtend);
	const float DawnEnd = Norm(DawnTime);
	const float DuskStart = Norm(DuskTime);
	const float DuskEnd = Norm(DuskTime + DawnDuskExtend);

	if (InWindow(T, DawnStart, DawnEnd)) return EDayTimeType::Dawn;
	if (InWindow(T, DuskStart, DuskEnd)) return EDayTimeType::Dusk;
	if (InWindow(T, DawnEnd, DuskStart)) return EDayTimeType::Light;
	return EDayTimeType::Night;
}

void APXGameState::RandWeatherTime()
{
	// 守卫：仅对配置了 LevelWeatherRate 行的关卡抽签。新手关/主菜单无行 → 保持 UDS 默认氛围，
	// 不被套进昼夜组合（原逻辑对空表静默跳过，行为一致）。
	UPXGameInstance* GameInstance = GetGameInstance<UPXGameInstance>();
	if (!GameInstance) return;
	UDataTableSubsystem* DataTableSubsystem = GameInstance->GetSubsystem<UDataTableSubsystem>();
	if (!DataTableSubsystem) return;
	UDataTable* Data = DataTableSubsystem->GetLevelWeatherRateData();
	if (!Data) return;
	const FName LevelName = GameInstance->GetCurLevelName(true);
	FLevelWeatherRate* Row = Data->FindRow<FLevelWeatherRate>(LevelName, TEXT("RandWeatherTime"));
	if (!Row) return;

	// EWeatherTime 原子组合白名单（2026-12-18 定稿）：
	// WeatherTimeRate 只抽一个维度——一个枚举值就是一个"天气×时辰"安全组合，表即白名单。
	// 从根上杜绝旧版"天气池 × 时辰池"独立抽签撞出禁玩极端组合；空表关卡保持现状不抽。
	// 原 BP（GM_Pixel "时分"段：GetDataTableRow→Break→CalRandTimeByChineseHourRate→PassDayTime）
	// 逻辑已合并至此，蓝图那段可删除——避免 BP/C++ 双份抽签各跑一次。
	EWeatherTime PickWT = EWeatherTime::None;
	if (!UCommonFuncLib::CalRandomMap(Row->WeatherTimeRate, PickWT) || PickWT == EWeatherTime::None) return;

	EWeatherDetail PickWeather = EWeatherDetail::None;
	EChineseHour PickHour = EChineseHour::Zi;
	if (!WeatherTimeUtil::Parse(PickWT, PickWeather, PickHour)) return;

	CurWeatherDetail = PickWeather;
	SetWeather(CurWeatherDetail);  // H2：内部已触发 MakeWeatherEffect 刷新 BUFF/UI

	// 时辰 → 该时段内随机 HHMM 刻度；档位同帧锁步，不等 BP 0.2s 轮询，消除"预期档位≠实际档位"错位窗口。
	TimeOfDay = UCommonFuncLib::ChineseHourToTime(PickHour, true);
	DayTimeType = CalDayTimeType(TimeOfDay);
	// 对齐原 BP 的 PassDayTime：DirectSet=true 直接把 UDS 时钟拨到该时刻；
	// AbortWeatherChange=false：H3 已移除跨档重抽，无需再禁；传 true 会把 bAbortWeatherChange 永久置位
	// （该标志无复位路径），反而关掉 ForceWeather 演出钩子。TransitionDuration=5.0（UDW 天气过渡约 5s）。
	PassDayTime(TimeOfDay, true, false, 5.0f);

	UE_LOG(LogTemp, Log, TEXT("[RandWeatherTime] 关卡级组合抽签: 组合=%s 天气=%s 时辰=%.0f 档位=%s"),
		*UEnum::GetValueAsString(PickWT), *UEnum::GetValueAsString(CurWeatherDetail), TimeOfDay,
		*UEnum::GetValueAsString(DayTimeType));
}

void APXGameState::DealUI_Implementation()
{
	UWorld* World = GetWorld();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(World);

	UPXGameInstance* GameInstance = GetGameInstance<UPXGameInstance>();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(GameInstance);
	
	UPXMainSaveGame* MainSave = UPXSaveGameSubSystemFuncLib::GetMainData(World);
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(MainSave);

	UUIManager* UIManager = UUIManager::GetSelfInstance(this);
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(UIManager);
	
	
	if (MainSave->RemLevels.IsEmpty())
	{
		// 通关（关卡队列打空）：局结束结算，随身钱包 100% 入罐（幂等，钱包为 0 时无副作用）
		UGoldEconomyFuncLib::SettleRunGoldToBank(World, false);
		UIManager->OpenUI("LevelFinish");
	}
	else
	{
		UIManager->OpenUI("LevelTransition");
	}
	
}

void APXGameState::DealStatics_Implementation()
{
	UPXMainSaveGame* MainSave = UPXSaveGameSubSystemFuncLib::GetMainData(this);
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(MainSave);

	// 金币经济（2026-12 定稿）：小关结算只把局内拾取并入随身钱包，不入罐——
	// 入罐只发生在局结束（通关 DealUI / 5 命耗尽 OnPlayerDead），见 UGoldEconomyFuncLib::SettleRunGoldToBank
	UGoldEconomyFuncLib::MergePickedGoldToWallet(this);

	UPXSaveGameSubSystemFuncLib::SaveMainData(this);
	UPXSaveGameSubSystemFuncLib::SaveBasicBuildData(this);
	
	if (UAchievementSubsystem* AchievementSubsystem = UAchievementSubsystem::GetInstance(this))
	{
		AchievementSubsystem->Achievement_LevelTransition();
	}
	
	if (!IsAllMonsterDie())
	{
		MainSave->bTotalMonsterClear = false;
	}
	else
	{
		MainSave->RemRefreshPoints++;
	}
}

void APXGameState::PassDayTime(float Time, bool DirectSet, bool AbortWeatherChange, float TransitionDuration, EWeatherDetail _ForceWeather)
{
	bAbortWeatherChange = AbortWeatherChange;
	
	if (_ForceWeather != EWeatherDetail::None)
	{
		ForceWeather = _ForceWeather;
		UTimerManagerFuncLib::SetDelaySafe(GetWorld(), this, [](APXGameState* GS){ GS->ForceWeather = EWeatherDetail::None; }, TransitionDuration + 0.5);
	}
	
	TimeOfDay = DirectSet ? Time : TimeOfDay + Time;
	BP_OnPassDayTime(TimeOfDay, TransitionDuration);
}

void APXGameState::SetWeather(EWeatherDetail Weather)
{
	UPXGameInstance* GameInstance = GetGameInstance<UPXGameInstance>();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(GameInstance)

	UDataTableSubsystem* DataTableSubsystem = GameInstance->GetSubsystem<UDataTableSubsystem>();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(DataTableSubsystem)

	UDataTable* DT= DataTableSubsystem->GetWeatherData();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(DT)

	// 按行的 WeatherDetail 匹配，行名不再参与索引
	TArray<FWeather*> Rows;
	DT->GetAllRows<FWeather>(TEXT("APXGameState::SetWeather_Implementation"), Rows);
	FWeather* WeatherData = nullptr;
	int32 MatchCount = 0;
	for (FWeather* Row : Rows)
	{
		if (Row && Row->WeatherDetail == Weather)
		{
			WeatherData = Row;
			++MatchCount;
		}
	}
	if (!WeatherData)
	{
		// 找不到匹配行：多为 Weather 表的 WeatherDetail 列未填/与枚举值错位（如中途插入 None 导致整体 +1）
		UE_LOG(LogTemp, Warning,
			TEXT("[SetWeather] Weather 表（%d 行）中不存在 WeatherDetail=%s 的行，本次天气切换被跳过；请检查表列与枚举是否一致"),
			Rows.Num(), *UEnum::GetValueAsString(Weather));
		return;
	}
	if (MatchCount > 1)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[SetWeather] Weather 表中有 %d 行的 WeatherDetail=%s，将使用第一行；请去重"),
			MatchCount, *UEnum::GetValueAsString(Weather));
	}

	WeatherName = WeatherData->WeatherName;
	WeatherDesc = WeatherData->WeatherDesc;
	WeatherType = WeatherData->WeatherType;
	WeatherEffect = WeatherData->WeatherEffect;

	BP_SetWeather(WeatherData->WeatherSetting);

	// H2（2026-12-18）：任何天气变更路径（RandWeatherTime / ForceWeather / 演出 / TestWeather）
	// 统一在这里刷新环境 BUFF 与 UI。旧逻辑只在 OnGameStart/跨档事件刷新，SetWeather 单独
	// 调用时 BUFF/UI 不跟随。MakeWeatherEffect 幂等（缓存命中跳过属性施加），与
	// EventOnDayTimeTypeChanged / OnGameStart 里的调用叠加无副作用。
	if (UWeatherSubsystem* WeatherSubsystem = UWeatherSubsystem::GetInstance(this))
	{
		WeatherSubsystem->MakeWeatherEffect();
	}
}

bool APXGameState::IsAllMonsterDie()
{
	UWorld* World = GetWorld();
	if (!World) return false;
	
	for (ABaseEnemy* Enemy : TActorRange<ABaseEnemy>(World))
	{
		if (Enemy && Enemy->IsValidLowLevel())
		{
			if (!Enemy->bDead)
			{
				return false;
			}
		}
	}
	return true;
}


void APXGameState::ToNextLevel()
{
	UWorld* World = GetWorld();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(World);
	
	UPXGameInstance* GameInstance = GetGameInstance<UPXGameInstance>();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(GameInstance);

	// K9：先校验 GameMode / 存档 / 下一关有效，再提交存档推进。
	// 原实现先调 GetCurLevelName_Simple(true)（会 RemoveAt(0) 且 CurLevel++），
	// 之后才检查 GameMode，校验失败时进度已消费但关卡未加载 → 玩家卡关。
	APXGameMode* GM = UPXGameplayStatics::GetGameMode(World);
	if (!GM)
	{
		UE_LOG(LogTemp, Error, TEXT("[ToNextLevel] GameMode 无效，取消推进（存档未消费）"));
		return;
	}

	UPXSaveGameSubsystem* SaveGameSubsystem = GameInstance->GetSubsystem<UPXSaveGameSubsystem>();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(SaveGameSubsystem);

	UPXMainSaveGame* MainSaveGame = SaveGameSubsystem->GetMainData();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(MainSaveGame);

	// GetCurLevelName_Simple(true) 会先 RemoveAt(0) 再取新的 [0]，故至少需要 2 项才有有效下一关
	const bool bHasNextLevel = MainSaveGame->RemLevels.Num() >= 2;
	if (!bHasNextLevel)
	{
		UE_LOG(LogTemp, Warning, TEXT("[ToNextLevel] 无有效下一关，取消推进（存档未消费，RemLevels=%d）"), MainSaveGame->RemLevels.Num());
		return;
	}

	// 校验全部通过，提交存档推进：消费当前关、递增 CurLevel 并取得下一关名
	const FName NextLevelName = GameInstance->GetCurLevelName_Simple(true);
	if (NextLevelName.IsNone())
	{
		UE_LOG(LogTemp, Error, TEXT("[ToNextLevel] 下一关名为 None，推进已消费但不加载"));
		return;
	}

	// 时间记录
	float PreviousUsedTime = 0.0f;
	for (float Result : MainSaveGame->Results)
	{
		PreviousUsedTime += Result;
	}
	SaveGameSubsystem->Main_AddResult(CurRaceTime - PreviousUsedTime);
	
	// 由于UI需要Statics来显示，DealUI要先
	DealUI();
	DealStatics();

	GM->LoadLevel(NextLevelName, GetNewLevelInitLocation(), true);
}

FVector APXGameState::GetNewLevelInitLocation()
{
	UWorld* World = GetWorld();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN_VAL(World, FVector::ZeroVector);
	
	if (ABasePXCharacter* Character = UPXGameplayStatics::GetPlayerCharacter(World))
	{
		return Character->GetActorLocation() - Character->GetVectorFaceToCamera().GetSafeNormal2D() * 240 - FVector(0,0,120);
	}
	
	return FVector(0, 0, 0);
}

void APXGameState::OnGameStart()
{
	UWorld* World = GetWorld();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(World)

	UGameInstance* GameInstance = GetGameInstance();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(GameInstance)

	// H3：天气×时辰组合抽签已移至 APXGameMode::OnLevelStarted_Implementation（进关即抽，早于本函数的 spawn enemy）。
	// 此处不再重抽：OnGameStart 受技能选择/倒计时 UI 分支影响，时机偏晚；二次抽签会造成局内天气突变。

	for (AEnemySpawner* Enemy : TActorRange<AEnemySpawner>(World)) {
		if (IsValid(Enemy)) {
			Enemy->SpawnEnemy();
		}
	}

	for (APlatformFight* PlatformFlight : TActorRange<APlatformFight>(World)) {
		if (IsValid(PlatformFlight)) {
			PlatformFlight->RegisterEnemies();
		}
	}

	if (UWeatherSubsystem* WeatherSubsystem = UWeatherSubsystem::GetInstance(this))
	{
		WeatherSubsystem->MakeWeatherEffect();
	}

	if (UPXSaveGameSubsystem* PXSaveGameSubsystem = GameInstance->GetSubsystem<UPXSaveGameSubsystem>())
	{
		PXSaveGameSubsystem->Main_SyncLevel();
	}

	if (APXPlayerController* PC = UPXGameplayStatics::GetPlayerController(World))
	{
		PC->OnGameStart();
	}
	
	BP_OnGameStart();

	StartRaceTimer(true);
}



void APXGameState::OnEnemyBossDie_Implementation()
{
	StartRaceTimer(false);
	
	UTimerManagerFuncLib::SetDelaySafe(GetWorld(), this, &APXGameState::ToNextLevel, 1.2);

	if (UPXAudioSubsystem* AudioSubsystem = UPXAudioSubsystem::GetInstance(this))
	{
		AudioSubsystem->CloseBGM();
	}
}

void APXGameState::StartRaceTimer_Implementation(bool bStart)
{
    UTimerManager* TimerSubsystem = UTimerManager::GetInstance(GetWorld());
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(TimerSubsystem);

	FName TimerName = "APXGameState.RaceTimer";
	
	if (bStart)
	{
		if (TimerSubsystem->HasTimer(TimerName))
		{
			TimerSubsystem->UnPauseDelay(TimerName);
		}
		else
		{
			TimerSubsystem->SetDelayLoop(TimerName, [WeakThis = TWeakObjectPtr(this)]
			{
				if (!WeakThis.IsValid()) return;
				WeakThis->CurRaceTime += 0.01;

				// 1. 创建数字格式选项并设置精度
				FNumberFormattingOptions FormatOptions;
				FormatOptions.MinimumFractionalDigits = 2; // 保证至少两位小数
				FormatOptions.MaximumFractionalDigits = 2; // 保证最多两位小数（即精确到两位）

				// 2. 转换为FText
				FText FormattedText = FText::AsNumber(WeakThis->CurRaceTime, &FormatOptions);
				WeakThis->BP_OnTimerUpdate(FormattedText);
				
			}, 0.01);
		}
	}
	else
	{
		TimerSubsystem->PauseDelay(TimerName);
	}
}



void APXGameState::OnEnemyDie_Implementation(ABaseEnemy* Enemy)
{
	if (IFight_Interface::Execute_GetOwnCamp(Enemy).HasTag(TAG("Enemy.BOSS")))
	{
		OnEnemyBossDie();
	}

	if (IsAllMonsterDie())
	{
		
	}
}
