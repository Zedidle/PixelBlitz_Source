// Fill out your copyright notice in the Description page of Project Settings.

#include "Fight/Skills/BaseRingSkill.h"

#include "Fight/Components/StateComponent.h"
#include "Interfaces/Fight_Interface.h"
#include "NiagaraFunctionLibrary.h"
#include "Utilitys/PXGameplayStatics.h"

ABaseRingSkill::ABaseRingSkill()
{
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
	StopRingStrikes();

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

void ABaseRingSkill::ExecuteRingStrike(int SegmentIndex)
{
	if (!Segments.IsValidIndex(SegmentIndex)) return;
	const FRingStrikeSegment& Segment = Segments[SegmentIndex];

	AActor* OwnerActor = GetOwner();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(OwnerActor)

	// 段起手钩子（VFX/挥砍表现）
	BP_OnRingStrikeBegin(SegmentIndex);

	// 段参数覆盖：<=0 回退默认值
	const float InnerRadius = Segment.InnerRadius > 0.f ? Segment.InnerRadius : DefaultInnerRadius;
	const float OuterRadius = Segment.OuterRadius > 0.f ? Segment.OuterRadius : DefaultOuterRadius;
	const float HalfHeight = Segment.HalfHeight > 0.f ? Segment.HalfHeight : DefaultHalfHeight;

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

			if (Segment.StrikeNiagara)
			{
				UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Segment.StrikeNiagara, Target->GetActorLocation());
			}

			BP_OnRingStrikeHit(Target, SegmentIndex);
		}
	}
}
