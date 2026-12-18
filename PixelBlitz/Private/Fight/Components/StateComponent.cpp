// Fill out your copyright notice in the Description page of Project Settings.


#include "Fight/Components/StateComponent.h"

#include "PaperFlipbookComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GAS/AttributeSet/PXAttributeSet.h"
#include "Interfaces/Fight_Interface.h"
#include "Kismet/GameplayStatics.h"
#include "Utilitys/CommonFuncLib.h"
#include "AbilitySystemGlobals.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "PixelBlitz.h"
#include "Character/Components/AbilityComponent.h"
#include "Character/BasePXCharacter.h"
#include "Core/PXGameState.h"
#include "GAS/PXASComponent.h"
#include "Settings/PXSettingsShared.h"
#include "Settings/Config/PXCameraSourceDataAsset.h"
#include "Settings/Config/PXCustomSettings.h"
#include "Settings/Config/PXForceFeedbackEffectDataAsset.h"
#include "Settings/Config/PXResourceDataAsset.h"
#include "Subsystems/TimerManagerFuncLib.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Utilitys/DebugFuncLab.h"
#include "Utilitys/PXGameplayStatics.h"
#include "Enemy/BaseEnemy.h"
#include "Enemy/EnemyDataAsset.h"

#define LOCTEXT_NAMESPACE "PX"

class ULegacyCameraShake;

int UStateComponent::CalAcceptDamage(int InDamage, AActor* Maker)
{
	AActor* Owner = GetOwner();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN_VAL(Owner, InDamage)
	if (!Owner->Implements<UFight_Interface>()) return InDamage;
	if (GetHP() <= 0) return 0;
	
	int DamagePlus = 0;
	if (Maker && Maker->Implements<UFight_Interface>())
	{
		DamagePlus = IFight_Interface::Execute_DamagePlus(Maker, InDamage, Owner);
	}
	
	return InDamage + DamagePlus;
}

void UStateComponent::OnHurtInvulnerable()
{
	SetInvulnerable(false);
	FName TimerName = FName( GetReadableName()+ "_OnHurtInvulnerable");
	
	UTimerManagerFuncLib::SetRetriggerableDelay(GetWorld(), TimerName,
[WeakThis = TWeakObjectPtr(this)]
	{
		if (!WeakThis.IsValid()) return;
		WeakThis->InvulnerableForDuration(WeakThis->InvulnerableDuration);
	}, OnHurtInvulnerableDelay);
}

void UStateComponent::InvulnerableForDuration(float duration)
{
	SetInvulnerable(true);
	UTimerManagerFuncLib::SetDelaySafe(GetWorld(), this, &UStateComponent::SetInvulnerable, duration, false);
}

void UStateComponent::FlashForDuration(float Duration, float FlashRate, FLinearColor FlashColor) 
{
	UWorld* World = GetWorld();
	if (!World) return;

	int FlashTimes = Duration / FlashRate;
	if (FlashTimes % 2 == 1) FlashTimes++;
	
	FName TimerName = FName("UHealthComponent::FlashForDuration" + FGuid::NewGuid().ToString());
	UTimerManagerFuncLib::SetDelayLoop(World, TimerName,
		[WeakThis = TWeakObjectPtr(this), FlashColor]
		{
			if (!WeakThis.IsValid()) return;
			
			UPaperFlipbookComponent* PF = WeakThis->GetOwner()->GetComponentByClass<UPaperFlipbookComponent>();
			if (!PF) return;
			
			WeakThis->bFlashing = !WeakThis->bFlashing;
			PF->SetSpriteColor(WeakThis->bFlashing ? FlashColor :
				FMath::GetMappedRangeValueClamped(FVector2D(0.2f, 1),FVector2D(0.4, 1), WeakThis->GetHPPercent()) * FLinearColor::White
			);
		}, FlashRate, -1, FlashTimes);
}

