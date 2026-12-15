// Fill out your copyright notice in the Description page of Project Settings.


#include "Enemy/AI/BTTask_EnemyMoveToActionLocation.h"
#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BTFunctionLibrary.h"
#include "Enemy/BaseEnemy.h"
#include "Enemy/EnemyAIController.h"
#include "Enemy/Components/EnemyAIComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Utilitys/SpaceFuncLib.h"
#include "Interfaces/Enemy/AI/EnemyAI_Interface.h"
#include "Utilitys/DebugFuncLab.h"


UBTTask_EnemyMoveToActionLocation::UBTTask_EnemyMoveToActionLocation()
{
	TickInterval.Interval = 0.1f;
	
}

EBTNodeResult::Type UBTTask_EnemyMoveToActionLocation::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	// 纯 C++ 同步任务：直接 return EBTNodeResult，不再调用 FinishExecute（否则双重完成）
	// AIOwner 在异常 BT 上下文可能为空，先校验
	if (!AIOwner)
	{
		return EBTNodeResult::Failed;
	}

	UBlackboardComponent* BlackboardComponent = OwnerComp.GetBlackboardComponent();
	if (!BlackboardComponent)
	{
		return EBTNodeResult::Failed;
	}

	if (BlackboardComponent->GetValueAsBool(FName("bInAttackState")))
	{
		return EBTNodeResult::Failed;
	}


	APawn* PlayerPawn = Cast<APawn>(BlackboardComponent->GetValueAsObject(FName("PlayerPawn")));
	if (!PlayerPawn)
	{
		return EBTNodeResult::Failed;
	}

	ABaseEnemy* SelfEnemyPawn = AIOwner->GetPawn<ABaseEnemy>();
	if (!SelfEnemyPawn || !SelfEnemyPawn->Implements<UEnemyAI_Interface>() || SelfEnemyPawn->IsActionMoving())
	{
		return EBTNodeResult::Failed;
	}

	UEnemyAIComponent* EnemyAIComponent = SelfEnemyPawn->GetComponentByClass<UEnemyAIComponent>();
	AEnemyAIController* EnemyAIController = Cast<AEnemyAIController>(AIOwner);
	if (!EnemyAIComponent || !EnemyAIController)
	{
		return EBTNodeResult::Failed;
	}

	if (!IEnemyAI_Interface::Execute_CanMove(SelfEnemyPawn))
	{
		return EBTNodeResult::Failed;
	}

	if (IEnemyAI_Interface::Execute_Dash(SelfEnemyPawn))
	{
		return EBTNodeResult::Failed;
	}

	FVector SelfEnemyPawnLocation = SelfEnemyPawn->GetActorLocation();
	FVector PlayerPawnLocation = PlayerPawn->GetActorLocation();
	
	bool bHasCliff = USpaceFuncLib::CheckCliffProcess(SelfEnemyPawnLocation, PlayerPawnLocation,
					EnemyAIComponent->GetCheckCliffHeight(), 0.9, EnemyAIComponent->GetMinDirSwitchDistance() / 2);

	bool PlayerOnGround = PlayerPawn->GetMovementComponent() && PlayerPawn->GetMovementComponent()->IsMovingOnGround();
	bool SelfEnemyOnGround = SelfEnemyPawn->GetCharacterMovement() && SelfEnemyPawn->GetCharacterMovement()->IsWalking();

	if (bHasCliff || !SelfEnemyPawn->InAttackRange_Vertical() && PlayerOnGround && SelfEnemyOnGround)
	{
		TArray<FVector> Points;
		// 判断是否可以直接跳过去？
		if (USpaceFuncLib::GetJumpPoints(Points, SelfEnemyPawnLocation, PlayerPawnLocation, SelfEnemyPawn->MaxHorizontalDistance))
		{
			// 一般下标为 0 的最远
			TArray<FVector> PointsMaybe;
			for (FVector& P : Points)
			{
				if (FMath::Abs(P.Z - PlayerPawnLocation.Z) < 50)
				{
					PointsMaybe.Add(P);
				}
			}

			// 剔除较近的，避免由于自身半径卡平台边缘掉落
			if (PointsMaybe.Num() > 1)
			{
				PointsMaybe.RemoveAt(PointsMaybe.Num()-1);
			}

			if (PointsMaybe.IsEmpty())
			{
				FVector TargetLocation;
				FVector MoveVectorToTarget;
				if (EnemyAIComponent->GetPlayerPathPoint(TargetLocation))
				{
					MoveVectorToTarget = TargetLocation - SelfEnemyPawnLocation;
				}
				else
				{
					MoveVectorToTarget = PlayerPawnLocation - SelfEnemyPawnLocation;
				}

				FVector MoveVectorToTargetDirection2D = MoveVectorToTarget.GetSafeNormal2D();
				FVector FarestPositionOnPlatform = USpaceFuncLib::GetHorizontalFarestPosition(SelfEnemyPawnLocation,
					MoveVectorToTargetDirection2D,50);

				EnemyAIController->SimpleMoveToLocation(FarestPositionOnPlatform);
			}
			else
			{
				FVector JumpPoint = PointsMaybe[FMath::RandRange(0, PointsMaybe.Num() - 1)] + SelfEnemyPawn->GetDefaultHalfHeight();
				SelfEnemyPawn->TryJumpToOtherPlatform(SelfEnemyPawnLocation, JumpPoint);
			}
			
			return EBTNodeResult::Succeeded;
		}

		return EBTNodeResult::Failed;
	}
	else
	{
		FHitResult OutHit;
		// 向玩家位置做一个射线检测，判断能否直接看见
		bool bLostSeePlayer = UKismetSystemLibrary::LineTraceSingle(SelfEnemyPawn->GetWorld(), SelfEnemyPawnLocation, PlayerPawnLocation,
		TraceTypeQuery1, false, {SelfEnemyPawn},
				EDrawDebugTrace::None, OutHit, true,
				FLinearColor::Red, FLinearColor::Green, 1.0f);

		FVector TargetLocation;
		bool bFoundPathPoint = false;
		if (bLostSeePlayer)
		{
			bFoundPathPoint = EnemyAIComponent->GetPlayerPathPoint(TargetLocation);
			EnemyAIComponent->MoveCheckAllies(TargetLocation, TargetLocation, 50);
		}
		if (!bFoundPathPoint)
		{
			TargetLocation = EnemyAIComponent->GetNearestActionFieldCanAttackLocation();

			// Keep a little variation around the chosen attack band without always collapsing inward.
			TargetLocation += FMath::RandRange(-0.2f, 0.2f) * (PlayerPawnLocation - TargetLocation);

			if (EnemyAIComponent->TryEnterHesitationStateByCrowd(TargetLocation))
			{
				TargetLocation = EnemyAIComponent->GetMoveDotDirRandLocation(TargetLocation);
			}
		}
	
		bool bIsCliff = USpaceFuncLib::CheckCliffProcess(SelfEnemyPawnLocation,TargetLocation,
							EnemyAIComponent->GetCheckCliffHeight(), 0.9, EnemyAIComponent->GetMinDirSwitchDistance());
		if (bIsCliff)
		{
			FVector MoveVectorToTarget = TargetLocation - SelfEnemyPawnLocation;
			FVector MoveVectorToTargetDirection2D = MoveVectorToTarget.GetSafeNormal2D();
			TargetLocation = USpaceFuncLib::GetHorizontalFarestPosition(SelfEnemyPawnLocation, MoveVectorToTargetDirection2D,MoveVectorToTarget.Size2D(), 50, 10);
		}

		EnemyAIController->SimpleMoveToLocation(TargetLocation);
		return EBTNodeResult::Succeeded;
	}
}

void UBTTask_EnemyMoveToActionLocation::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory,
	float DeltaSeconds)
{
	Super::TickTask(OwnerComp, NodeMemory, DeltaSeconds);
}
