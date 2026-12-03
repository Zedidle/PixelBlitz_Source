// Fill out your copyright notice in the Description page of Project Settings.


#include "Character/BasePXCharacter.h"

#include "AbilitySystemComponent.h"
#include "Animation/BasePXAnimInstance.h"
#include "AnimSequences/Players/PaperZDAnimPlayer.h"
#include "PaperFlipbookComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Core/PXGameInstance.h"
#include "Kismet/KismetMathLibrary.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "EnhancedInputComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "PXGameplayTags.h"
#include "Core/PXGameMode.h"
#include "Core/PXGameState.h"
#include "Controller/PXPlayerController.h"
#include "UI/Player/BasePlayerStatusWidget.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Camera/CameraComponent.h"
#include "Character/PXCharacterDataAsset.h"
#include "Components/PrimitiveComponent.h"
#include "Fight/Components/FightComponent.h"
#include "Fight/Components/StateComponent.h"
#include "Subsystems/PXAnimSubsystem.h"
#include "Character/Components/AbilityComponent.h"
#include "Character/Components/BuffComponent.h"
#include "Core/PXSaveGameSubsystem.h"
#include "Core/PXSaveGameSubSystemFuncLib.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameFramework/PlayerStart.h"
#include "GAS/PXASComponent.h"
#include "GeometryCollection/GeometryCollectionParticlesData.h"
#include "Input/PXInputComponent.h"
#include "Item/BaseInteractableItem.h"
#include "Item/Weapon/BaseWeapon.h"
#include "Components/Interactor/ActorInteractorComponentOverlap.h"
#include "Components/CapsuleComponent.h"
// ❗ PXPlayerState.h 只前向声明了 UMounteaDialogueManager，这里要转成 UObject* 就必须拿完整定义
#include "Components/MounteaDialogueManager.h"
#include "Interfaces/ActorInteractableInterface.h"
#include "Interfaces/ActorInteractorInterface.h"
#include "Interfaces/Core/MounteaDialogueManagerInterface.h"
#include "Kismet/GameplayStatics.h"
#include "Player/PXCharacterPlayerState.h"
#include "Player/PXPlayerState.h"
#include "Player/PXLocalPlayer.h"
#include "EngineUtils.h"
#include "Engine/Engine.h"
#include "Character/NPC/BaseNPC.h"
#include "Platform/BasePlatform.h"
#include "Settings/PXSettingsLocal.h"
#include "Settings/PXSettingsShared.h"
#include "Settings/Config/PXCameraSourceDataAsset.h"
#include "Settings/Config/PXCustomSettings.h"
#include "Settings/Config/PXForceFeedbackEffectDataAsset.h"
#include "Settings/Config/PXResourceDataAsset.h"
#include "Settings/Config/PXWidgetsDataAsset.h"
#include "Sound/SoundCue.h"
#include "Subsystems/AchievementSubsystem.h"
#include "Subsystems/DataTableSubsystem.h"
#include "Subsystems/TimerManagerFuncLib.h"
#include "UI/UIManager.h"
#include "Utilitys/CommonFuncLib.h"
#include "Utilitys/DebugFuncLab.h"
#include "Utilitys/GoldEconomyFuncLib.h"
#include "Utilitys/PXGameplayStatics.h"
#include "Utilitys/SoundFuncLib.h"
#include "Utilitys/UserWidgetFuncLib.h"


#define LOCTEXT_NAMESPACE "PX"

class UPXInputComponent;
class UDataTableSubsystem;

void ABasePXCharacter::LoadData()
{
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(DataAsset);
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(CachedASC);

	UGameInstance* GameInstance = GetGameInstance();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(GameInstance);

	UPXSaveGameSubsystem* SaveGameSubsystem = GameInstance->GetSubsystem<UPXSaveGameSubsystem>();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(SaveGameSubsystem);

	UPXMainSaveGame* MainSaveGame = SaveGameSubsystem->GetMainData();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(MainSaveGame);

	const FCharacterAttribute& Attribute = DataAsset->CharacterAttribute;

	CachedASC->SetAttributeValue(EPXAttribute::BasicMaxHP, Attribute.BasicMaxHP);
	CachedASC->SetAttributeValue(EPXAttribute::CurMaxHP, Attribute.BasicMaxHP);
	CachedASC->SetAttributeValue(EPXAttribute::HP, Attribute.BasicMaxHP);

	CachedASC->SetAttributeValue(EPXAttribute::BasicMaxEP, Attribute.BasicMaxEP);
	CachedASC->SetAttributeValue(EPXAttribute::CurMaxEP, Attribute.BasicMaxEP);
	CachedASC->SetAttributeValue(EPXAttribute::EP, Attribute.BasicMaxEP);
	
	CachedASC->SetAttributeValue(EPXAttribute::BasicRepelResist, Attribute.BasicRepelResist);
	CachedASC->SetAttributeValue(EPXAttribute::CurRepelResist, Attribute.BasicRepelResist);
	CachedASC->SetAttributeValue(EPXAttribute::BasicDashSpeed, Attribute.BasicDashSpeed);
	CachedASC->SetAttributeValue(EPXAttribute::CurDashSpeed, Attribute.BasicDashSpeed);
	CachedASC->SetAttributeValue(EPXAttribute::BasicDashCD, Attribute.BasicDashCD);
	CachedASC->SetAttributeValue(EPXAttribute::CurDashCD, Attribute.BasicDashCD);
	CachedASC->SetAttributeValue(EPXAttribute::BasicAirControl, Attribute.BasicAirControl);
	CachedASC->SetAttributeValue(EPXAttribute::CurAirControl, Attribute.BasicAirControl);
	CachedASC->SetAttributeValue(EPXAttribute::BasicSpeed, Attribute.BasicSpeed);
	CachedASC->SetAttributeValue(EPXAttribute::CurSpeed, Attribute.BasicSpeed);
	CachedASC->SetAttributeValue(EPXAttribute::BasicAcceleration, Attribute.BasicAcceleration);
	CachedASC->SetAttributeValue(EPXAttribute::CurAcceleration, Attribute.BasicAcceleration);
	CachedASC->SetAttributeValue(EPXAttribute::BasicJumpSpeed, Attribute.BasicJumpSpeed);
	CachedASC->SetAttributeValue(EPXAttribute::CurJumpSpeed, Attribute.BasicJumpSpeed);
	CachedASC->SetAttributeValue(EPXAttribute::BasicGravityScale, Attribute.BasicGravityScale);
	CachedASC->SetAttributeValue(EPXAttribute::CurGravityScale, Attribute.BasicGravityScale);
	CachedASC->SetAttributeValue(EPXAttribute::BasicJumpMaxHoldTime, Attribute.BasicJumpMaxHoldTime);
	CachedASC->SetAttributeValue(EPXAttribute::CurJumpMaxHoldTime, Attribute.BasicJumpMaxHoldTime);
	CachedASC->SetAttributeValue(EPXAttribute::BasicSight, Attribute.BasicSight);
	CachedASC->SetAttributeValue(EPXAttribute::CurSight, Attribute.BasicSight);
	CachedASC->SetAttributeValue(EPXAttribute::BasicAttackValue, Attribute.BasicAttackValue);
	CachedASC->SetAttributeValue(EPXAttribute::CurAttackValue, Attribute.BasicAttackValue);
	CachedASC->SetAttributeValue(EPXAttribute::BasicAttackCD, Attribute.BasicAttackCD);
	CachedASC->SetAttributeValue(EPXAttribute::CurAttackCD, Attribute.BasicAttackCD);
	CachedASC->SetAttributeValue(EPXAttribute::BasicRepelValue, Attribute.BasicRepelValue);
	CachedASC->SetAttributeValue(EPXAttribute::CurRepelValue, Attribute.BasicRepelValue);
	CachedASC->SetAttributeValue(EPXAttribute::BasicMaxJumpCount, Attribute.BasicMaxJumpCount);
	CachedASC->SetAttributeValue(EPXAttribute::CurMaxJumpCount, Attribute.BasicMaxJumpCount);
	CachedASC->SetAttributeValue(EPXAttribute::BasicBodySizeScale, 1.0f);
	CachedASC->SetAttributeValue(EPXAttribute::CurBodySizeScale, 1.0f);


#pragma region GAS
	// 覆盖式刷新：SwitchCharacter 会二次调用 LoadData，避免 InitEffects 累积导致 GE 重复应用
	InitEffects.Reset();
	InitEffects.Append(DataAsset->InitEffects);
	// AttributeSet 初始化
	if (UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponent())
	{
		for (auto Ability : DataAsset->InitAbilitiesToGive)
		{
			AbilitySystem->K2_GiveAbility(Ability);
		}

		FGameplayEffectContextHandle EffectContext = AbilitySystem->MakeEffectContext();
		EffectContext.AddSourceObject(this);
		
		for (auto Effect : InitEffects)
		{
			if (!Effect) continue;
			FGameplayEffectSpecHandle SpecHandle = AbilitySystem->MakeOutgoingSpec(
				Effect, 
				1.0f, 
				EffectContext
			);
        
			if (SpecHandle.IsValid())
			{
				// 应用效果到自身
				AbilitySystem->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
			}
		}	
	}
#pragma endregion
	
	
}


FVector ABasePXCharacter::GetSpriteForwardVector()
{
	if (GetSprite())
	{
		return GetSprite()->GetForwardVector();
	}

	return FVector::ForwardVector;
}

bool ABasePXCharacter::IsProjectileNormalAttack() const
{
	return DataAsset && DataAsset->NormalAttackType == EAttackType::Projectile;
}

float ABasePXCharacter::GetAttackHoldMoveSpeedSub() const
{
	if (!bAttackHolding)
	{
		return 0.0f;
	}

	// 远战（弓箭手蓄力箭）：原有路径始终生效
	if (IsProjectileNormalAttack())
	{
		return FMath::Max(0.0f, AttackHoldMoveSpeedSub);
	}

	// 近战蓄力：按 DataAsset 开关生效（默认关闭，蓄力期间移速无惩罚）
	return (DataAsset && DataAsset->bAttackHoldSlowDown) ? FMath::Max(0.0f, AttackHoldMoveSpeedSub) : 0.0f;
}

void ABasePXCharacter::RefreshAttackHoldingMoveSpeed()
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!Movement) return;

	float BaseMoveSpeed = CachedASC ? CachedASC->GetAttributeValue(EPXAttribute::CurSpeed) : Movement->MaxWalkSpeed;
	Movement->MaxWalkSpeed = FMath::Max(0.0f, BaseMoveSpeed - GetAttackHoldMoveSpeedSub());
}



void ABasePXCharacter::SetAnimPlayerPlaybackReversed(bool bReversed) const
{
	if (UPaperZDAnimInstance* LocalAnimInstance = GetAnimInstance())
	{
		if (UPaperZDAnimPlayer* AnimPlayer = LocalAnimInstance->GetPlayer())
		{
			AnimPlayer->PlaybackMode = bReversed ? EAnimPlayerPlaybackMode::Reversed : EAnimPlayerPlaybackMode::Forward;
		}
	}
}

void ABasePXCharacter::Tick_SaveFallingStartTime(float DeltaSeconds)
{
	if (GetCharacterMovement() && GetCharacterMovement()->IsFalling())
	{
		if (!PreFrameFalling)
		{
			PreFrameFalling = true;
			if (UWorld* World = GetWorld())
			{
				FallingStartTime = World->TimeSeconds;
			}
		}
	}
}