FVector UStateComponent::CalRepel(FVector& IncomeRepel, const AActor* Instigator) const
{
	if (!IsValid(Instigator)) return IncomeRepel;
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN_VAL(CachedASC, IncomeRepel)
	
	IncomeRepel.X = IncomeRepel.X > 0 ? FMath::Max(IncomeRepel.X - RepelResistance.X, 0) : FMath::Min(IncomeRepel.X + RepelResistance.X, 0);
	IncomeRepel.Y = IncomeRepel.Y > 0 ? FMath::Max(IncomeRepel.Y - RepelResistance.Y, 0) : FMath::Min(IncomeRepel.Y + RepelResistance.Y, 0);
	IncomeRepel.Z = IncomeRepel.Z > 0 ? FMath::Max(IncomeRepel.Z - RepelResistance.Z, 0) : FMath::Min(IncomeRepel.Z + RepelResistance.Z, 0);
	
	FVector Result = (GetOwner()->GetActorLocation() - Instigator->GetActorLocation()).GetSafeNormal2D() * IncomeRepel.Size2D();
	Result.Z = IncomeRepel.Z;
	return Result;
}

// Sets default values for this component's properties
UStateComponent::UStateComponent()
{
	// Set this component to be initialized when the game starts, and to be ticked every frame.  You can turn these features
	// off to improve performance if you don't need them.
	PrimaryComponentTick.bCanEverTick = true;
}

void UStateComponent::SetInvulnerable(const bool v)
{
	bInvulnerable = v;
}

void UStateComponent::SetHP(const int32 value)
{
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(CachedASC)

	int CurrentHealth = FMath::Clamp(value, 0, GetMaxHP());
	CachedASC->SetAttributeValue(EPXAttribute::HP, CurrentHealth);
}

void UStateComponent::IncreaseHP(int32 value, AActor* Instigator)
{
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(CachedASC)
	const UPXAttributeSet* PixelAS = CachedASC->GetSet<UPXAttributeSet>();
	if (!IsValid(PixelAS)) return;

	CachedASC->ModifyAttributeValue(EPXAttribute::HP, value);
}


// Called when the game starts
void UStateComponent::BeginPlay()
{
	Super::BeginPlay();

	bOwnerIsPlayer = IFight_Interface::Execute_GetOwnCamp(GetOwner()).HasTag(FGameplayTag::RequestGameplayTag(FName("Player")));

	// 动态生成的角色此刻 PlayerState 可能还不存在，ASC 会解析失败；
	// 先尝试一次，失败则交给 ScheduleASCRetry 补齐。
	RefreshASC();

	OnHPChanged.AddDynamic(this, &UStateComponent::Event_OnHPChanged);

	AActor* Owner = GetOwner();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(Owner)
	
	FName TimerName_HPRecover = FName(Owner->GetName() + "_UStateComponent_HPRecover");
	UTimerManagerFuncLib::SetDelayLoop(GetWorld(), TimerName_HPRecover, [WeakThis = TWeakObjectPtr(this)]
	{
		if (!WeakThis.IsValid()) return;
		if (!WeakThis->CachedASC) return;
		float RecoverValue = WeakThis->CachedASC->GetAttributeValue(EPXAttribute::CurHPRecoverValue);
		WeakThis->IncreaseHP(RecoverValue, WeakThis->GetOwner());
	}, HPRecoverInterval);

	FName TimerName_EPRecover = FName(Owner->GetName() + "_UStateComponent_EPRecover");
	UTimerManagerFuncLib::SetDelayLoop(GetWorld(), TimerName_EPRecover, [WeakThis = TWeakObjectPtr(this)]
	{
		if (!WeakThis.IsValid()) return;
		if (!WeakThis->CachedASC) return;
		float RecoverValue = WeakThis->CachedASC->GetAttributeValue(EPXAttribute::CurEPRecoverValue);
		WeakThis->IncreaseEP(RecoverValue);
	}, EPRecoverInterval);
	
	// 击退值初始化（ASC 未就绪时跳过，等 Tick 里 RefreshASC 成功后再补）
	InitRepelResistanceFromASC();
}

