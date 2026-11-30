// Fill out your copyright notice in the Description page of Project Settings.

#include "Fight/Skills/BaseRingSkill.h"

#include "Fight/Components/StateComponent.h"
#include "Interfaces/Fight_Interface.h"
#include "NiagaraFunctionLibrary.h"
#include "Utilitys/PXGameplayStatics.h"

ABaseRingSkill::ABaseRingSkill()
{
}

void ABaseRingSkill::BeginPlay()
{
	Super::BeginPlay();

	if (bAutoStartOnBeginPlay)
	{
		StartRingStrikes();
	}
}

void ABaseRingSkill::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopRingStrikes();

	Super::EndPlay(EndPlayReason);
}

FVector ABaseRingSkill::GetRingCenter() const
{
	const AActor* CenterBase = bCenterFollowOwner ? GetOwner() : this;
	return (CenterBase ? CenterBase->GetActorLocation() : GetActorLocation()) + CenterOffset;
}

void ABaseRingSkill::StartRingStrikes()
{
	UWorld* World = GetWorld();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(World)

	if (bRingStrikesStarted) return;
	bRingStrikesStarted = true;

	StopRingStrikes();
	CurrentRingStrikeIndex = INDEX_NONE;

	for (int32 SegmentIndex = 0; SegmentIndex < Segments.Num(); ++SegmentIndex)
	{
		const float Delay = FMath::Max(Segments[SegmentIndex].Delay, 0.f);
		if (Delay <= KINDA_SMALL_NUMBER)
		{
			// 0 延时段立即执行
			ExecuteRingStrike(SegmentIndex);
			continue;
		}

		FTimerHandle Handle;
		GetWorldTimerManager().SetTimer(Handle,
			FTimerDelegate::CreateUObject(this, &ABaseRingSkill::ExecuteRingStrike, SegmentIndex),
			Delay, false);
		SegmentTimers.Add(Handle);
	}
}

void ABaseRingSkill::StopRingStrikes()
{
	for (FTimerHandle& Handle : SegmentTimers)
	{
		GetWorldTimerManager().ClearTimer(Handle);
	}
	SegmentTimers.Empty();
}

int32 ABaseRingSkill::GetCurrentRingStrikeIndex() const
{
	return CurrentRingStrikeIndex;
}

void ABaseRingSkill::ExecuteRingStrike(int SegmentIndex)
{
	if (!Segments.IsValidIndex(SegmentIndex)) return;
	const FRingStrikeSegment& Segment = Segments[SegmentIndex];

	AActor* OwnerActor = GetOwner();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(OwnerActor)

	// 当前段索引 = Segments 数组下标，供表现层订阅
	CurrentRingStrikeIndex = SegmentIndex;

	// 段起手钩子（VFX/挥砍表现）+ 对外广播（参数为 Segments 下标）
	BP_OnRingStrikeBegin(SegmentIndex);
	OnRingStrikeTriggered.Broadcast(SegmentIndex);

	// 段参数覆盖：<=0 回退默认值
	const float InnerRadius = Segment.InnerRadius > 0.f ? Segment.InnerRadius : DefaultInnerRadius;
	const float OuterRadius = Segment.OuterRadius > 0.f ? Segment.OuterRadius : DefaultOuterRadius;
	const float HalfHeight = Segment.HalfHeight > 0.f ? Segment.HalfHeight : DefaultHalfHeight;

	// 每段各自生成环状斩击 Niagara，缩放直接取该段 Scale3D
	if (Segment.RingNiagara)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Segment.RingNiagara,
			GetRingCenter(), FRotator::ZeroRotator, Segment.Scale3D);
	}

	// 临时环查询：球形 Overlap 粗筛 + 内半径剔除成环；CampFilterOwner 传 Owner 做阵营过滤并自动忽略自身
	const TArray<AActor*>& IgnoreList = bHitEachActorOnce ? ActorsEffected : TArray<AActor*>();
	TArray<AActor*> Targets = UPXGameplayStatics::GetActorsInRing(this, GetRingCenter(),
		InnerRadius, OuterRadius, HalfHeight, false,
		IgnoreList, ECC_Pawn, OwnerActor, bDrawDebugRing, DebugDrawDuration);

	for (AActor* Target : Targets)
	{
		// BaseSkill 既有伤害门槛（阵营校验等）
		if (!CanDamageEffect(Target)) continue;

		if (UStateComponent* StateComponent = Target->GetComponentByClass<UStateComponent>())
		{
			StateComponent->DecreaseHP(Segment.Damage, OwnerActor, Segment.Knockback, bForce);
			IFight_Interface::Execute_OnAttackHit(OwnerActor, Target);

			if (bHitEachActorOnce)
			{
				ActorsEffected.AddUnique(Target);
			}

			BP_OnRingStrikeHit(Target, SegmentIndex);
		}
	}
}