void ABasePXCharacter::Tick_SpriteRotation(float DeltaSeconds)
{
	UCharacterMovementComponent* MovementComponent = GetCharacterMovement();
	if (!MovementComponent || !GetSprite())
	{
		// SetAnimPlayerPlaybackReversed(false);
		return;
	}

	// 瞄准写权：瞄准方持有期间 Sprite 旋转归瞄准，漂移偏转让位
	if (bAimOverride)
	{
		DeltaBlendYaw = 0;
		GetSprite()->SetWorldRotation(FRotator(0, AimOverrideYaw, 0));
		return;
	}

	// 松弓归还：瞄准期间暂存的视角横移增量指数平滑还给 CurBlendYaw
	if (!FMath::IsNearlyZero(PendingBlendYaw))
	{
		const float K = FMath::Exp(-DeltaSeconds / FMath::Max(AimReleaseBlendTime, KINDA_SMALL_NUMBER));
		const float ReturnYaw = PendingBlendYaw * (1.f - K);
		PendingBlendYaw -= ReturnYaw;
		CurBlendYaw += ReturnYaw;
		if (FMath::IsNearlyZero(PendingBlendYaw))
		{
			PendingBlendYaw = 0.f;
		}
	}

	bool bAsserted = false;
	float TargetYaw = 0.f;

	FVector Acceleration = MovementComponent->GetCurrentAcceleration();

	FVector Velocity;
	if (Acceleration.IsZero())
	{
		Velocity = MovementComponent->Velocity;
	}
	else
	{
		Velocity = Acceleration;
	}

	float Dot_VelocityToCamera = FVector::DotProduct(Velocity.GetSafeNormal2D(MinDot_VelocityToCamera), GetVectorFaceToCamera().GetSafeNormal2D());
	float CP_VelocityToCamera_Z = FVector::CrossProduct(Velocity.GetSafeNormal2D(MinCP_VelocityToCamera), GetVectorFaceToCamera().GetSafeNormal2D()).Z;

	bool MoveForward = Dot_VelocityToCamera < -0.1f;
	bool MoveBack = Dot_VelocityToCamera > 0.1f;
	bool MoveLeft = CP_VelocityToCamera_Z < -0.01f;
	bool MoveRight = CP_VelocityToCamera_Z > 0.01f;

	if (MoveForward)
	{
		if (TurnRight)
		{
			TargetYaw = CurBlendYaw + FMath::GetMappedRangeValueClamped( FVector2D(0, -0.5), FVector2D(0, -45), Dot_VelocityToCamera);
			bAsserted = true;
		}
		else if (TurnLeft)
		{
			TargetYaw = CurBlendYaw + FMath::GetMappedRangeValueClamped( FVector2D(0, -0.5), FVector2D(-180, -135), Dot_VelocityToCamera);
			bAsserted = true;
		}
		else if (MoveRight)
		{
			TargetYaw = CurBlendYaw + FMath::GetMappedRangeValueClamped( FVector2D(0, -0.5), FVector2D(0, -45), Dot_VelocityToCamera);
			bAsserted = true;
		}
		else if (MoveLeft)
		{
			TargetYaw = CurBlendYaw + FMath::GetMappedRangeValueClamped( FVector2D(0, -0.5), FVector2D(-180, -135), Dot_VelocityToCamera);
			bAsserted = true;
		}
	}
	else if (MoveBack)
	{
		if (TurnRight)
		{
			TargetYaw = CurBlendYaw + FMath::GetMappedRangeValueClamped( FVector2D(0, 0.5), FVector2D(180, 135), Dot_VelocityToCamera);
			bAsserted = true;
		}
		else if (TurnLeft)
		{
			TargetYaw = CurBlendYaw + FMath::GetMappedRangeValueClamped( FVector2D(0, 0.5), FVector2D(0, 45), Dot_VelocityToCamera);
			bAsserted = true;
		}
		else if (MoveRight)
		{
			TargetYaw = CurBlendYaw + FMath::GetMappedRangeValueClamped( FVector2D(0, 0.5), FVector2D(180, 135), Dot_VelocityToCamera);
			bAsserted = true;
		}
		else if (MoveLeft)
		{
			TargetYaw = CurBlendYaw + FMath::GetMappedRangeValueClamped( FVector2D(0, 0.5), FVector2D(0, 45), Dot_VelocityToCamera);
			bAsserted = true;
		}
	}
	else
	{
		if (MoveRight)
		{
			TargetYaw = CurBlendYaw;
			bAsserted = true;
		}
		else if (MoveLeft)
		{
			TargetYaw = CurBlendYaw + 180;
			bAsserted = true;
		}
	}

	
	if (DeltaBlendYaw > 0.1f)
	{
		TurnLeft = true;
		TurnRight = false;
	}
	else if (DeltaBlendYaw < -0.1f)
	{
		TurnLeft = false;
		TurnRight = true;
	}
	DeltaBlendYaw = 0;

	// 松弓残差：从瞄准朝向指数滑回漂移朝向（残差相对漂移断言值记账，静止时相对上一帧漂移基准），只动贴图，不影响镜头/输入坐标系
	if (bAsserted || !FMath::IsNearlyZero(AimRemainYaw))
	{
		if (!FMath::IsNearlyZero(AimRemainYaw))
		{
			AimRemainYaw *= FMath::Exp(-DeltaSeconds / FMath::Max(AimReleaseBlendTime, KINDA_SMALL_NUMBER));
			if (FMath::IsNearlyZero(AimRemainYaw, 0.01f))
			{
				AimRemainYaw = 0.f;
			}
		}

		const float BaseYaw = bAsserted ? TargetYaw : LastSpriteBaseYaw;
		GetSprite()->SetWorldRotation(FRotator(0, BaseYaw + AimRemainYaw, 0));

		if (bAsserted)
		{
			LastSpriteBaseYaw = TargetYaw;
		}
	}
}

void ABasePXCharacter::Tick_SpringArmMotivation(float DeltaSeconds)
{
	if (!GetCharacterMovement()) return;
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(SpringArm)

	UPXSettingsShared* SettingsShared = UPXGameplayStatics::GetSettingsShared(GetWorld());
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(SettingsShared)

	FVector Velocity = GetCharacterMovement()->Velocity;
	
	CurDot_VelocityToCamera = FMath::Lerp(CurDot_VelocityToCamera, FVector::DotProduct(GetVectorFaceToCamera(), Velocity.GetSafeNormal()), DeltaSeconds);

	// 镜头偏转
	float yaw = FVector::DotProduct(GetRightVectorWithBlendYaw(), Velocity.GetSafeNormal()) * 5 + CurBlendYaw - 90;
	SpringArm->SetRelativeRotation(FRotator(CurBlendPitch, yaw, 0));

	
	// 镜头偏移
	if (Velocity.Size() > 0)
	{
		// 朝向 / 反向 摄像机的偏移削减比例
		float DeOffsetPercent = 0.3 * FMath::Abs(CurDot_VelocityToCamera);
		Velocity *= 1 - DeOffsetPercent;

		switch (SettingsShared->GetCameraFollowMode())
		{
		case ECameraFollowMode::Preview: // 镜头前瞻
			{
				Velocity *= FrontViewFactor;
				// 设置
				float PreviewCameraFactor = 0.9;
				float VelocitySize = FMath::Pow(Velocity.Size(), PreviewCameraFactor);
				// 假设视角是90°
				FVector Offset = Velocity.GetSafeNormal() * FMath::Min(VelocitySize, CurSpringArmLength / 3);
				AddCameraOffset(FName("Move"), Offset);
				break;
			}
		case  ECameraFollowMode::Behind: // 镜头跟随
			{
				Velocity *= FollowViewFactor;
				// 设置
				float FollowCameraFactor = 0.8;
				float VelocitySize = FMath::Pow(Velocity.Size(), FollowCameraFactor);
				SpringArm->CameraLagSpeed = VelocitySize / 6 + 1;
				FVector Offset = Velocity.GetSafeNormal() * VelocitySize;
				AddCameraOffset(FName("Move"), Offset);
				break;
			}
		}
	}
	else
	{
		RemoveCameraOffset(FName("Move"));
	}


	// 对话镜头：把锚点移向玩家与 NPC 之间，并平滑拉近视距
	if (DialogueCameraTargetActor.IsValid())
	{
		const FVector Anchor = FMath::Lerp(GetActorLocation(), DialogueCameraTargetActor->GetActorLocation(), DialogueCameraFocusFactor);
		AddCameraOffset(FName("Dialogue"), Anchor - GetActorLocation());
		CurDialogueSpringArmFactor = FMath::Lerp(CurDialogueSpringArmFactor, DialogueSpringArmLengthFactor, FMath::Clamp(DeltaSeconds * 4.f, 0.f, 1.f));
	}
	else
	{
		RemoveCameraOffset(FName("Dialogue"));
		CurDialogueSpringArmFactor = FMath::Lerp(CurDialogueSpringArmFactor, 1.f, FMath::Clamp(DeltaSeconds * 4.f, 0.f, 1.f));
	}

	TArray<FVector> OffsetValues;
	CameraOffsetMap.GenerateValueArray(OffsetValues);
	
	// 一般都是计算水平偏移，与Z无关
	FVector NewTargetCameraOffset;
	if (UCommonFuncLib::CalAverageByArray<FVector>(OffsetValues, NewTargetCameraOffset))
	{
		CurCameraOffset = FMath::Lerp(CurCameraOffset, NewTargetCameraOffset, SettingsShared->GetCameraOffsetSpeed() * DeltaSeconds);
// 		GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::White,
// FString::Printf(TEXT("Tick_SpringArmMotivation NewTargetCameraOffset: %s, CurCameraOffset: %s, alpha: %f"), 
// 	*NewTargetCameraOffset.ToString(), *CurCameraOffset.ToString(), SettingsShared->GetCameraOffsetSpeed() * DeltaSeconds));
	}
	else
	{
		CurCameraOffset = FMath::Lerp(CurCameraOffset, FVector(0), SettingsShared->GetCameraOffsetSpeed() * DeltaSeconds);
	}
	
	
	FVector NewSpringArmLocation = GetActorLocation() + CurCameraOffset;
	NewSpringArmLocation.Z = FMath::Lerp(PreSpringArmZ, NewSpringArmLocation.Z, 0.1);
	
	SpringArm->SetWorldLocation(NewSpringArmLocation);
	PreSpringArmZ = NewSpringArmLocation.Z;
	
	// 攻击命中导致的视野下降
	if (AttackHitComboNum > 0)
	{
		SpringArm->TargetArmLength = UKismetMathLibrary::Lerp( SpringArm->TargetArmLength,
			CurSpringArmLength * CurDialogueSpringArmFactor * FMath::Max(0.75, 1 - AttackHitComboNum * 0.05),0.08);
	}
	else
	{
		SpringArm->TargetArmLength = UKismetMathLibrary::Lerp(SpringArm->TargetArmLength, CurSpringArmLength * CurDialogueSpringArmFactor, 0.06);
	}
}

void ABasePXCharacter::AddCameraOffset(FName OffsetName, FVector Offset, float SustainTime)
{
	if (CameraOffsetMap.Contains(OffsetName))
	{
		CameraOffsetMap[OffsetName] = Offset;
	}
	else
	{
		CameraOffsetMap.Add(OffsetName, Offset);
	}

	if (SustainTime > 0)
	{
		UTimerManagerFuncLib::SetDelaySafe(GetWorld(), this, &ABasePXCharacter::RemoveCameraOffset, SustainTime, OffsetName);
	}
}

void ABasePXCharacter::RemoveCameraOffset(FName OffsetName)
{
	if (CameraOffsetMap.Contains(OffsetName))
	{
		CameraOffsetMap.Remove(OffsetName);
	}
}

void ABasePXCharacter::SetDialogueCameraFocus(AActor* TargetNPC)
{
	DialogueCameraTargetActor = TargetNPC;
}

void ABasePXCharacter::ClearDialogueCameraFocus()
{
	DialogueCameraTargetActor = nullptr;
	// 立刻移除对话偏移，让 Tick 里的 Lerp 平滑收回
	RemoveCameraOffset(FName("Dialogue"));
}


void ABasePXCharacter::LoadAbility_Implementation()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(ASC);
	
	UGameInstance* GameInstance = GetGameInstance();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(GameInstance)
	
	UDataTableSubsystem* DataTableManager = GameInstance->GetSubsystem<UDataTableSubsystem>();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(DataTableManager)

	// 暂且什么都不用做 
	
}

ABasePXCharacter::ABasePXCharacter(const FObjectInitializer& ObjectInitializer)
	:Super(ObjectInitializer)
{
	FightComponent = CreateDefaultSubobject<UFightComponent>(TEXT("FightComponent"));
	AbilityComponent = CreateDefaultSubobject<UAbilityComponent>(TEXT("AbilityComponent"));
	BuffComponent = CreateDefaultSubobject<UBuffComponent>(TEXT("BuffComponent"));
	// Mountea 交互发起方（Overlap 版）：靠玩家胶囊体和 NPC 的 Box 重叠来发现目标，
	// 与 B_InteractionExample_Character 同一套做法。胶囊的注册在 BeginPlay 里做。
	InteractorComponent = CreateDefaultSubobject<UActorInteractorComponentOverlap>(TEXT("InteractorComponent"));

	// 自带 ASC + 属性集（对齐 ABaseEnemy 的做法）：没有 PlayerState 的角色也能读写属性
	OwnedASC = CreateDefaultSubobject<UPXASComponent>(TEXT("OwnedASC"));
	OwnedASC->SetIsReplicated(true);
	OwnedAttributeSet = CreateDefaultSubobject<UPXAttributeSet>(TEXT("OwnedAttributeSet"));

	// Possess 之前（对话/NPC 生成的展示角色）也允许跑移动物理（重力下落）；
	// 有 Controller 的正常玩家不受该标志影响
	if (UCharacterMovementComponent* CMC = GetCharacterMovement())
	{
		CMC->bRunPhysicsWithNoController = true;
	}
	SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
	SpringArm->bDoCollisionTest = false;
	SpringArm->bEnableCameraLag = true;
	SpringArm->bEnableCameraRotationLag = true;
	SpringArm->CameraLagSpeed = 10.f;
	SpringArm->CameraRotationLagSpeed = 10.f;
	SpringArm->CameraLagMaxDistance = 5.f;
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(SpringArm);
	
	JumpMaxCount = 9999;

	if (GetSprite())
	{
		GetSprite()->CastShadow = true;
	}
}