void UStateComponent::RefreshASC()
{
	if (IsValid(CachedASC)) return;

	AActor* Owner = GetOwner();
	if (!IsValid(Owner)) return;

	// 1. 走 IAbilitySystemInterface（玩家角色的 ASC 在 PlayerState 上）
	if (IAbilitySystemInterface* ASI = Cast<IAbilitySystemInterface>(Owner))
	{
		CachedASC = Cast<UPXASComponent>(ASI->GetAbilitySystemComponent());
	}

	// 2. 兜底：从 Actor/PlayerState 上查找
	if (!CachedASC)
	{
		CachedASC = Cast<UPXASComponent>(UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Owner));
	}

	if (CachedASC)
	{
		InitRepelResistanceFromASC();
	}
}

void UStateComponent::InitRepelResistanceFromASC()
{
	// ⚠️ CachedASC 可能为空（角色没有 ASC 或 ASC 尚未初始化），必须判空
	if (!CachedASC) return;

	const float CurRepelResist = CachedASC->GetAttributeValue(EPXAttribute::CurRepelResist);
	if (CurRepelResist > 0)
	{
		RepelResistance = FVector(CurRepelResist);
	}
}

void UStateComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Super::EndPlay(EndPlayReason);

	OnHPChanged.RemoveAll(this);
}


// Called every frame
void UStateComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// ASC 可能晚于组件 BeginPlay 就绪（玩家 ASC 挂在 PlayerState 上），
	// 未解析到就惰性补齐；解析成功后该分支不再进入。
	if (!IsValid(CachedASC))
	{
		RefreshASC();
	}
}



void UStateComponent::Event_OnHPChanged(int OldValue, int NewValue)
{
	int32 ChangedHP = OldValue - NewValue;
	if (ChangedHP > 0)
	{
		if (ChangedHP > 0.1 * GetMaxHP())
		{
			float HurtDuration = CalHurtDuration(ChangedHP);
			// 触发受伤闪烁
			FlashForDuration(HurtDuration);
			// 触发无敌帧
			OnHurtInvulnerable();
		}
	}
}

int UStateComponent::GetHP()
{
	return CachedASC ? CachedASC->GetAttributeValue(EPXAttribute::HP) : 0;
}

int UStateComponent::GetMaxHP()
{
	return CachedASC ? CachedASC->GetAttributeValue(EPXAttribute::CurMaxHP) : 100;
}

float UStateComponent::GetHPPercent()
{
	return float(GetHP()) / float(GetMaxHP());
}

