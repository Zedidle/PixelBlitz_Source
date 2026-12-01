// Fill out your copyright notice in the Description page of Project Settings.

#include "Room/NPCRoom.h"

#include "Components/BoxComponent.h"
#include "Core/PXGameInstance.h"
#include "Core/PXGameState.h"
#include "Subsystems/DataTableSubsystem.h"
#include "Subsystems/PXAudioSubsystem.h"

ANPCRoom::ANPCRoom(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = false;

	RoomBounds = CreateDefaultSubobject<UBoxComponent>(TEXT("RoomBounds"));
	SetRootComponent(RoomBounds);
	RoomBounds->InitBoxExtent(FVector(400.f, 400.f, 200.f));
	RoomBounds->SetCollisionProfileName(TEXT("Trigger"));
	RoomBounds->SetGenerateOverlapEvents(true);
}

void ANPCRoom::NotifyActorBeginOverlap(AActor* OtherActor)
{
	Super::NotifyActorBeginOverlap(OtherActor);

	// 只认玩家；已在房内时忽略（防多碰撞体重叠重复触发）
	if (bPlayerInside || !Cast<ABasePXCharacter>(OtherActor)) return;

	bPlayerInside = true;
	PlayerCharacter = Cast<ABasePXCharacter>(OtherActor);

	if (bPauseRaceTimerOnEnter)
	{
		if (APXGameState* GS = GetWorld()->GetGameState<APXGameState>())
		{
			GS->StartRaceTimer(false);
		}
	}

	if (USoundBase* Sound = RoomBGM.LoadSynchronous())
	{
		if (UPXAudioSubsystem* AudioSubsystem = UPXAudioSubsystem::GetInstance(this))
		{
			AudioSubsystem->PlayBGM(Sound);
		}
	}

	OnPlayerEnterRoom(PlayerCharacter);
}

void ANPCRoom::NotifyActorEndOverlap(AActor* OtherActor)
{
	Super::NotifyActorEndOverlap(OtherActor);

	// 只有"房内玩家本人"离开才算出房（其它 Actor 离开不恢复）
	if (!bPlayerInside || OtherActor != PlayerCharacter) return;

	bPlayerInside = false;
	ABasePXCharacter* LeavingPlayer = PlayerCharacter;
	PlayerCharacter = nullptr;

	if (bPauseRaceTimerOnEnter)
	{
		if (APXGameState* GS = GetWorld()->GetGameState<APXGameState>())
		{
			// 只恢复不清零：竞速秒表语义（CurRaceTime 跨关累计，单关用时结算时做差）
			GS->StartRaceTimer(true);
		}
	}

	if (bRestoreBGMOnExit)
	{
		if (USoundBase* Sound = ResolveRestoreBGM())
		{
			if (UPXAudioSubsystem* AudioSubsystem = UPXAudioSubsystem::GetInstance(this))
			{
				AudioSubsystem->PlayBGM(Sound);
			}
		}
	}

	OnPlayerExitRoom(LeavingPlayer);
}

void ANPCRoom::OnPlayerEnterRoom_Implementation(ABasePXCharacter* Player)
{
}

void ANPCRoom::OnPlayerExitRoom_Implementation(ABasePXCharacter* Player)
{
}

// ── 开放函数接口占位：只声明不实现，业务进来后填 ──

void ANPCRoom::OpenShop_Implementation()
{
}

void ANPCRoom::StartStory_Implementation()
{
}

USoundBase* ANPCRoom::ResolveRestoreBGM()
{
	if (USoundBase* Override = RestoreBGMOverride.LoadSynchronous())
	{
		return Override;
	}

	// GameMode::CurLevelName 是 private 无 C++ Getter，走 GameInstance 的行名取值（RemLevels[0]，无副作用）
	UWorld* World = GetWorld();
	if (UPXGameInstance* GI = World ? World->GetGameInstance<UPXGameInstance>() : nullptr)
	{
		const FName LevelRowName = GI->GetCurLevelName_Simple(false);
		if (UDataTableSubsystem* DataTableSubsystem = UDataTableSubsystem::GetInstance(this))
		{
			if (const FLevelData* LevelRow = DataTableSubsystem->GetLevelDataByKey(LevelRowName))
			{
				return LevelRow->BGM.LoadSynchronous();
			}
		}
	}

	return nullptr;
}