void ABasePXCharacter::BeginPlay()
{
	// Mountea 交互（Overlap 版）：把玩家胶囊登记成探测体，走近 NPC 的 Box 才能被发现。
	//
	// ❗ 必须放在 Super::BeginPlay() 之前：Interactor 组件的 BeginPlay 里会走
	//    SetState(EIS_Awake) → ProcessStateChanged() → BindCollisions()，
	//    只有那一刻已经在 CollisionShapes 里的组件才会被绑上 OnComponentBeginOverlap 委托。
	//    （B_InteractionExample_Character 走的是面板里的 Override Collision Components，同一条路。）
	if (InteractorComponent)
	{
		if (UCapsuleComponent* Capsule = GetCapsuleComponent())
		{
			InteractorComponent->AddCollisionComponent(Capsule);
		}
	}

	// 没有 PlayerState 的角色：激活自带的 ASC，否则 SpawnedAttributes 为空，属性读写全部无效
	if (OwnedASC && GetPlayerState() == nullptr)
	{
		OwnedASC->InitAbilityActorInfo(this, this);
	}

	Super::BeginPlay();

	// 莫名其妙在构造函数生成的会失效
	StateComponent = NewObject<UStateComponent>(this, TEXT("StateComponent"));
	if (StateComponent)
	{
		StateComponent->RegisterComponent();
	}

	InitScale = GetActorScale3D();

	if (SpringArm)
	{
		PreSpringArmZ = SpringArm->GetComponentLocation().Z;
	}
	
	if (GetCharacterMovement())
	{
		// 启动时动画状态显式归零：地面开始的角色永远不会触发 Landed()，
		// 若 AnimBP 的默认值/初始状态是浮空，会一直卡在跳跃/下落动画
		SetFalling(GetCharacterMovement()->IsFalling());
		SetJumping(false, 0);
		SetLanding(false, 0);
		SetMoving(false);

		GetCharacterMovement()->AirControlBoostVelocityThreshold = 600;
		GetCharacterMovement()->AirControlBoostMultiplier = 10.0f;
	}

	CachedASC = Cast<UPXASComponent>(GetAbilitySystemComponent());
	if (CachedASC)
	{
		if (const UPXAttributeSet* PXAttributeSet = CachedASC->GetSet<UPXAttributeSet>())
		{
			PXAttributeSet->OnPXAttributeChange.AddDynamic(this, &ThisClass::OnAttributeChanged);
		}
	}
	
	LoadData();
	LoadWeapon();
	
	UGameplayMessageSubsystem& MessageSubsystem = UGameplayMessageSubsystem::Get(this);
	ListenerHandle_OnLevelLoading = MessageSubsystem.RegisterListener(PXGameplayTags::GameplayFlow_OnLevelLoading, this, &ThisClass::OnLevelLoading);
	ListenerHandle_OnLevelLoaded = MessageSubsystem.RegisterListener(PXGameplayTags::GameplayFlow_OnLevelLoaded, this, &ThisClass::OnLevelLoaded);
	
	if (AbilityComponent)
	{
		AbilityComponent->InitAbilities();
	}
}

void ABasePXCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Super::EndPlay(EndPlayReason);

	UTimerManagerFuncLib::CancelDelay(this, "ABasePXCharacter::SetScale");
	
	OnPlayerAttackStart.RemoveAll(this);
	OnPlayerDie.RemoveAll(this);
	
	ListenerHandle_OnLevelLoading.Unregister();
	ListenerHandle_OnLevelLoaded.Unregister();
	
	// RemoveAll（而非 RemoveDynamic）：同时清除 C++ 绑定与蓝图 Bind Event 的绑定。
	// PlayerState 的 AttributeSet 是持久对象，旧角色销毁后若残留绑定，
	// 下一次属性广播（如 SetHP）会调进已销毁对象 → 0xC0000005。
	// 需同时覆盖 PlayerState 的 ASC 与角色自带的 OwnedASC（Possess 前后分别绑定过）。
	auto UnbindAttributeChange = [this](UPXASComponent* ASC)
	{
		if (ASC)
		{
			if (const UPXAttributeSet* AttributeSet = ASC->GetSet<UPXAttributeSet>())
			{
				const_cast<UPXAttributeSet*>(AttributeSet)->OnPXAttributeChange.RemoveAll(this);
			}
		}
	};
	// 绑定分布在两个来源：BeginPlay 用 GetSet<UPXAttributeSet>()，
	// PossessedBy/OnRep 用 GetAttributeSet()（AttributeSetBase）——解绑必须两路都清
	if (UPXAttributeSet* AttributeSet = AttributeSetBase.Get())
	{
		AttributeSet->OnPXAttributeChange.RemoveAll(this);
	}
	UnbindAttributeChange(CachedASC);
	UnbindAttributeChange(OwnedASC);
}

void ABasePXCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	// 蓝图侧 Possess 切换角色时，同步 Controller 的角色缓存（OnCharacterControl / CanPause 依赖它）
	if (APXPlayerController* PXPC = Cast<APXPlayerController>(NewController))
	{
		if (PXPC->PXCharacter != this)
		{
			PXPC->PXCharacter = this;
		}
	}

	// ASC 挂在 PlayerState 上，Possess 之后才可用：通知 StateComponent 重新解析，
	// 否则动态生成的角色 CachedASC 会一直为空。
	if (StateComponent)
	{
		StateComponent->RefreshASC();
	}

	CachedASC = Cast<UPXASComponent>(GetAbilitySystemComponent());

	// 切换角色场景：ASC 挂在 PlayerState 上（Owner != this），把 Avatar 重定向到新 Pawn，
	// 否则属性/GE/GameplayCue 仍指向旧角色
	if (CachedASC && CachedASC->GetOwner() && CachedASC->GetOwner() != this)
	{
		CachedASC->InitAbilityActorInfo(CachedASC->GetOwner(), this);
	}

	if (CachedASC)
	{
		if (UPXAttributeSet* PXAttributeSet = GetAttributeSet())
		{
			PXAttributeSet->OnPXAttributeChange.AddDynamic(this, &ThisClass::OnAttributeChanged);
		}
	}
}

void ABasePXCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();

	// 客户端：PlayerState 是复制到达的，此时 BeginPlay 早已执行完毕
	if (StateComponent)
	{
		StateComponent->RefreshASC();
	}

	CachedASC = Cast<UPXASComponent>(GetAbilitySystemComponent());
	if (CachedASC)
	{
		if (UPXAttributeSet* PXAttributeSet = GetAttributeSet())
		{
			PXAttributeSet->OnPXAttributeChange.AddDynamic(this, &ThisClass::OnAttributeChanged);
		}
	}
}

bool ABasePXCharacter::SelfCanJump_Implementation()
{
	if (bDashing)
	{
		return false;
	}
	if (bJumping)
	{
		return false;
	}
	if (CurJumpCount >= MaxJumpCount)
	{
		return false;
	}
	return true;
}

void ABasePXCharacter::JumpStart_Implementation()
{
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(CachedASC)
	CachedASC->TryActivateAbilityByTagName("Ability.Jump");
}

ABasePlatform* ABasePXCharacter::ResolvePlatformActor(const FHitResult* Hit) const
{
	if (Hit)
	{
		if (ABasePlatform* Platform = Cast<ABasePlatform>(Hit->GetActor()))
		{
			return Platform;
		}

		if (const UPrimitiveComponent* HitComponent = Hit->GetComponent())
		{
			if (ABasePlatform* Platform = Cast<ABasePlatform>(HitComponent->GetOwner()))
			{
				return Platform;
			}
		}
	}

	if (const UPrimitiveComponent* MovementBase = GetMovementBase())
	{
		return Cast<ABasePlatform>(MovementBase->GetOwner());
	}

	return nullptr;
}

void ABasePXCharacter::Jump()
{
	if (CurJumpCount == 0)
	{
		JumpTakeoffPlatform = ResolvePlatformActor();
	}

	Super::Jump();
	SetJumping(true);

	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(CachedASC)
	CachedASC->TryActivateAbilityByTagName("Ability.StepOnHead");
}

void ABasePXCharacter::OnJumped_Implementation()
{
	CurJumpCount++;
	if (CurJumpCount == 1)
	{
		JumpStartTime = UKismetSystemLibrary::GetGameTimeInSeconds(GetWorld());
	}
	if (GetCharacterMovement())
	{
		
		if (GetCharacterMovement()->IsWalking())
		{
			if (USoundCue* SC = DataAsset->JumpSoundOnGround.LoadSynchronous())
			{
				USoundFuncLib::PlaySoundAtLocation(SC, GetActorLocation());
			}
		}
		else
		{
			if (USoundCue* SC = DataAsset->JumpSoundInAir.LoadSynchronous())
			{
				USoundFuncLib::PlaySoundAtLocation(SC, GetActorLocation());
			}
		}
	}
}

void ABasePXCharacter::Falling()
{
	Super::Falling();
	SetFalling(true);
}


void ABasePXCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);

	ABasePlatform* LandingPlatform = ResolvePlatformActor(&Hit);

	if (AbilityComponent)
	{
		AbilityComponent->OnLanding();
		if (JumpTakeoffPlatform.IsValid() && LandingPlatform && JumpTakeoffPlatform.Get() != LandingPlatform)
		{
			AbilityComponent->OnCrossPlatformLanding();
		}
	}

	if (LandingPlatform)
	{
		LandingPlatform->OnPlayerLand();
	}
	
	if (DataAsset && DataAsset->LandedSound)
	{
		USoundFuncLib::PlaySoundAtLocation(DataAsset->LandedSound.Get(), GetActorLocation());
	}
	
	SetLanding(true);
	SetJumping(false);
	SetFalling(false);
	CurJumpCount = 0;

	if (const UPXCustomSettings* CustomSettings = GetDefault<UPXCustomSettings>())
	{
		if (UPXCameraResourceDataAsset* DA = CustomSettings->CameraResourceDataAsset.LoadSynchronous())
		{
			UGameplayStatics::PlayWorldCameraShake(GetWorld(), DA->PlayerLandedShake, GetActorLocation(), 0.0f, 500.0f, 0.0f, true);
		}
	}
	
	if (bDead)
	{
		if (GetCharacterMovement())
		{
			GetCharacterMovement()->DisableMovement();
		}
	}
	
#pragma region 舞空术成就
	if (JumpStartTime > 0 && UKismetSystemLibrary::GetGameTimeInSeconds(GetWorld()) - JumpStartTime > 10.0f)
	{
		if (UAchievementSubsystem* AchievementSubsystem = UAchievementSubsystem::GetInstance(this))
		{
			AchievementSubsystem->CompleteAchievement("10");
		}
	}
	JumpStartTime = 0;
	JumpTakeoffPlatform.Reset();
#pragma endregion
}

void ABasePXCharacter::LoadWeapon(TSubclassOf<ABaseWeapon> WeaponClass)
{
	UWorld* World = GetWorld();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(World);
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(CachedASC);
	
	if (WeaponClass)
	{
		Weapon = World->SpawnActor<ABaseWeapon>(WeaponClass);
	}
	else
	{
		if (DataAsset && DataAsset->WeaponClass)
		{
			Weapon = World->SpawnActor<ABaseWeapon>(DataAsset->WeaponClass);
		}
	}
	if (Weapon)
	{
		FAttachmentTransformRules Rules(EAttachmentRule::KeepRelative, false);
		Weapon->AttachToActor(this, Rules);
		Weapon->SetCharacterOwner(this);

		// 附加基础攻击力
		CachedASC->ModifyAttributeValue(EPXAttribute::BasicAttackValue,Weapon->GetWeaponDamage());
		if (BuffComponent)
		{
			BuffComponent->UpdateAttribute(EPXAttribute::CurAttackValue);
		}
	}
}


void ABasePXCharacter::ReadyToStart_Implementation()
{
	if (AbilityComponent)
	{
		AbilityComponent->LoadAbilities();
	}
	if (BuffComponent)
	{
		BuffComponent->SetBuffStateWidgetVisibility(ESlateVisibility::HitTestInvisible);
	}
	// 金币为剑/风：开局带入金币即时挂攻击/移速阶梯加成（CarryGoldFromBankAtRunStart 时角色可能未生成，此处兜底）
	UGoldEconomyFuncLib::RefreshGoldSwordBuff(this);
	UGoldEconomyFuncLib::RefreshGoldWindBuff(this);
}

int ABasePXCharacter::GetAttackDamage_Implementation()
{
	int AttackDamagePlus = AbilityComponent ? AbilityComponent->GetAttackDamagePlusRealtime() : 0;

	const int BaseDamage = AttackDamagePlus + (CachedASC ? static_cast<int>(CachedASC->GetAttributeValue(EPXAttribute::CurAttackValue)) : 1);

	// 近战蓄力乘区：入场 1.3 倍 → 满蓄 1.5 倍（释放瞬间锁存，攻击结束/被打断后回归 1）
	const float ChargeDamageMultiplier = GetAttackChargeDamageMultiplier();
	if (ChargeDamageMultiplier <= 1.f)
	{
		return BaseDamage;
	}

	return FMath::RoundToInt(BaseDamage * ChargeDamageMultiplier);
}

FVector ABasePXCharacter::GetAttackRepel_Implementation() 
{
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN_VAL(CachedASC, FVector::ZeroVector)
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN_VAL(AbilityComponent, FVector::ZeroVector)

	float RepelValue = CachedASC->GetAttributeValue(EPXAttribute::CurRepelValue);
	if (Weapon)
	{
		RepelValue += Weapon->GetRepelPower();
	}

	FVector V = GetVelocity();
	FVector RepelByVelocity = {
		(V.X < 0 ? -1 : 1) * FMath::Pow(FMath::Abs(V.X), 0.9),
		(V.Y < 0 ? -1 : 1) * FMath::Pow(FMath::Abs(V.Y), 0.9),
		 (V.Z < 0 ? -1 : 1) * FMath::Pow(FMath::Abs(V.Z), 0.8)
	};
	
	FVector SpriteForwardVector = GetSpriteForwardVector();
	FVector Result = {
		SpriteForwardVector.X * RepelValue,
		SpriteForwardVector.Y * RepelValue,
		RepelValue
	};

	Result += RepelByVelocity * VelocityRepelFactor;

	return Result;
}