void UStateComponent::DecreaseHP(int Damage, AActor* Maker, const FVector KnockbackForce, bool bForce)
{
	if (Damage <= 0) return;
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->Implements<UFight_Interface>()) return;
	
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(CachedASC);

	if (bInvulnerable && !bForce)
	{
		IFight_Interface::Execute_OnBeAttacked_Invulnerable(Owner);
		return;
	}

	int OutDamage = Damage;

	IFight_Interface::Execute_OnBeAttacked(Owner, Maker, Damage, OutDamage, bForce);
	// 【临时诊断】金币替身「扣款成功但仍死亡」排查：看 bForce 是否吞掉盾链改写（链出=入伤即中招）。定位后删除。
	UE_LOG(LogTemp, Log, TEXT("[GoldSubDiag] 盾链后: 入伤=%d bForce=%d 盾链出=%d Maker=%s"),
		Damage, bForce ? 1 : 0, OutDamage, Maker ? *Maker->GetName() : TEXT("None"));
	const float KnockbackScale = Damage > 0 ? FMath::Max(static_cast<float>(OutDamage), 0.0f) / static_cast<float>(Damage) : 0.0f;
	KnockBack(KnockbackForce * KnockbackScale, Maker);
	
	
	if (OutDamage <= 0) return;

	int calDamage = CalAcceptDamage(OutDamage, Maker);
	const int Diag_CalDamage = calDamage;
	calDamage = IFight_Interface::Execute_OnDefendingHit(Owner, calDamage);

	int preHealth = CachedASC->GetAttributeValue(EPXAttribute::HP);
	int CurrentHealth = FMath::Max(preHealth - calDamage, 0);
	// 【临时诊断】看链后是否被 Maker 的 DamagePlus / OnDefendingHit 抬回去（替身后 finalHP 应=1）。定位后删除。
	UE_LOG(LogTemp, Log, TEXT("[GoldSubDiag] 结算: CalAccept=%d OnDefending后=%d preHP=%d finalHP=%d"),
		Diag_CalDamage, calDamage, preHealth, CurrentHealth);
	int ChangedValue = FMath::Abs(preHealth - CurrentHealth);
	// 致命伤时在 floor 到 0 之前记录真实伤害（超额部分属性层看不到）；非致命清零。
	// （金币替身已迁移至盾链 ADefenseSkill_GoldSubstitute，伤害在入 HP 前被改写、致命不再发生，本字段自动归 0。）
	PendingLethalDamage = CurrentHealth <= 0 ? calDamage : 0;
	if (ChangedValue <= 0) return;
	
	UPXSettingsShared* SettingsShared = UPXGameplayStatics::GetSettingsShared(GetWorld());
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(SettingsShared);
	
	if (SettingsShared->GetShowBloodVFX())
	{
		const UPXCustomSettings* Settings = GetDefault<UPXCustomSettings>();
		CHECK_RAW_POINTER_IS_VALID_OR_RETURN(Settings)

		const UPXResourceDataAsset* ResourceDataAsset = Settings->ResourceDataAsset.LoadSynchronous();
		CHECK_RAW_POINTER_IS_VALID_OR_RETURN(ResourceDataAsset)
		
		// 怪物受击时套用其 DataAsset 配置的血液颜色（与 NS_Die 同源）。
		// 定稿：此处有意直接反向 cast ABaseEnemy 取配置（单一消费者，直观高效），
		// 不走 Fight_Interface 间接层；若未来出现第二种 Owner 类型再考虑接口化。
		const ABaseEnemy* Enemy = Cast<ABaseEnemy>(Owner);
		const UEnemyDataAsset* EnemyData = Enemy ? Enemy->GetDataAsset() : nullptr;

		if ( ChangedValue < 10)
		{
			if (UNiagaraSystem* NS_HitBlood_Little = ResourceDataAsset->NS_HitBlood_Little.LoadSynchronous())
			{
				if (UNiagaraComponent* NSEffect = UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), NS_HitBlood_Little, Owner->GetActorLocation()))
				{
					if (EnemyData)
					{
						NSEffect->SetVariableLinearColor(TEXT("ColorA"), EnemyData->NSDieColorA);
						NSEffect->SetVariableLinearColor(TEXT("ColorB"), EnemyData->NSDieColorB);
					}
				}
			}
		}
		else
		{
			if (Maker)
			{
				if (UNiagaraSystem* NS_HitBlood = ResourceDataAsset->NS_HitBlood.LoadSynchronous())
				{
					UNiagaraComponent* NSEffect = UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), NS_HitBlood, Owner->GetActorLocation());
					if (NSEffect)
					{
						NSEffect->SetVariableVec3(FName("Dir"), (Owner->GetActorLocation() - Maker->GetActorLocation()).GetSafeNormal());
						if (EnemyData)
						{
							NSEffect->SetVariableLinearColor(TEXT("ColorA"), EnemyData->NSDieColorA);
							NSEffect->SetVariableLinearColor(TEXT("ColorB"), EnemyData->NSDieColorB);
						}
					}
				}
			}
		}
	}
	CachedASC->SetAttributeValue(EPXAttribute::HP, CurrentHealth);
}

