// Fill out your copyright notice in the Description page of Project Settings.


#include "Subsystems/TimerManager.h"

void UTimerManager::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	ActiveTimers.Empty();
}

void UTimerManager::Deinitialize()
{
	// 清理所有计时器
	UWorld* World = GetWorld();
	if (World)
	{
		FTimerManager& TimerManager = World->GetTimerManager();
		for (auto& Pair : ActiveTimers)
		{
			TimerManager.ClearTimer(Pair.Value);
		}
		// 匿名延迟（无 TimerName 版本）的句柄也要随 World 一起清理
		for (FTimerHandle& Handle : AnonymousDelayHandles)
		{
			TimerManager.ClearTimer(Handle);
		}
	}
	ActiveTimers.Empty();
	RemLoopTimes.Empty();
	AnonymousDelayHandles.Empty();
	AnonymousDelaySerial = 0;

	Super::Deinitialize();
}

UTimerManager* UTimerManager::GetInstance(UObject* WorldContextObject)
{
	if (!WorldContextObject) return nullptr;
	
	UWorld* World = WorldContextObject->GetWorld();
	if (!World) return nullptr;
	
	return World->GetSubsystem<UTimerManager>();
}

void UTimerManager::SetDelay(TFunction<void()>&& Callback, float DelayDuration)
{
	if (DelayDuration <= 0.0f) return;
	
	UWorld* World = GetWorld();
	if (!World) return;

	FTimerDelegate Delegate;
	Delegate.BindLambda(
		[Callback = MoveTemp(Callback)]() mutable
		{
			Callback();
		}
	);
	FTimerHandle Handle;
	World->GetTimerManager().SetTimer(Handle, Delegate, DelayDuration, false);
	// 记录句柄，供 Deinitialize 随 World 统一清理
	AnonymousDelayHandles.Add(Handle);
}

void UTimerManager::SetDelayLoop(const FName& TimerName, TFunction<void()>&& Callback, float InRate, float SustainTime, int LoopTimes)
{
	UWorld* World = GetWorld();
	if (!World) return;

	// LoopTimes 防护： <=0 时直接不启动循环定时器，避免 --RemLoopTimes 从 0/负数递减永远到不了 0 而无限循环刷 Actor
	if (LoopTimes <= 0 && LoopTimes != -1)
	{
		UE_LOG(LogTemp, Warning, TEXT("[TimerManager::SetDelayLoop] 非法 LoopTimes=%d (Timer=%s)，仅 -1 表示无限循环，其余须 >0；已跳过"), LoopTimes, *TimerName.ToString());
		CancelDelay(TimerName);
		return;
	}
	// InRate 防护：<=0 会导致 FTimerManager 以每帧频率触发
	if (InRate <= 0.0f)
	{
		UE_LOG(LogTemp, Warning, TEXT("[TimerManager::SetDelayLoop] 非法 InRate=%.3f (Timer=%s)，已跳过"), InRate, *TimerName.ToString());
		CancelDelay(TimerName);
		return;
	}

	CancelDelay(TimerName);
	
	FTimerDelegate Delegate;
	Delegate.BindLambda(
		[TimerName, WeakThis = TWeakObjectPtr(this), Callback = MoveTemp(Callback)]() mutable
		{
			if (!WeakThis.IsValid()) return;
			Callback();

			// -1 表示无限循环，不倒数；正数递减到 <=0 时收口（用 <= 防止被外部改动越过 0 后永不停止）
			if (int* Remaining = WeakThis->RemLoopTimes.Find(TimerName))
			{
				if (*Remaining > 0 && --(*Remaining) <= 0)
				{
					WeakThis->CancelDelay(TimerName);
				}
			}
		}
	);
	
	FTimerHandle Handle;
	World->GetTimerManager().SetTimer(Handle, Delegate, InRate, true);
	ActiveTimers.Add(TimerName, Handle);
	RemLoopTimes.Add(TimerName, LoopTimes);
	
	if (SustainTime > 0.0f)
	{
		SetDelay([WeakThis=TWeakObjectPtr(this), TimerName]
		{
			if (WeakThis.IsValid())
			{
				WeakThis->CancelDelay(TimerName);				
			}
		}, SustainTime);
	}
}


void UTimerManager::SetRetriggerableDelay(const FName& TimerName, TFunction<void()>&& Callback, float DelayDuration)
{
	if (DelayDuration <= 0.0f) return;
	
	UWorld* World = GetWorld();
	if (!World) return;

	CancelDelay(TimerName);
	
	FTimerDelegate Delegate;
	Delegate.BindLambda([WeakThis = TWeakObjectPtr(this), TimerName, Callback = MoveTemp(Callback)]() mutable
		{
			if (!WeakThis.IsValid()) return;
			
			FTimerHandle Handle;
			if (WeakThis->ActiveTimers.RemoveAndCopyValue(TimerName, Handle))
			{
				Callback();
			}
		}
	);
    
	// 创建并存储新计时器
	FTimerHandle Handle;
	World->GetTimerManager().SetTimer(Handle, Delegate, DelayDuration, false);
	ActiveTimers.Add(TimerName, Handle);
}


void UTimerManager::CancelDelay(FName TimerName)
{
	check(IsInGameThread());
	
	if (FTimerHandle* Handle = ActiveTimers.Find(TimerName))
	{
		UWorld* World = GetWorld();
		if (World)
		{
			World->GetTimerManager().ClearTimer(*Handle);
		}
		ActiveTimers.Remove(TimerName);
	}
	// 同步清理循环计数，避免 RemLoopTimes 单调增长（匿名 FGuid 名定时器尤其明显）
	RemLoopTimes.Remove(TimerName);
}

bool UTimerManager::HasTimer(FName TimerName)
{
	return ActiveTimers.Contains(TimerName);
}

bool UTimerManager::IsDelayActive(FName TimerName) const
{
	if (const FTimerHandle* Handle = ActiveTimers.Find(TimerName))
	{
		UWorld* World = GetWorld();
		return World && World->GetTimerManager().IsTimerActive(*Handle);
	}
	return false;
}

float UTimerManager::GetRemainingTime(FName TimerName) const
{
	if (const FTimerHandle* Handle = ActiveTimers.Find(TimerName))
	{
		UWorld* World = GetWorld();
		if (World)
		{
			return World->GetTimerManager().GetTimerRemaining(*Handle);
		}
	}
	return -1.0f;
}


void UTimerManager::PauseDelay(FName TimerName)
{
	if (FTimerHandle* Handle = ActiveTimers.Find(TimerName))
	{
		UWorld* World = GetWorld();
		if (World)
		{
			World->GetTimerManager().PauseTimer(*Handle);
		}
	}
}

void UTimerManager::UnPauseDelay(FName TimerName)
{
	if (FTimerHandle* Handle = ActiveTimers.Find(TimerName))
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().UnPauseTimer(*Handle);
		}
	}
}

bool UTimerManager::IsDelayPaused(FName TimerName) const
{
	if (const FTimerHandle* Handle = ActiveTimers.Find(TimerName))
	{
		UWorld* World = GetWorld();
		return World && World->GetTimerManager().IsTimerPaused(*Handle);
	}
	return false;
}