void ABasePXCharacter::Revive_Implementation()
{
	// 金币替身每条命一次：原地复活/复活点复活均汇到此处，复活即恢复可用
	bGoldSubstituteUsedThisLife = false;
	// 替身触发时消耗掉了 Buff 图标，复活且本局仍选中该天赋则恢复 HUD 显示（对应 InitTalents 的 InitBuffOnWidget）
	if (UGoldEconomyFuncLib::HasGoldSubstituteTalent(this) && BuffComponent)
	{
		BuffComponent->AddBuffByTag(TAG("Ability.GoldSubstitute"));
	}

	if (StateComponent)
	{
		StateComponent->SetHP(StateComponent->GetMaxHP());
		StateComponent->SetEP(StateComponent->GetMaxEP() * 0.5);
		
	}
	CheckNearDeath();
	
	if (GetCharacterMovement())
	{
		GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	}
	SetDead(false);
	SetDashing(false);
	SetFalling(true);
	GetCharacterMovement()->SetMovementMode(MOVE_Falling);

	if (APXPlayerController* PC = GetController<APXPlayerController>())
	{
		PC->OnCharacterControl(true);
	}
}

UAbilitySystemComponent* ABasePXCharacter::GetAbilitySystemComponent() const
{
	if(const APXCharacterPlayerState* CharacterPlayerState = Cast<APXCharacterPlayerState>(GetPlayerState()))
	{
		return CharacterPlayerState->GetAbilitySystemComponent();
	}

	// 没有 PlayerState 的角色回退到自带 ASC，避免返回空导致蓝图 Accessed None / LoadData 跳过
	return OwnedASC;
}


UPXAttributeSet* ABasePXCharacter::GetAttributeSet() const
{
	return AttributeSetBase.Get();
}

FVector ABasePXCharacter::GetRightVectorWithBlendYaw()
{
	return FRotator(0, CurBlendYaw,0 ).RotateVector(FVector(1,0,0));
}

FVector ABasePXCharacter::GetVectorFaceToCamera()
{
	// return FRotator(0, CurBlendYaw + 90,0 ).RotateVector(FVector(1,0,0));
	return FRotator(CurBlendPitch, CurBlendYaw + 90,0 ).RotateVector(FVector(1,0,0));
}


bool ABasePXCharacter::GetIsAttacking()
{
	return bInAttackEffect || bAttackHolding;
}

bool ABasePXCharacter::GetIsDefending()
{
	return false;
}


void ABasePXCharacter::CameraOffset_BulletTime(float SustainTime, FVector CameraOffset, float GlobalTimeRate)
{
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(Camera);
	FVector TempOffset;
	if (CameraOffset.IsZero())
	{
		TempOffset = 0.2 * (GetActorLocation() - Camera->GetComponentLocation());
	}
	else
	{
		TempOffset = CameraOffset;
	}
	AddCameraOffset(FName("BulletTime"), TempOffset, SustainTime);
	
	UGameplayStatics::SetGlobalTimeDilation(GetWorld(), GlobalTimeRate);
	UTimerManagerFuncLib::SetDelaySafe(GetWorld(), this, [](ABasePXCharacter* Character){ UGameplayStatics::SetGlobalTimeDilation(Character->GetWorld(), 1.0f); }, SustainTime);
}

void ABasePXCharacter::OutOfControl(float SustainTime)
{
	if (GetCharacterMovement())
	{
		GetCharacterMovement()->MaxWalkSpeed = 0;
	}

	UWorld* World = GetWorld();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(World);

	FName TimerName = FName(GetName() + "_OutOfControl");
	UTimerManagerFuncLib::SetRetriggerableDelay(GetWorld(), TimerName,[WeakThis = TWeakObjectPtr(this)]{
		if (!WeakThis.IsValid()) return;
		if (!WeakThis->CachedASC) return;
		if (!WeakThis->GetCharacterMovement()) return;

		WeakThis->GetCharacterMovement()->MaxWalkSpeed = WeakThis->CachedASC->GetAttributeValue(EPXAttribute::CurSpeed);
		
	}, SustainTime);
}

FVector ABasePXCharacter::GetDashSpeed()
{
	float DashSpeed = GetDashSpeedValue();
   	if (DashSpeed <= 0) return FVector(0);
	UCharacterMovementComponent* MovementComponent = GetCharacterMovement();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN_VAL(MovementComponent, FVector::ZeroVector);
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN_VAL(AbilityComponent, FVector::ZeroVector);
	
	FVector Result = DashSpeed * GetDashDirection();
	FVector MovementVelocity = GetCharacterMovement()->Velocity;
	Result.X = Result.X * DashInitSpeedPercent + MovementVelocity.X * DashNewDirSpeedPercent;
	Result.Y = Result.Y * DashInitSpeedPercent + MovementVelocity.Y * DashNewDirSpeedPercent;
	Result.Z += MovementVelocity.Z * 0.1;

	// 属性引导优化
	return Result;
}

void ABasePXCharacter::SetDead(bool V)
{
	bDead = V;
	UPXAnimSubsystem::SetAnimInstanceProperty(GetAnimInstance(), FName(TEXT("bDead")), V);

	if (V)
	{
		// 死亡打断蓄力（含空中缓存）
		bAttackInputDown = false;
		CancelAttackHold(false);
	}

	if(GetCharacterMovement())
	{
		GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	}
}

void ABasePXCharacter::SetHurt(const bool V, const float duration)
{
	bHurt = V;
	UPXAnimSubsystem::SetAnimInstanceProperty(GetAnimInstance(), FName(TEXT("bHurt")), V);

	if (!bHurt) return;

	// 受击打断蓄力（含空中缓存）
	CancelAttackHold(false);

	if (duration > 0)
	{
		UTimerManagerFuncLib::SetDelaySafe(GetWorld(), this, &ABasePXCharacter::SetHurt, duration, false, 0);
	}
}

void ABasePXCharacter::SetJumping(bool V, float time)
{
	bJumping = V;
	UPXAnimSubsystem::SetAnimInstanceProperty(GetAnimInstance(), FName(TEXT("bJumping")), V);
	
	if (!bJumping) return;

	UTimerManagerFuncLib::SetDelaySafe(GetWorld(), this, &ABasePXCharacter::SetJumping, time, false, 0);
}

void ABasePXCharacter::SetFalling(bool V)
{
	bFalling = V;
	UPXAnimSubsystem::SetAnimInstanceProperty(GetAnimInstance(), FName(TEXT("bFalling")), V);
}

void ABasePXCharacter::SetLanding(bool V, float time)
{
	bLanding = V;
	UPXAnimSubsystem::SetAnimInstanceProperty(GetAnimInstance(), FName(TEXT("bLanding")), V);

	if (!bLanding) return;

	PreFrameFalling = false;
	UTimerManagerFuncLib::SetDelaySafe(GetWorld(), this, &ABasePXCharacter::SetLanding, time, false, 0);
}

void ABasePXCharacter::CheckNearDeath_Implementation()
{
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(StateComponent)
	const UPXCustomSettings* Settings = GetDefault<UPXCustomSettings>();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(Settings)

	const UPXWidgetsDataAsset* WidgetsDataAsset = Settings->WidgetsDataAsset.LoadSynchronous();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(WidgetsDataAsset)

	if (WidgetsDataAsset->NearDeathWidgetClass)
	{
		if (StateComponent->GetHPPercent() < 0.3)
		{
			UUserWidgetFuncLib::AddWidget(WidgetsDataAsset->NearDeathWidgetClass, ESlateVisibility::HitTestInvisible, false);
		}
		else
		{
			UUserWidgetFuncLib::HideWidget(WidgetsDataAsset->NearDeathWidgetClass);
		}
	}
}

void ABasePXCharacter::OnHPChanged(int32 OldValue, int32 NewValue)
{
	if (bDead) return;
	if (OldValue == NewValue) return;
	if (!IsValid(Owner)) return;

	UPXGameInstance* GameInstance = GetGameInstance<UPXGameInstance>();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(GameInstance);
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(StateComponent)

	int ChangedValue = OldValue - NewValue;
	float ChangedHPPercent = static_cast<float>(ChangedValue) / StateComponent->GetMaxHP();
	
	const UPXCustomSettings* CustomSettings = GetDefault<UPXCustomSettings>();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(CustomSettings)
	UPXForceFeedbackEffectDataAsset* ForceFeedbackEffectDataAsset = CustomSettings->ForceFeedbackEffectDataAsset.LoadSynchronous();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(ForceFeedbackEffectDataAsset)

	// 金币替身（Ability.GoldSubstitute）：致命伤时消耗金币抵缺口保 1 HP。
	// 判定 = ChosenTalents 含天赋 Tag + 该命未消耗（bGoldSubstituteUsedThisLife）；游戏内天赋界面选中即生效。
	// Talent 表 Timing 列填「死亡时」仅作配表语义标注，本逻辑不读 FTalent、也不挂 EAbilityTiming::Dying：
	// 标准 Dying 派发点在下方 SetDead(true) 之后（AbilityComponent::OnDying），死亡已提交且拿不到 HP 变化值，
	// 救不回也算不出缺口。拦截必须早于下方 PlayerDie 力反馈与 SetDead(true)。
	// 缺口 = 伤害 - (OldValue - 1)（设计公式「伤害 - (当前HP - 1)」）。真实伤害由 DecreaseHP 在把 HP
	// floor 到 0 之前记录进 StateComponent->PendingLethalDamage（属性层只看得到 floor 后的减量，超额伤害丢失）。
	// 跌落死亡不抵扣（与复活排除共用 DieByFalling 标志）；不足即死亡、机会作废、金币不动（TrySpendGold 事务性）。
	if (NewValue <= 0 && !StateComponent->DieByFalling
		&& !bGoldSubstituteUsedThisLife
		&& UGoldEconomyFuncLib::HasGoldSubstituteTalent(this))
	{
		// 伤害取 DecreaseHP 记录的真实值；兜底用 OldValue - NewValue（= OldValue，因 NewValue 已 floor 0）
		int32 Damage = OldValue - NewValue;
		if (StateComponent->PendingLethalDamage > 0)
		{
			Damage = StateComponent->PendingLethalDamage;
			StateComponent->PendingLethalDamage = 0;
		}
		const int32 Shortfall = FMath::Max(1, Damage - (OldValue - 1));

		if (UGoldEconomyFuncLib::TrySpendGold(this, Shortfall))
		{
			bGoldSubstituteUsedThisLife = true;
			// SetHP(1) 递归进入本函数：此时 bDead 仍为 false，NewValue=1 走恢复分支并自然置 HasOneHealthPoint
			StateComponent->SetHP(1);
			// 消耗掉本命的替身 Buff 图标；复活时（Revive_Implementation）若本局仍选中则恢复
			if (BuffComponent)
			{
				BuffComponent->RemoveBuff(FName("Ability.GoldSubstitute"));
			}
			// 刷新 HUD 随身钱包显示（TrySpendGold 只改 MainData，不触发捡金币的刷新链路）。
			// 与金币拾取流程逐字一致：RefreshGoldNum 保数据必更新，OnPickGold 触发 BP 覆写刷新显示文本
			if (PlayerStatusWidget)
			{
				PlayerStatusWidget->RefreshGoldNum();
				PlayerStatusWidget->OnPickGold();
			}
			UCommonFuncLib::SpawnFloatingText(
				FText::FromString(FString::Printf(TEXT("-%d"), Shortfall)),
				GetActorLocation(), FLinearColor(1.0f, 0.8f, 0.0f, 1.0f));
			if (Execute_GetOwnCamp(this).HasTag(TAG("Player")) || GetController()->IsLocalController())
			{
				UPXGameplayStatics::SpawnForceFeedbackAttached(this, ForceFeedbackEffectDataAsset->HugeDamage.LoadSynchronous(), Owner->GetRootComponent());
			}
			return;
		}
	}

	// 金钱盾（Ability.GoldShield）：非致命伤害时伤害的 10% 由金币代扣，被代扣的金币弹出散落地上可重新拾取
	// （拾回=零净损，捡不回=真损，形成受伤时的拾取压力）。致命伤走上方金币替身分支（已 return），互斥不叠加；
	// 「若金币足够」= TrySpendGold 事务性整笔回滚，不足则本击不代扣、伤害照常生效。
	// 取整 = RoundToInt(伤害×10%) 且保底 1 金（ChangedValue 即真实伤害：非致命路径 DecreaseHP 不会 floor）。
	if (NewValue > 0 && ChangedValue > 0 && UGoldEconomyFuncLib::HasGoldShieldTalent(this))
	{
		const int32 ShieldCost = FMath::Max(1, FMath::RoundToInt32(ChangedValue * 0.1f));
		if (UGoldEconomyFuncLib::TrySpendGold(this, ShieldCost))
		{
			// 撒回总额 = 代扣额（B_PickUpItem_Gold 与敌人掉金同类，拾取入账 JustPickedGolds 链路原样复用）
			UGoldEconomyFuncLib::ScatterGoldPickups(this, ShieldCost, GetActorLocation());
			if (PlayerStatusWidget)
			{
				PlayerStatusWidget->RefreshGoldNum();
				PlayerStatusWidget->OnPickGold();
			}
			UCommonFuncLib::SpawnFloatingText(
				FText::FromString(FString::Printf(TEXT("-%d"), ShieldCost)),
				GetActorLocation(), FLinearColor(1.0f, 0.8f, 0.0f, 1.0f));
		}
	}


	if (NewValue < OldValue && (Execute_GetOwnCamp(this).HasTag(TAG("Player")) || GetController()->IsLocalController()))
	{
		if (NewValue <= 0)
		{
			UPXGameplayStatics::SpawnForceFeedbackAttached(this, ForceFeedbackEffectDataAsset->PlayerDie.LoadSynchronous(), Owner->GetRootComponent());
		}
		else
		{
			if (ChangedHPPercent <= 0.1)
			{
				UPXGameplayStatics::SpawnForceFeedbackAttached(this, ForceFeedbackEffectDataAsset->LittleDamage.LoadSynchronous(), Owner->GetRootComponent());
			}
			else if (ChangedHPPercent <= 0.25)
			{
				UPXGameplayStatics::SpawnForceFeedbackAttached(this, ForceFeedbackEffectDataAsset->NormalDamage.LoadSynchronous(), Owner->GetRootComponent());
			}
			else
			{
				UPXGameplayStatics::SpawnForceFeedbackAttached(this, ForceFeedbackEffectDataAsset->HugeDamage.LoadSynchronous(), Owner->GetRootComponent());
			}
		}
	}

	if (NewValue > 0)
	{
		// 生命值恢复或降低
		CheckNearDeath();
		if (NewValue == 1)
		{
			HasOneHealthPoint = true;
		}
		if (NewValue < OldValue)
		{
			if (ChangedHPPercent >= 0.02)
			{
				USoundFuncLib::PlaySoundAtLocation(DataAsset->HurtSound.LoadSynchronous(), GetActorLocation());
				if (UPXMainSaveGame* MainSaveGame = UPXSaveGameSubSystemFuncLib::GetMainData(GetWorld()))
				{
					MainSaveGame->HurtTimes ++;
				}
			}
			if (ChangedHPPercent >= 0.1)
			{
				CameraOffset_BulletTime(ChangedHPPercent / 10, FVector(0), 0.1f);
				OutOfControl(UCommonFuncLib::DealDeltaTime(ChangedHPPercent / 20));
				SetHurt(true);
			}
		}
	}
	else
	{
		SetInAttackEffect(false);
		SetAttackAnimToggle(false);
		SetDead(true);

		int RemReviveTimes = -1;
		if (AbilityComponent && !StateComponent->DieByFalling)
		{
			AbilityComponent->OnDying(RemReviveTimes);
		}
		
		if (RemReviveTimes >= 0)
		{
			// 原地复活
			if (APXPlayerController* PC = GetController<APXPlayerController>())
			{
				PC->OnCharacterControl(false);
			}
			if (StateComponent)
			{
				StateComponent->InvulnerableForDuration(2.5);
			}
			UTimerManagerFuncLib::SetDelaySafe(GetWorld(), this, &ABasePXCharacter::Revive, 2);
		}
		else
		{
			bool GameEnd = false;
			GameInstance->OnPlayerDead(GameEnd);
			
			if (GameEnd)
			{
				// 游戏结束
				if (APXPlayerController* PC = GetController<APXPlayerController>())
				{
					PC->OnCharacterControl(false);
				}
				if (PlayerStatusWidget)
				{
					PlayerStatusWidget->RemoveFromParent();
				}
				if (BuffComponent)
				{
					BuffComponent->DestroyComponent();
				}
				if (StateComponent)
				{
					StateComponent->DestroyComponent();
				}
				UTimerManagerFuncLib::SetDelaySafe(GetWorld(), this, [](ABasePXCharacter* Character)
				{
					if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement(); Movement && !Movement->IsFalling())
					{
						Movement->DisableMovement();
					}
				}, 1);
			}
			else
			{
				// 正常从复活点复活
				if (AActor* RespawnPoint = UGameplayStatics::GetActorOfClass(GetWorld(), APlayerRespawnPoint::StaticClass()))
				{
					if (APXGameState* GS = UPXGameplayStatics::GetGameState(GetWorld()))
					{
						GS->PassDayTime(DataAsset->RevivePassDayTime, false, false, DataAsset->ReviveDelayTime);
					}
	
					UTimerManagerFuncLib::SetDelay(GetWorld(),
					[WeakThis = TWeakObjectPtr(this), RespawnPoint]
					{
						if (WeakThis.IsValid() && IsValid(RespawnPoint))
						{
							WeakThis->SetActorLocation(RespawnPoint->GetActorLocation());
							WeakThis->Revive();
						}
					}, DataAsset->ReviveDelayTime);
				}
			}

			Execute_OnDie(this);
		}

		StateComponent->DieByFalling = false;
	}
}