void UStateComponent::KnockBack(FVector Repel, AActor* Maker)
{
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(GetOwner());
	UAbilityComponent* AbilityComponent = GetOwner()->GetComponentByClass<UAbilityComponent>();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(AbilityComponent);

	if (bInvulnerable) return;
	
	if (AbilityComponent->HasExtendData(TAG("Ability.InRock")))
	{
		UCommonFuncLib::SpawnFloatingText(LOCTEXT("BUFF_INROCK", "霸体"),
			GetOwner()->GetActorLocation(), FColor::Purple, FVector2D(0.8, 0.8));
	}

	Repel = CalRepel(Repel, Maker) * KnockBackMultiplier;
	if (UCharacterMovementComponent* MovementComponent = GetOwner()->GetComponentByClass<UCharacterMovementComponent>())
	{
		MovementComponent->StopMovementImmediately();
		MovementComponent->AddImpulse(Repel , true);
	}

	const UPXCustomSettings* CustomSettings = GetDefault<UPXCustomSettings>();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(CustomSettings)
	UPXCameraResourceDataAsset* CameraShakeDataAsset = CustomSettings->CameraResourceDataAsset.LoadSynchronous();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(CameraShakeDataAsset)
	UPXForceFeedbackEffectDataAsset* ForceFeedbackEffectDataAsset = CustomSettings->ForceFeedbackEffectDataAsset.LoadSynchronous();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(ForceFeedbackEffectDataAsset)
	const UPXResourceDataAsset* ResourceDataAsset = CustomSettings->ResourceDataAsset.LoadSynchronous();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(ResourceDataAsset)
	
	if (!GetOwner()->Implements<UFight_Interface>()) return;

	APawn* OwnerPawn = GetOwner<APawn>();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(OwnerPawn)
	
	FVector ownerLocation = OwnerPawn->GetActorLocation();
	// 如果受力大于300则属于强效击退
	const UWorld* World = GetWorld();
	if (World && Repel.Size() > MinPowerRepelForceValue)
	{
		if (bOwnerIsPlayer && OwnerPawn->GetController() && OwnerPawn->GetController()->IsLocalController())
		{
			UGameplayStatics::PlayWorldCameraShake(World, CameraShakeDataAsset->PlayerHitedShake_Powerful,
				ownerLocation, 0, 500, 0, true);
			UPXGameplayStatics::SpawnForceFeedbackAttached(OwnerPawn, ForceFeedbackEffectDataAsset->HugeKnockback.LoadSynchronous(), GetOwner()->GetRootComponent());
		}
		else
		{
			UGameplayStatics::PlayWorldCameraShake(World, CameraShakeDataAsset->PlayerHitedShake_Powerful,
				ownerLocation, 0, 500, 0.2, true);
		}
		// 强击退动画方向走缓存：PowerRepulsion 接口只传力度，方向由此写入角色。
		// 有意反向 cast 具体角色类（单一消费者），不引入接口间接层；Repel 已是 CalRepel 后的最终冲量。
		if (ABasePXCharacter* PXCharacter = Cast<ABasePXCharacter>(GetOwner()))
		{
			PXCharacter->SetKnockbackForceDir(Repel);
		}
		IFight_Interface::Execute_PowerRepulsion(GetOwner(), Repel.Size());

		UNiagaraComponent* NS_HitSmoke = UNiagaraFunctionLibrary::SpawnSystemAttached(ResourceDataAsset->NS_HitSmoke.LoadSynchronous(),
			OwnerPawn->GetRootComponent(), 
			FName(""),
			FVector::ZeroVector,
			FRotator::ZeroRotator,
			EAttachLocation::Type::KeepRelativeOffset,
			true,
			true,
			ENCPoolMethod::None,
			true
		);
		NS_HitSmoke->SetVariableFloat(FName("Power"), Repel.Size() / 1.5);
	}
	else
	{
		if (bOwnerIsPlayer && OwnerPawn->GetController() && OwnerPawn->GetController()->IsLocalController())
		{
			UGameplayStatics::PlayWorldCameraShake(World, CameraShakeDataAsset->PlayerHitedShake,
				ownerLocation, 0, 500, 0, true);
			UPXGameplayStatics::SpawnForceFeedbackAttached(OwnerPawn, ForceFeedbackEffectDataAsset->Knockback.LoadSynchronous(), GetOwner()->GetRootComponent());
		}
		else
		{
			UGameplayStatics::PlayWorldCameraShake(World, CameraShakeDataAsset->MonsterHitedShake,
				ownerLocation, 0, 500, 1, true);
		}
	}
	
}