void ABasePXCharacter::OnDie_Implementation()
{
	
	if (GetCharacterMovement())
	{
		GetCharacterMovement()->Velocity = FVector(0, 0, 0);
	}

	if (PlayerStatusWidget)
	{
		PlayerStatusWidget->RefreshLife();
	}

	if (APXPlayerController* PC = GetController<APXPlayerController>())
	{
		PC->OnCharacterControl(false);
	}
	
	OnPlayerDie.Broadcast();
}


void ABasePXCharacter::SetDashing(bool V)
{
	const bool bEnteringDash = V && !bDashing;

	bDashing = V;
	UPXAnimSubsystem::SetAnimInstanceProperty(GetAnimInstance(), FName(TEXT("bDashing")), V);

	if (bEnteringDash)
	{
		// 冲刺开始即结束蓄力态：冲刺可能从技能键之外的蓝图通道触发，这里兜底收口。
		// 例外：ChargeStrengthLatch >= 0 说明这次冲刺就是蓄力释放出来的（强化剑锋闪），不能打断自己。
		if (ChargeStrengthLatch < 0.f)
		{
			CancelAttackHold(false);
		}
		return;
	}

	// 冲刺结束且已不在攻击效果窗口：蓄力释放窗口收口（避免蓄力速度倍率残留到下一次普通冲刺）
	if (!V && !bInAttackEffect)
	{
		ChargeStrengthLatch = -1.f;
	}
}

void ABasePXCharacter::SetAttackAnimToggle(bool V)
{
	UPXAnimSubsystem::SetAnimInstanceProperty(GetAnimInstance(), FName(TEXT("bAttackAnimToggle")), V);
}

void ABasePXCharacter::SetAttackHolding(bool V)
{
	bAttackHolding = V;
	UPXAnimSubsystem::SetAnimInstanceProperty(GetAnimInstance(), FName(TEXT("bAttackHolding")), V);
	RefreshAttackHoldingMoveSpeed();
}

void ABasePXCharacter::SetAimOverride(bool V)
{
	if (bAimOverride == V) return;

	if (V)
	{
		// 上弓：清掉上一轮未滑完的残差，避免叠加
		AimRemainYaw = 0.f;
	}
	else
	{
		// 松弓：残差 = 瞄准朝向 − 漂移本应断言的朝向（与 Tick 用同一套判定，保证滑回终点正确）
		// 静止时漂移本就不断言，残差记 0：贴图停在瞄准朝向，移动恢复时漂移自然接管（与旧行为一致）
		bool bValid = false;
		const float DriftYaw = CalcDriftTargetYaw(bValid);
		AimRemainYaw = bValid ? FRotator::NormalizeAxis(AimOverrideYaw - DriftYaw) : 0.f;
	}
	bAimOverride = V;
}

float ABasePXCharacter::CalcDriftTargetYaw(bool& bOutAsserted)
{
	bOutAsserted = false;

	const UCharacterMovementComponent* MovementComponent = GetCharacterMovement();
	if (!MovementComponent) return 0.f;

	FVector Acceleration = MovementComponent->GetCurrentAcceleration();
	FVector Velocity = Acceleration.IsZero() ? MovementComponent->Velocity : Acceleration;

	float Dot_VelocityToCamera = FVector::DotProduct(Velocity.GetSafeNormal2D(MinDot_VelocityToCamera), GetVectorFaceToCamera().GetSafeNormal2D());
	float CP_VelocityToCamera_Z = FVector::CrossProduct(Velocity.GetSafeNormal2D(MinCP_VelocityToCamera), GetVectorFaceToCamera().GetSafeNormal2D()).Z;

	const bool MoveForward = Dot_VelocityToCamera < -0.1f;
	const bool MoveBack = Dot_VelocityToCamera > 0.1f;
	const bool MoveLeft = CP_VelocityToCamera_Z < -0.01f;
	const bool MoveRight = CP_VelocityToCamera_Z > 0.01f;

	if (MoveForward)
	{
		if (TurnRight || MoveRight)
		{
			bOutAsserted = true;
			return CurBlendYaw + FMath::GetMappedRangeValueClamped(FVector2D(0, -0.5), FVector2D(0, -45), Dot_VelocityToCamera);
		}
		if (TurnLeft || MoveLeft)
		{
			bOutAsserted = true;
			return CurBlendYaw + FMath::GetMappedRangeValueClamped(FVector2D(0, -0.5), FVector2D(-180, -135), Dot_VelocityToCamera);
		}
	}
	else if (MoveBack)
	{
		if (TurnRight || MoveRight)
		{
			bOutAsserted = true;
			return CurBlendYaw + FMath::GetMappedRangeValueClamped(FVector2D(0, 0.5), FVector2D(180, 135), Dot_VelocityToCamera);
		}
		if (TurnLeft || MoveLeft)
		{
			bOutAsserted = true;
			return CurBlendYaw + FMath::GetMappedRangeValueClamped(FVector2D(0, 0.5), FVector2D(0, 45), Dot_VelocityToCamera);
		}
	}
	else if (MoveRight)
	{
		bOutAsserted = true;
		return CurBlendYaw;
	}
	else if (MoveLeft)
	{
		bOutAsserted = true;
		return CurBlendYaw + 180;
	}

	return 0.f;
}

void ABasePXCharacter::SetAttackFire(bool V)
{
	bAttackFire = V;
	UPXAnimSubsystem::SetAnimInstanceProperty(GetAnimInstance(), FName(TEXT("bAttackFire")), V);
}

void ABasePXCharacter::SetInAttackEffect(const bool V)
{
	bInAttackEffect = V;
	UPXAnimSubsystem::SetAnimInstanceProperty(GetAnimInstance(), FName(TEXT("bInAttackEffect")), V);
	
	if (V)
	{
		SetAttackStartup(false);
	}
}

void ABasePXCharacter::SetAttackStartup(const bool V)
{
	bAttackStartup = V;
	UPXAnimSubsystem::SetAnimInstanceProperty(GetAnimInstance(), FName(TEXT("bAttackStartup")), V);
}

void ABasePXCharacter::SetMoving(bool V)
{
	bMoving = V;
	UPXAnimSubsystem::SetAnimInstanceProperty(GetAnimInstance(), FName(TEXT("bMoving")), V);
}

void ABasePXCharacter::EndNormalAttack()
{
	SetAttackAnimToggle(false);
}


void ABasePXCharacter::AddViewYaw(const FInputActionValue& Value)
{
	float AxisValue = Value.Get<float>();
	if (AxisValue == 0) return;

	// UDebugFuncLab::ScreenMessage(FString::Printf(TEXT("AddViewYaw: %f"), AxisValue));	
	AddViewYaw(AxisValue);
}

void ABasePXCharacter::AddViewYaw(float AxisValue)
{
	UPXSettingsShared* Settings = UPXGameplayStatics::GetSettingsShared(GetWorld());
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(Settings)

	if (UPXGameplayStatics::IsGamepadControlling(this))
	{
		int Invert = Settings->GetInvertHorizontalAxis_Gamepad() ? -1 : 1;
		float Sensitivity = Settings->GetGamepadLookSensitivity();

		AddBlendYaw( Invert * Sensitivity * UCommonFuncLib::DealDeltaTime(AxisValue));
	}
	else
	{
		int Invert = Settings->GetInvertHorizontalAxis_Mouse() ? -1 : 1;
		float Sensitivity = Settings->GetViewPointSensitivityYaw_Mouse();

		AddBlendYaw( Invert * Sensitivity * UCommonFuncLib::DealDeltaTime(AxisValue));
	}
}


void ABasePXCharacter::AddViewPitch(const FInputActionValue& Value)
{
	float AxisValue = Value.Get<float>();
	if (AxisValue == 0) return;
	
	UPXSettingsShared* Settings = UPXGameplayStatics::GetSettingsShared(GetWorld());
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(Settings)
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(Controller)

	// const UCommonInputSub
	if (UPXGameplayStatics::IsGamepadControlling(this))
	{
		int Invert = Settings->GetInvertVerticalAxis_Gamepad() ? -1 : 1;
		float Sensitivity = Settings->GetGamepadLookSensitivity();
		float Pitch = FMath::Clamp( Invert * Sensitivity * UCommonFuncLib::DealDeltaTime(AxisValue) + CurBlendPitch, ViewPitchRange.X, ViewPitchRange.Y);
		SetBlendPitch(Pitch);
	}
	else
	{
		int Invert = Settings->GetInvertVerticalAxis_Mouse() ? -1 : 1;
		float Sensitivity = Settings->GetViewPointSensitivityPitch_Mouse();
		float Pitch = FMath::Clamp( Invert * Sensitivity * UCommonFuncLib::DealDeltaTime(AxisValue) + CurBlendPitch, ViewPitchRange.X, ViewPitchRange.Y);
		SetBlendPitch(Pitch);
	}
}

void ABasePXCharacter::PreReadyToStart_Implementation()
{	
	UPXGameInstance* GI = UPXGameplayStatics::GetGameInstance(this);
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(GI)
	
	if (GI->InHome())
	{
		if (PlayerStatusWidget)
		{
			PlayerStatusWidget->SetVisibility(ESlateVisibility::Hidden);
		}
		return;
	}
	
	if (PlayerStatusWidget)
	{
		PlayerStatusWidget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		PlayerStatusWidget->RefreshLife();
	}
	else
	{
		UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
		CHECK_RAW_POINTER_IS_VALID_OR_RETURN(ASC);
		
		const UPXAttributeSet* PXAttributeSet = ASC->GetSet<UPXAttributeSet>();
		PlayerStatusWidget = CreateWidget<UBasePlayerStatusWidget>(GetWorld(), DataAsset->PlayerStatusWidgetClass);
		if (PlayerStatusWidget)
		{
			PlayerStatusWidget->Init(PXAttributeSet);
			PlayerStatusWidget->AddToViewport();
		}
	}
}

float ABasePXCharacter::GetFallingTime()
{
	if (UWorld* World = GetWorld())
	{
		return World->TimeSeconds - FallingStartTime;
	}
	return 0;
}



void ABasePXCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Tick_SaveFallingStartTime(DeltaSeconds);
	Tick_SpriteRotation(DeltaSeconds);
	Tick_SpringArmMotivation(DeltaSeconds);
	
	if (IsValid(GetCharacterMovement()))
	{
		SetMoving(GetCharacterMovement()->Velocity.Size() > 1.0f);
	}
}

void ABasePXCharacter::ToStartPoint_Implementation()
{
	CustomTimeDilation = 0.5;
	if (GetCharacterMovement())
	{
		GetCharacterMovement()->StopMovementImmediately();
		GetCharacterMovement()->SetMovementMode(MOVE_Falling, 0);

		UTimerManagerFuncLib::SetDelaySafe(GetWorld(), this, [](ABasePXCharacter* Character){ Character->CustomTimeDilation = 1.0f; }, 1.0f);
	}

	if (AActor* PlayerStart = UGameplayStatics::GetActorOfClass(GetWorld(), APlayerStart::StaticClass()))
	{
		if (APXGameMode* GameMode = UPXGameplayStatics::GetGameMode(GetWorld()))
		{
			if (GameMode->PlayerRespawnPoint)
			{
				GameMode->PlayerRespawnPoint->SetLocation(PlayerStart->GetActorLocation());
				SetActorLocation(PlayerStart->GetActorLocation());
			}
		}
	}
}

FVector ABasePXCharacter::GetDashDirection()
{
	USceneComponent* SC = GetSprite();
	if (!SC) return GetActorForwardVector();

	FVector Velocity = GetVelocity();
	if (Velocity.IsZero())
	{
		return SC->GetForwardVector();
	}

	FVector	Acceleration = GetCharacterMovement()->GetCurrentAcceleration();
	if (Acceleration.IsZero())
	{
		return Velocity.GetSafeNormal2D();
	}

	return Acceleration.GetSafeNormal2D();
}

bool ABasePXCharacter::IsAlive_Implementation()
{
	return !bDead;
}

FGameplayTagContainer ABasePXCharacter::GetOwnCamp_Implementation() const
{
	return IFight_Interface::GetOwnCamp_Implementation();
}

FGameplayTagContainer ABasePXCharacter::GetEnemyCamp_Implementation()
{
	return IFight_Interface::GetEnemyCamp_Implementation();
}

AActor* ABasePXCharacter::GetTarget_Implementation()
{
	return IFight_Interface::GetTarget_Implementation();
}

void ABasePXCharacter::OnAttackHit_Implementation(AActor* Receiver)
{
	AttackHitComboNum++;
	UTimerManagerFuncLib::SetRetriggerableDelay(this, "Player_AttackHitCombo",
		[WeakThis = TWeakObjectPtr(this)]
	{
		if (WeakThis.IsValid())
		{
			WeakThis->AttackHitComboNum = 0;
		}
	}, 2);
	
	if (AbilityComponent)
	{
		Execute_OnAttackHit(AbilityComponent, Receiver);
	}
}

void ABasePXCharacter::OnSkillHit_Implementation()
{
	if (AbilityComponent)
	{
		Execute_OnSkillHit(AbilityComponent);
	}
}

void ABasePXCharacter::PowerRepulsion_Implementation(float Power)
{
	bRepulsion = true;
	// 击退硬直打断蓄力（含空中缓存），先于硬直结算执行
	CancelAttackHold(false);
	OutOfControl(Power/1000);

	UTimerManagerFuncLib::SetDelaySafe(GetWorld(), this, [](ABasePXCharacter* Character)
	{
		Character->bRepulsion = false;
		UCommonFuncLib::SpawnFloatingText(LOCTEXT("BUFF_DE-STUN", "解除硬直"),
			Character->GetActorLocation(),
		FLinearColor(0.68, 0.35, 1.0f, 1.0f),
			FVector2D(0.8, 0.8)
		);
	}, Power/1000);
}

void ABasePXCharacter::OnBeAttacked_Invulnerable_Implementation()
{
	if (bDashing)
	{
		PerfectDodgeTimes++;

		if (AbilityComponent)
		{
			Execute_OnBeAttacked_Invulnerable(AbilityComponent);
		}
		CameraOffset_BulletTime(0.03f);
	}
}

void ABasePXCharacter::OnBeAttacked_Implementation(AActor* Maker, int InDamage, int& OutDamage, bool bForce)
{
	OutDamage = InDamage;
	if (AbilityComponent)
	{
		Execute_OnBeAttacked(AbilityComponent, Maker, OutDamage, OutDamage, bForce);
	}
}


int ABasePXCharacter::DamagePlus_Implementation(int InDamage, AActor* Receiver)
{
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN_VAL(AbilityComponent, InDamage)
	
	int Result = 0;
	
	if (!GetCharacterMovement()->IsMovingOnGround())
	{
		float AirFightPlus;
		if (AbilityComponent->FindExtendData(TAG("Ability.AirFight.Set.DamagePlus"), AirFightPlus))
		{
			Result += AirFightPlus;
		}
	}

	return Result;
}

void ABasePXCharacter::OnAttackWeakPoint_Implementation(AActor* Receiver)
{
	if (AbilityComponent)
	{
		Execute_OnAttackWeakPoint(AbilityComponent, Receiver);
	}
}

int ABasePXCharacter::OnDefendingHit_Implementation(int inValue)
{
	return inValue;
}

void ABasePXCharacter::OnAttackHolding_Implementation()
{
	SetAttackHolding(true);
	
	const UPXCustomSettings* CustomSettings = GetDefault<UPXCustomSettings>();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(CustomSettings)
	UPXForceFeedbackEffectDataAsset* ForceFeedbackEffectDataAsset = CustomSettings->ForceFeedbackEffectDataAsset.LoadSynchronous();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(ForceFeedbackEffectDataAsset)
	
	UPXGameplayStatics::SpawnForceFeedbackAttached(this,ForceFeedbackEffectDataAsset->AttackHolding.LoadSynchronous(), GetOwner()->GetRootComponent());

}

void ABasePXCharacter::OnDefendingHitEffect_Implementation()
{
	IFight_Interface::OnDefendingHitEffect_Implementation();
}

void ABasePXCharacter::OnAnimVulnerableBegin_Implementation()
{
	if (StateComponent)
	{
		StateComponent->SetInvulnerable(true);
	}
}

void ABasePXCharacter::OnAnimVulnerableEnd_Implementation()
{
	if (StateComponent)
	{
		StateComponent->SetInvulnerable(false);
	}
}

void ABasePXCharacter::OnAttackEffect_Implementation()
{
	if (Weapon)
	{
		Weapon->Use();
	}

	const UPXCustomSettings* CustomSettings = GetDefault<UPXCustomSettings>();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(CustomSettings)
	UPXForceFeedbackEffectDataAsset* ForceFeedbackEffectDataAsset = CustomSettings->ForceFeedbackEffectDataAsset.LoadSynchronous();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(ForceFeedbackEffectDataAsset)
	
	UPXGameplayStatics::SpawnForceFeedbackAttached(this,ForceFeedbackEffectDataAsset->Attack.LoadSynchronous(), GetOwner()->GetRootComponent());

	if (AbilityComponent)
	{
		Execute_OnAttackEffect(AbilityComponent);
	}
}

void ABasePXCharacter::OnAttackEffectBegin_Implementation()
{
	SetInAttackEffect(true);
	SetAttackFire(false);
	
	Execute_OnAttackEffect(this);
}

void ABasePXCharacter::OnAttackEffectEnd_Implementation()
{
	SetInAttackEffect(false);
	SetAttackAnimToggle(false);

	// 本次攻击结算完毕：蓄力强度锁存作废，避免污染下一击
	// （若强化剑锋闪的冲刺仍未结束，先留给 SetDashing(false) 收口，否则冲刺速度会在半途掉回原值）
	if (!bDashing)
	{
		ChargeStrengthLatch = -1.f;
	}
	
	if (AbilityComponent)
	{
		Execute_OnAttackEffectEnd(AbilityComponent);
	}
}

void ABasePXCharacter::OnPickGold_Implementation()
{
	if (AbilityComponent)
	{
		Execute_OnPickGold(AbilityComponent);
	}
	// 金币为剑/风：携带量上升即时刷新攻击/移速阶梯加成（金钱盾散落拾回等所有入账路径都汇到这里）
	UGoldEconomyFuncLib::RefreshGoldSwordBuff(this);
	UGoldEconomyFuncLib::RefreshGoldWindBuff(this);
	if (PlayerStatusWidget)
	{
		// 先走不可覆写的刷新函数保证计数一定更新，再发 BP 可覆写的表现事件（BP 覆写吞掉 Parent 也不影响数据）
		PlayerStatusWidget->RefreshGoldNum();
		PlayerStatusWidget->OnPickGold();
	}
}

void ABasePXCharacter::OnSkillEffectBegin_Implementation()
{
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(AbilityComponent)
	
	InSkillEffect = true;
	AbilityComponent->OnSkillStart();
	if (bAttackStartup)
	{
		SetAttackStartup(false);
		SetInAttackEffect(false);
		SetAttackAnimToggle(false);

		bInAttackSkill = true;
		AbilityComponent->OnAttackSkillStart();
	}
}

void ABasePXCharacter::OnSkillEffectEnd_Implementation()
{
	InSkillEffect = false;

	if (AbilityComponent)
	{
		Execute_OnSkillEffectEnd(AbilityComponent);

		if (bInAttackSkill || bInHoldingSkill)
		{
			AbilityComponent->OnAttackSkillEnd();
			bInAttackSkill = false;
			bInHoldingSkill = false;
		}
	}
}

APawn* ABasePXCharacter::GetPawn_Implementation()
{
	return this;
}

float ABasePXCharacter::GetAttackCD_Implementation()
{
	return CachedASC ? CachedASC->GetAttributeValue(EPXAttribute::CurAttackCD) : 1.0f;
}

void ABasePXCharacter::OnAttackRelease_Implementation()
{
	SetAttackFire(true);
}

void ABasePXCharacter::OnAttackHoldingRelease_Implementation()
{
	SetAttackFire(true);
	SetAttackHolding(false);
}

#pragma region 近战蓄力（Melee AttackHold）
bool ABasePXCharacter::IsMeleeChargeEnabled() const
{
	return DataAsset
		&& DataAsset->NormalAttackType == EAttackType::Melee
		&& DataAsset->bEnableMeleeAttackHold;
}

bool ABasePXCharacter::IsMeleeChargeActive() const
{
	return bAttackHolding && IsMeleeChargeEnabled();
}

bool ABasePXCharacter::IsAttackFullyCharged() const
{
	return bAttackFullyCharged;
}

float ABasePXCharacter::GetAttackChargePercent() const
{
	if (!DataAsset)
	{
		return 0.f;
	}
	return FMath::Clamp(AttackHoldElapsed / FMath::Max(DataAsset->AttackHoldFullTime, 0.1f), 0.f, 1.f);
}

float ABasePXCharacter::GetAttackChargeScale() const
{
	if (!DataAsset || !bAttackHolding)
	{
		return 0.f;
	}

	const float StartTime = FMath::Max(DataAsset->AttackHoldStartTime, 0.01f);
	const float FullTime = FMath::Max(DataAsset->AttackHoldFullTime, StartTime + 0.01f);

	// 蓄力强度：入场 = 0，满蓄 = 1（表现强度与伤害乘区共用的唯一进度源）
	return FMath::Clamp((AttackHoldElapsed - StartTime) / (FullTime - StartTime), 0.f, 1.f);
}

float ABasePXCharacter::GetChargeStrengthForAttack() const
{
	// 只有"本次释放"窗口内才吃蓄力加成（释放瞬间锁存）；蓄力进行中不加成，
	// 避免蓄力期间的普通冲刺 / 其它伤害结算被顺带放大。实时强度仅供表现层用（GetAttackChargeScale）。
	return ChargeStrengthLatch;
}