float UStateComponent::CalHurtDuration(int32 ChangedHP)
{
	if (ChangedHP > GetMaxHP() * 0.1)
	{
		return 0.18f * (1 + ChangedHP / GetMaxHP());
	}

	return 0.1f;
}

int32 UStateComponent::CalEPCustomInFact(int32 Amount)
{
	APXGameState* GS = UPXGameplayStatics::GetGameState(GetWorld());
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN_VAL(GS, Amount)
	
	return FMath::RoundToInt(Amount * (GS->GetEPConsumePlusPercent() + 1.0f));
}

bool UStateComponent::DecreaseEP(int32 Amount)
{
	APXGameState* GS = UPXGameplayStatics::GetGameState(GetWorld());
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN_VAL(GS, false)
	
	int32 Consume = CalEPCustomInFact(Amount);

	if (!IsEPEnough(Consume, true)) return false;

	if (UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner()))
	{
		if (const UPXAttributeSet* PixelAS = TargetASC->GetSet<UPXAttributeSet>())
		{
			float CurValue = PixelAS->GetEP();
			
			if (CurValue >= Consume)
			{
				CurValue -= Consume;
				TargetASC->SetNumericAttributeBase(UPXAttributeSet::GetEPAttribute(), CurValue);
				return true;
			}
		}
	}

	return false;
}

void UStateComponent::IncreaseEP(int32 Amount)
{
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(CachedASC)
	float NewValue = FMath::Min(CachedASC->GetAttributeValue(EPXAttribute::EP) + Amount, CachedASC->GetAttributeValue(EPXAttribute::CurMaxEP));
	CachedASC->SetAttributeValue(EPXAttribute::EP, NewValue);
}

void UStateComponent::SetEP(int32 NewValue)
{
	if (const AActor* TargetActor = GetOwner())
	{
		if (UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(TargetActor))
		{
			TargetASC->SetNumericAttributeBase(UPXAttributeSet::GetEPAttribute(), NewValue);
		}
	}
}

int32 UStateComponent::GetCurrentEP()
{
	if (const AActor* TargetActor = GetOwner())
	{
		if (UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(TargetActor))
		{
			if (const UPXAttributeSet* PixelAS = TargetASC->GetSet<UPXAttributeSet>())
			{
				return PixelAS->GetEP();
			}
		}
	}
	return 0;
}

int32 UStateComponent::GetMaxEP()
{
	if (const AActor* TargetActor = GetOwner())
	{
		if (UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(TargetActor))
		{
			if (const UPXAttributeSet* PixelAS = TargetASC->GetSet<UPXAttributeSet>())
			{
				return PixelAS->GetCurMaxEP();
			}
		}
	}
	return 100;
}

void UStateComponent::SetMaxEP(int32 NewValue)
{
	UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
	if (!IsValid(TargetASC)) return;
	const UPXAttributeSet* PixelAS = TargetASC->GetSet<UPXAttributeSet>();
	if (!IsValid(PixelAS)) return;

	NewValue = FMath::Max(NewValue, 0);
	TargetASC->SetNumericAttributeBase(UPXAttributeSet::GetCurMaxEPAttribute(), NewValue);
	TargetASC->SetNumericAttributeBase(UPXAttributeSet::GetEPAttribute(), NewValue);
}

bool UStateComponent::IsEPEnough(int32 Cost, bool bNeedTip)
{
	Cost = CalEPCustomInFact(Cost);

	if (const AActor* TargetActor = GetOwner())
	{
		if (UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(TargetActor))
		{
			if (const UPXAttributeSet* PixelAS = TargetASC->GetSet<UPXAttributeSet>())
			{
				return PixelAS->GetEP() >= Cost;
			}
		}
	}

	if (bNeedTip)
	{
		UCommonFuncLib::SpawnCenterTip(LOCTEXT("EP_NOT_ENOUGH", "体力不足"),
			FLinearColor::White, FVector2D(0, 300));
	}

	return false;
}

#undef LOCTEXT_NAMESPACE