float ABasePXCharacter::GetAttackChargeDamageMultiplier() const
{
	const float Strength = GetChargeStrengthForAttack();
	if (Strength < 0.f)
	{
		return 1.f;
	}

	// 强度 0（入场 0.8s）= 1.3 倍，强度 1（满蓄 1.5s）= 1.5 倍
	return FMath::Lerp(DataAsset->AttackHoldDamageScaleMin, DataAsset->AttackHoldDamageScaleMax, Strength);
}

float ABasePXCharacter::GetAttackChargeSpeedScale() const
{
	const float Strength = GetChargeStrengthForAttack();
	if (Strength < 0.f)
	{
		return 1.f;
	}

	// 冲刺时长恒定，所以这个倍率等效于"近战冲刺距离倍率"；不参与 MaxWalkSpeed（移速有自己的蓄力惩罚）
	return FMath::Lerp(DataAsset->AttackHoldSpeedScaleMin, DataAsset->AttackHoldSpeedScaleMax, Strength);
}

void ABasePXCharacter::StartAttackHoldAccumulate()
{
	CancelAttackHold(false);
	if (!IsMeleeChargeEnabled())
	{
		return;
	}

	bAttackHoldAccumulating = true;
	bAttackFullyCharged = false;
	AttackHoldElapsed = 0.f;

	UTimerManagerFuncLib::SetDelayLoopSafe(this, TEXT("PXAttackHold"),
		this, &ABasePXCharacter::TickAttackHold, AttackHoldTickRate);
}

void ABasePXCharacter::TickAttackHold()
{
	// 双保险：松键/死亡后循环立即收口
	if (!bAttackInputDown || bDead)
	{
		CancelAttackHold(false);
		return;
	}

	AttackHoldElapsed += AttackHoldTickRate;

	if (!DataAsset)
	{
		return;
	}

	// 守卫入场：超过入场阈值 + 普攻已结算 + 按键仍按住（动画变长时入场自动顺延，不会咬进普攻）
	if (!bAttackHolding
		&& AttackHoldElapsed >= DataAsset->AttackHoldStartTime
		&& !GetIsAttacking())
	{
		SetAttackHolding(true);
		BP_OnAttackChargeBegin();
		return;
	}

	// 满蓄：一次性触发（伤害封顶 + 满蓄表现）
	if (!bAttackFullyCharged && AttackHoldElapsed >= DataAsset->AttackHoldFullTime)
	{
		bAttackFullyCharged = true;
		OnAttackFullyCharged();
	}
}

void ABasePXCharacter::OnAttackFullyCharged()
{
	BP_OnAttackFullyCharged();

	if (const UPXCustomSettings* CustomSettings = GetDefault<UPXCustomSettings>())
	{
		if (UPXForceFeedbackEffectDataAsset* FeedbackDataAsset = CustomSettings->ForceFeedbackEffectDataAsset.LoadSynchronous())
		{
			if (!FeedbackDataAsset->AttackFullyCharged.IsNull())
			{
				UPXGameplayStatics::SpawnForceFeedbackAttached(this,
					FeedbackDataAsset->AttackFullyCharged.LoadSynchronous(), GetRootComponent());
			}
		}
	}
}

void ABasePXCharacter::CancelAttackHold(const bool bConsume)
{
	// 强度锁存不属于"蓄力态"，被打断/新按下时先作废（bConsume=true 表示本次释放已消耗，保留由调用方重新写入）
	if (!bConsume)
	{
		ChargeStrengthLatch = -1.f;
	}

	// 弓手保护：远战蓄力是动画帧驱动管线（AttackHolding 动画通知 → OnAttackHolding → 松弓释放），
	// 任何经由本函数的打断路径（受击/击退/死亡/技能键）都不得触碰远战蓄力状态。
	// 副作用：弓手受击/死亡时 bAttackHolding 不会像近战一样被清理（历史遗留行为，保持原样）。
	if (!IsMeleeChargeEnabled())
	{
		return;
	}

	// 记录清理前是否真的处于蓄力相关状态：避免每次按下都触发一次"取消"通知
	const bool bHadChargeState = bAttackHolding || bAttackHoldAccumulating;

	UTimerManagerFuncLib::CancelDelay(this, TEXT("PXAttackHold"));
	bAttackHoldAccumulating = false;
	bAttackFullyCharged = false;
	AttackHoldElapsed = 0.f;
	// 蓄力被打断：本次蓄力技能不再发生，OnSkillEffectEnd 不应补发 AttackSkillEnd
	// 注意：释放/技能劫持路径（bConsume=true）会在此之后重新置位
	bInHoldingSkill = false;

	// 修复历史泄漏：此前只有释放路径会清 bAttackHolding，受击/死亡后蓄力态卡死
	if (bAttackHolding)
	{
		SetAttackHolding(false);
	}

	// bConsume 语义：false = 打断（伤害/冲刺倍率锁存一并作废）；true = 蓄力已被本次释放消耗，保留释放锁存

	// 蓝图同步收口：只要蓄力态真的结束过就通知（打断 / 释放 / 技能劫持都算），
	// 用于停蓄力 VFX、复位材质、清理残留表现；没有蓄力状态时不发，避免空通知
	if (bHadChargeState)
	{
		BP_CancelAttackHold();
	}
}

void ABasePXCharacter::ResolveChargeRelease()
{
	if (bAttackHolding)
	{
		// 蓄力强度必须在 CancelAttackHold 之前取：之后 bAttackHolding 会被清掉，强度会掉回 0
		const float ChargeStrength = GetAttackChargeScale();

		CancelAttackHold(true);
		ChargeStrengthLatch = ChargeStrength;
		// 蓄力技能开始：技能效果结束时 OnSkillEffectEnd 补发 AttackSkillEnd（天赋 GA 消耗）
		bInHoldingSkill = true;

		// 空中释放：出招瞬间下坠速度减半（滞空手感；只削减下落，不影响上升/地面）
		UCharacterMovementComponent* Movement = GetCharacterMovement();
		if (Movement && !Movement->IsMovingOnGround() && Movement->Velocity.Z < 0.f)
		{
			Movement->Velocity.Z *= 0.5f;
		}

		// 近战释放广播（原 2020 行 TODO）：敌人 AI 的闪避/令牌反应以此为准
		OnPlayerAttackStart.Broadcast(EAttackType::Melee, GetSpriteForwardVector());
		BP_OnAttackChargeRelease(ChargeStrength);
		return;
	}

	// 未入场：静默取消本按累积
	CancelAttackHold(false);
}
#pragma endregion

void ABasePXCharacter::OnKillEnemy_Implementation()
{
	if (AbilityComponent)
	{
		AbilityComponent->OnKillEnemy();
	}
}

void ABasePXCharacter::OnWalkingOffLedge_Implementation(const FVector& PreviousFloorImpactNormal,
                                                        const FVector& PreviousFloorContactNormal, const FVector& PreviousLocation, float TimeDelta)
{
	Super::OnWalkingOffLedge_Implementation(PreviousFloorImpactNormal, PreviousFloorContactNormal, PreviousLocation,
	                                        TimeDelta);
	SetFalling(true);
	SetMoving(false);
}

void ABasePXCharacter::SetScale(const float targetValue)
{
	ScaleLerpValue = 0;

	UTimerManagerFuncLib::SetDelayLoop(this, "ABasePXCharacter::SetScale", [WeakThis = TWeakObjectPtr(this), targetValue]
	{
		if (!WeakThis.IsValid()) return;

		WeakThis->SetActorScale3D(WeakThis->InitScale * FMath::Lerp(WeakThis->ScaleCurValue, targetValue, WeakThis->ScaleLerpValue));
		WeakThis->ScaleLerpValue += 0.01f;
		if (WeakThis->ScaleLerpValue > 1)
		{
			WeakThis->ScaleCurValue = targetValue;
			WeakThis->SetActorScale3D(WeakThis->InitScale * WeakThis->ScaleCurValue);
			UTimerManagerFuncLib::CancelDelay(WeakThis.Get(), "ABasePXCharacter::SetScale");
		}
	}, 0.02f);
}

void ABasePXCharacter::SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	if (!IsPlayerControlled()) return;

	UPXInputComponent* EnhancedInput = Cast<UPXInputComponent>(PlayerInputComponent);
	if (!EnhancedInput) return;
	if (DataAsset)
	{
		EnhancedInput->SetInputConfig(DataAsset->InputConfig.LoadSynchronous());
		EnhancedInput->BindActionByTagName("InputAction.Move", ETriggerEvent::Triggered,this, &ABasePXCharacter::Input_Move2D);
		EnhancedInput->BindActionByTagName("InputAction.ViewPitch", ETriggerEvent::Triggered,this, &ABasePXCharacter::AddViewPitch);
		EnhancedInput->BindActionByTagName("InputAction.ViewYaw", ETriggerEvent::Triggered,this, &ABasePXCharacter::AddViewYaw);
		
		EnhancedInput->BindActionByTagName("InputAction.NormalAttack", ETriggerEvent::Triggered,this, &ABasePXCharacter::TryToAttack);
		EnhancedInput->BindActionByTagName("InputAction.NormalAttack", ETriggerEvent::Completed,this, &ABasePXCharacter::AttackRelease);
		EnhancedInput->BindActionByTagName("InputAction.Jump", ETriggerEvent::Started,this, &ABasePXCharacter::TryToJump);
		EnhancedInput->BindActionByTagName("InputAction.Jump", ETriggerEvent::Completed,this, &ABasePXCharacter::JumpRelease);
		EnhancedInput->BindActionByTagName("InputAction.Interact", ETriggerEvent::Started,this, &ABasePXCharacter::Interact);
		EnhancedInput->BindActionByTagName("InputAction.Skill", ETriggerEvent::Started,this, &ABasePXCharacter::TryUseSkill);
	}
}

void ABasePXCharacter::AddMovementInput(FVector WorldDirection, float ScaleValue, bool bForce)
{
	Super::AddMovementInput(WorldDirection, ScaleValue, bForce);
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(AbilityComponent)

	FVector PreDirection = GetCharacterMovement()->Velocity.GetSafeNormal();
	FVector NewDirection = WorldDirection.GetSafeNormal2D() * ScaleValue;

	float FoundR;
	if (AbilityComponent->FindExtendData(TAG("Ability.Brake.Set.Value"), FoundR))
	{
		// 天赋【急停】判断移动是否接近反方向
		if (NewDirection.Dot(PreDirection) < -0.7 && GetCharacterMovement()->IsMovingOnGround()) // 接近反方向
		{
			float CurSpeed = GetCharacterMovement()->Velocity.Length();
			GetCharacterMovement()->Velocity = FoundR * CurSpeed * NewDirection;
		}
	}
}


void ABasePXCharacter::Input_Move2D(const FInputActionValue& Value)
{
	FVector2D AxisValue = Value.Get<FVector2D>();
	if (AxisValue.X == 0 && AxisValue.Y == 0) return;

	FVector RightDirection = GetRightVectorWithBlendYaw();
	FVector ForwardDirection = GetVectorFaceToCamera();

	AddMovementInput(RightDirection, AxisValue.X, false);
	AddMovementInput(ForwardDirection, -AxisValue.Y, false);
}

void ABasePXCharacter::TryToAttack()
{
	const bool bFirstPress = !bAttackInputDown;
	bAttackInputDown = true;

	// 近战蓄力模式：按住不放 = 蓄力，Triggered 的持续触发不再自动连击（连击靠点按）
	// 未开启蓄力的角色（弓箭手 / 旧近战）保持原有行为不变
	if (!bFirstPress && IsMeleeChargeEnabled())
	{
		return;
	}

	// 近战蓄力：按下即开启累积窗口——无论本次 CanAttack 是否通过（攻击 CD / 上一段攻击动画中），
	// 按住都不会排队下一次攻击，而是进入蓄力阶段（入场判定里 !GetIsAttacking() 会等普攻结算完）
	if (IsMeleeChargeEnabled())
	{
		StartAttackHoldAccumulate();
	}

	if (!Execute_CanAttack(this)) return;

	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(CachedASC)
	if (CachedASC->TryActivateAbilityByTagName("Ability.NormalAttack"))
	{
		SetAttackStartup(true);
		SetAttackAnimToggle(true);
		SetAttackFire(false);

		if (GetCharacterMovement())
		{
			GetCharacterMovement()->Velocity.X /= 1.5;
			GetCharacterMovement()->Velocity.Y /= 1.5;
			GetCharacterMovement()->Velocity.Z /= 5;
		}

		// 近战时按下按键时 广播状态给怪物
		if (DataAsset && DataAsset->NormalAttackType == EAttackType::Melee)
		{
			OnPlayerAttackStart.Broadcast(DataAsset->NormalAttackType, GetSpriteForwardVector());
		}
	}
}

void ABasePXCharacter::AttackRelease()
{
	bAttackInputDown = false;
	EndNormalAttack();

	// 近战蓄力：本按累积窗口收口（已入场 → 结算旋风斩/空中缓存；未入场 → 静默取消）
	if (IsMeleeChargeEnabled() && (bAttackHoldAccumulating || bAttackHolding))
	{
		ResolveChargeRelease();
		return;
	}

	// 远战攻击释放时 广播（近战蓄力释放的广播已挪入 ResolveChargeRelease）
	if (DataAsset && DataAsset->NormalAttackType == EAttackType::Projectile)
	{
		OnPlayerAttackStart.Broadcast(DataAsset->NormalAttackType, GetSpriteForwardVector());
	}
	if (bAttackHolding)
	{
		OnAttackHoldingRelease();
	}
	else
	{
		OnAttackRelease();
	}
}

void ABasePXCharacter::TryToJump()
{
	if (SelfCanJump())
	{
		JumpStart();
		return;
	}
	
	UTimerManagerFuncLib::SetDelayLoop(GetWorld(),"TryToJump",[WeakThis = TWeakObjectPtr(this)]
	{
		if (!WeakThis.IsValid()) return;
		if (WeakThis->SelfCanJump())
		{
			WeakThis->JumpStart();
			UTimerManagerFuncLib::CancelDelay(WeakThis->GetWorld(),"TryToJump");
		}
	}, 0.01f, 0.15f);
}

void ABasePXCharacter::JumpRelease()
{
	StopJumping();
}

/**
 * 对话进行中时，E 键不该再去触发新交互。
 *
 * ⚠️ UAbilityComponent::OnInteract 设计之初只考虑了拾取物，没有对话概念，
 *    它的出参语义是 Keep（继续处理这次按键），只有 SkyHandPower 激活时才会为 false，
 *    因此它挡不住"对话中再按 E 触发下一次对话"，必须由调用方额外判一层。
 */
static bool PX_IsDialogueActive(const APawn* Pawn)
{
	const APlayerController* PC = Pawn ? Pawn->GetController<APlayerController>() : nullptr;
	const APXPlayerState* PS = PC ? PC->GetPlayerState<APXPlayerState>() : nullptr;
	if (!PS || !PS->MounteaDialogueManager)
	{
		return false;
	}

	// CloseDialogue 会把 Context 置 nullptr，所以非空即代表对话正在进行。
	// ❗ const TObjectPtr 没有到裸指针的隐式转换，必须 .Get()
	return IMounteaDialogueManagerInterface::Execute_GetDialogueContext(PS->MounteaDialogueManager.Get()) != nullptr;
}

void ABasePXCharacter::Interact()
{
	bool CanTry = false;
	if (AbilityComponent)
	{
		AbilityComponent->OnInteract(CanTry);
	}
	if (!CanTry) return;

	// 尝试交互（物品优先，保持原逻辑）
	bool bItemInteracted = false;
	if (!InteractableItems.IsEmpty())
	{
		for (int i = InteractableItems.Num() - 1; i >= 0; i--)
		{
			auto Item = InteractableItems[i];
			InteractableItems.RemoveAt(i);
			if (!Item.IsValid()) continue;

			Item->OnInteractEffect(this);
			bItemInteracted = true;
			break;
		}
	}

	// 没有物品被拾取时，把这次按键交给 Mountea 交互系统（NPC 对话等）。
	// Interactor 会去驱动当前 Active 的 Interactable（如 ABaseNPC::InteractableComponent）。
	// 射线没命中目标时插件不会设置 ActiveInteractable，StartInteraction 自然空转，无需额外判断。
	if (!bItemInteracted && InteractorComponent && !PX_IsDialogueActive(this))
	{
		IActorInteractorInterface::Execute_StartInteraction(InteractorComponent, GetWorld()->GetTimeSeconds());
	}
}

void ABasePXCharacter::DebugInteraction()
{
	int32 Key = 9000;
	auto Print = [&Key](const FString& Msg, const FColor& Color)
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(Key++, 15.f, Color, Msg);
		}
		UE_LOG(LogTemp, Log, TEXT("[DebugInteraction] %s"), *Msg);
	};

	// ① 自身 Interactor 快照
	if (InteractorComponent)
	{
		const EInteractorStateV2 State = IActorInteractorInterface::Execute_GetState(InteractorComponent);
		const EInteractorStateV2 DefaultState = IActorInteractorInterface::Execute_GetDefaultState(InteractorComponent);
		Print(FString::Printf(TEXT("[自身] %s | Interactor 状态=%s (默认=%s) 通道=%d 忽略列表=%d"),
			*GetName(),
			*UEnum::GetValueAsString(State),
			*UEnum::GetValueAsString(DefaultState),
			(int32)IActorInteractorInterface::Execute_GetResponseChannel(InteractorComponent),
			IActorInteractorInterface::Execute_GetIgnoredActors(InteractorComponent).Num()),
			FColor::Cyan);
	}
	else
	{
		Print(FString::Printf(TEXT("[自身] %s | 没有 InteractorComponent！"), *GetName()), FColor::Red);
	}

	// ② 对话门控：PX_IsDialogueActive 为 true 时 E 键交互被整体拦截
	const bool bDialogueActive = PX_IsDialogueActive(this);
	Print(FString::Printf(TEXT("[自身] 对话进行中=%s%s"), bDialogueActive ? TEXT("true") : TEXT("false"),
		bDialogueActive ? TEXT("（E 键交互被门控拦截！）") : TEXT("")),
		bDialogueActive ? FColor::Orange : FColor::Cyan);

	// ③ 场上所有 NPC 的 Interactable 快照
	bool bFoundNPC = false;
	for (TActorIterator<ABaseNPC> It(GetWorld()); It; ++It)
	{
		bFoundNPC = true;
		ABaseNPC* NPC = *It;
		UActorInteractableComponentPress* Interactable = NPC->InteractableComponent;
		if (!Interactable)
		{
			Print(FString::Printf(TEXT("[NPC] %s | 没有 InteractableComponent！"), *NPC->GetName()), FColor::Red);
			continue;
		}

		const TScriptInterface<IActorInteractorInterface> Bound = IActorInteractableInterface::Execute_GetInteractor(Interactable);
		AActor* BoundOwner = Bound.GetObject()
			? IActorInteractorInterface::Execute_GetOwningActor(Bound.GetObject())
			: nullptr;
		const APawn* BoundPawn = Cast<APawn>(BoundOwner);

		int32 OverlapCount = 0;
		for (UPrimitiveComponent* Comp : IActorInteractableInterface::Execute_GetCollisionComponents(Interactable))
		{
			if (Comp && Comp->IsOverlappingActor(this))
			{
				++OverlapCount;
			}
		}

		const bool bCanTrigger = IActorInteractableInterface::Execute_CanBeTriggered(Interactable);
		const EInteractableStateV2 NpcState = IActorInteractableInterface::Execute_GetState(Interactable);

		Print(FString::Printf(TEXT("[NPC] %s | 状态=%s 可触发=%s 通道=%d 我方重叠碰撞体=%d | 占用者=%s"),
			*NPC->GetName(),
			*UEnum::GetValueAsString(NpcState),
			bCanTrigger ? TEXT("true") : TEXT("false"),
			(int32)IActorInteractableInterface::Execute_GetCollisionChannel(Interactable),
			OverlapCount,
			BoundOwner
				? *FString::Printf(TEXT("%s (玩家控制=%s)"), *BoundOwner->GetName(),
					(BoundPawn && BoundPawn->IsPlayerControlled()) ? TEXT("是") : TEXT("否"))
				: TEXT("无")),
			bCanTrigger ? FColor::Green : FColor::Red);
	}

	if (!bFoundNPC)
	{
		Print(TEXT("场景内没有 ABaseNPC"), FColor::Red);
	}
}


void ABasePXCharacter::TryUseSkill()
{
	// 技能/冲刺入口一律先结束蓄力态，避免蓄力挂在技能动作上：
	// - 蓄力态按技能键 = 强化剑锋闪：先取出强度，再按"已被本次释放消耗"收口（保留释放锁存）
	// - 其余情况按"打断"收口（连空中缓存一起丢弃）
	// 技能收尾窗口内不算蓄力技能：那条路径只触发技能结束，不消费蓄力
	const bool bChargeSkill = bAttackHolding && IsMeleeChargeEnabled() && !AbilityComponent->bSkillEndTriggerWindowOpen;
	const float ChargeStrength = bChargeSkill ? GetAttackChargeScale() : -1.f;

	CancelAttackHold(bChargeSkill);
	if (bChargeSkill)
	{
		ChargeStrengthLatch = ChargeStrength;
	}

	if (AbilityComponent->bSkillEndTriggerWindowOpen)
	{
		AbilityComponent->OnSkillEndTrigger();
	}
	else if (bChargeSkill)
	{
		// 蓄力技能开始（强化剑锋闪）：技能效果结束时 OnSkillEffectEnd 补发 AttackSkillEnd
		bInHoldingSkill = true;
		BP_OnUseChargeSkill(ChargeStrength);
	}
	else
	{
		BP_TryUseSkill();

		if (AbilityComponent)
		{
			if (AbilityComponent->HasExtendData(TAG("Ability.MoonStep")))
			{
				CurJumpCount -- ;
			}
		}
	}
}

void ABasePXCharacter::AddInteractableItem(ABaseInteractableItem* Item)
{
	InteractableItems.Add(Item);
}

void ABasePXCharacter::RemoveInteractableItem(ABaseInteractableItem* Item)
{
	if (InteractableItems.Contains(Item))
	{
		InteractableItems.Remove(Item);
	}
}

void ABasePXCharacter::OnAttributeChanged(const FGameplayAttribute& Attribute, float OldValue, float NewValue)
{
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(CachedASC)
	
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(Movement)

	if (Attribute == UPXAttributeSet::GetHPAttribute())
	{
		OnHPChanged(OldValue, NewValue);
	}
	else if (Attribute == UPXAttributeSet::GetCurMaxHPAttribute())
	{
			
	}
	else if (Attribute == UPXAttributeSet::GetCurSpeedAttribute())
	{
		Movement->MaxWalkSpeed = NewValue - GetAttackHoldMoveSpeedSub();
	}
	else if (Attribute == UPXAttributeSet::GetCurAccelerationAttribute())
	{
		Movement->MaxAcceleration = NewValue;
	}
	else if (Attribute == UPXAttributeSet::GetCurJumpSpeedAttribute())
	{
		Movement->JumpZVelocity = NewValue;
	}
	else if (Attribute == UPXAttributeSet::GetCurGravityScaleAttribute())
	{
		Movement->GravityScale = NewValue;
	}
	else if (Attribute == UPXAttributeSet::GetCurAirControlAttribute())
	{
		Movement->AirControl = NewValue;
	}
	else if (Attribute == UPXAttributeSet::GetCurJumpMaxHoldTimeAttribute())
	{
		JumpMaxHoldTime = NewValue;
	}
	else if (Attribute == UPXAttributeSet::GetCurMaxJumpCountAttribute())
	{
		MaxJumpCount = NewValue;
	}
	else if (Attribute == UPXAttributeSet::GetCurBodySizeScaleAttribute())
	{
		SetActorScale3D(FVector(NewValue));
	}
	else if (Attribute == UPXAttributeSet::GetCurSightAttribute())
	{
		FVector Location = GetActorLocation();

		float BasicSight = CachedASC->GetAttributeValue(EPXAttribute::BasicSight);
		CurSpringArmLength = NewValue;
		if (PlayerStatusWidget)
		{
			PlayerStatusWidget->UpdateDark(NewValue / BasicSight);
		}
		if (BasicSight > NewValue)
		{
			UCommonFuncLib::SpawnFloatingText(LOCTEXT("Buff_Myopia", "短视"),
				Location + FVector(10.0, 0, 20),
				FLinearColor::White,
				FVector2D(0.9, 0.9)
			);
		}
		else
		{
			UCommonFuncLib::SpawnFloatingText(LOCTEXT("Buff_Hyperopia", "远视"),
				Location + FVector(-50, 0, 20),
			FLinearColor::Gray);
		}
	}

	else if (Attribute == UPXAttributeSet::GetCurSpeedAttribute())
	{
		FVector Location = GetActorLocation();
		
		float BasicSpeed = CachedASC->GetAttributeValue(EPXAttribute::BasicSpeed);
		if (BasicSpeed > NewValue)
		{
			UCommonFuncLib::SpawnFloatingText( LOCTEXT("BUFF_SLOWDOWN", "减速"),
					Location + FVector(20, 0, 20),
					FLinearColor::Gray);
		}
		else if (NewValue > OldValue)
		{
			UCommonFuncLib::SpawnFloatingText( LOCTEXT("BUFF_SPEEDUP", "加速"),
					Location + FVector(-30, 0, 20),
					FLinearColor::White);
		}
	}
}

float ABasePXCharacter::GetDashSpeedValue()
{
	const float BaseDashSpeed = CachedASC ? CachedASC->GetAttributeValue(EPXAttribute::CurDashSpeed) : 0.0f;

	// 蓄力释放窗口内：冲刺速度按蓄力强度放大（时长恒定 = 冲刺距离放大；无蓄力时倍率为 1，行为不变）
	return BaseDashSpeed * GetAttackChargeSpeedScale();
}

void ABasePXCharacter::OnLevelLoading_Implementation(FGameplayTag Channel, const FDefaultEmptyMessage& Message)
{

}

void ABasePXCharacter::OnLevelLoaded_Implementation(FGameplayTag Channel, const FDefaultEmptyMessage& Message)
{
}



#undef LOCTEXT_NAMESPACE
