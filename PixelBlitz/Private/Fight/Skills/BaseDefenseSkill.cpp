// Fill out your copyright notice in the Description page of Project Settings.


#include "Fight/Skills/BaseDefenseSkill.h"

#include "Components/BoxComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "Sound/SoundCue.h"
#include "Utilitys/SoundFuncLib.h"
#include "Character/Components/AbilityComponent.h"
#include "Character/Components/BuffComponent.h"


void ABaseDefenseSkill::OnDefenseEffect_Implementation(AActor* Actor)
{
	if (DataAsset)
	{
		if (DataAsset->NS_OnEffect)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), DataAsset->NS_OnEffect, GetActorLocation());
		}
		if (DataAsset->SC_OnEffect)
		{
			USoundFuncLib::PlaySoundAtLocation(DataAsset->SC_OnEffect, GetActorLocation());
		}
	}
}

float ABaseDefenseSkill::GetDamageRemPercent() const
{
	// 无 DataAsset 的盾（如未配表的 BP 盾）按原样放行处理，避免误伤
	return DataAsset ? DataAsset->DamageRemPercent : 1.0f;
}

void ABaseDefenseSkill::BeginPlay()
{
	Super::BeginPlay();

	if (DataAsset)
	{
		AbilityTag = DataAsset->AbilityTag;
		Priority = DataAsset->Priority;
	}

	// 开局即为「可被攻击触发」状态：显示 BuffOnWidget 图标 + 点亮常驻 Niagara
	EnsureNiagaraOnActive();
	SetEffective(true);

	// 接管 BP 组件面板里的 Box（旧 B_BaseDefenseSkill 的 On Component Begin Overlap 图）
	BindDefenseBoxOverlap();
}

void ABaseDefenseSkill::BindDefenseBoxOverlap()
{
	// 组件由技能 BP 提供（尺寸/碰撞配置仍在 BP 里调），C++ 不新建，避免与 BP 组件重复
	if (UBoxComponent* DefenseBox = GetComponentByClass<UBoxComponent>())
	{
		DefenseBox->OnComponentBeginOverlap.AddUniqueDynamic(
			this, &ABaseDefenseSkill::OnDefenseBoxBeginOverlap);
	}
}

void ABaseDefenseSkill::OnDefenseBoxBeginOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	// 护盾 CD 中不再播防御特效，与 BuffOnWidget / 常驻 Niagara 状态保持一致
	if (!bEffective) return;

	// 对应旧 BP：Other Actor → Cast To BaseSkill → GetOwner → CanDamageEffect（阵营过滤）
	const ABaseSkill* OtherSkill = Cast<ABaseSkill>(OtherActor);
	if (!IsValid(OtherSkill)) return;

	AActor* DamageMaker = OtherSkill->GetOwner();
	if (!CanDamageEffect(DamageMaker)) return;

	// 对应旧 BP：EffectSpan 时间窗，避免同一波攻击的连续 Overlap 反复刷特效/音效
	const float Span = DataAsset ? FMath::Max(0.f, DataAsset->EffectSpan) : 0.f;
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (Now - LastDefenseEffectTime < Span) return;
	LastDefenseEffectTime = Now;

	OnDefenseEffect(OtherActor);
}

void ABaseDefenseSkill::EnsureNiagaraOnActive()
{
	if (IsValid(ActiveNiagaraComponent)) return;

	// 优先：DataAsset 配置的 NiagaraOnActive，挂到技能 Actor 自身的根组件
	// （技能已 Attach 到角色，位置/朝向跟随技能摆放；组件随技能 Actor 销毁，
	// 生命周期完全自治，不会被角色侧清理/重置误伤——旧实现挂角色 RootComponent 导致特效莫名消失）
	if (DataAsset && DataAsset->NiagaraOnActive && GetRootComponent())
	{
		ActiveNiagaraComponent = UNiagaraFunctionLibrary::SpawnSystemAttached(
			DataAsset->NiagaraOnActive,
			GetRootComponent(),
			NAME_None,
			FVector::ZeroVector,
			FRotator::ZeroRotator,
			EAttachLocation::KeepRelativeOffset,
			false,  // bAutoDestroy=false：显隐由 SetEffective 控制，销毁随技能 Actor
			false); // bAutoActivate=false：由 SetEffective(true) 激活
		return;
	}

	// 回退：复用技能 BP 自带的 NiagaraComponent（组件面板方案，未在 DA 配置时兼容旧 BP）
	ActiveNiagaraComponent = GetComponentByClass<UNiagaraComponent>();
}

void ABaseDefenseSkill::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// 对应旧 BP EndPlay：Clear and Invalidate Timer by Handle
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(EffectiveTimer);
	}

	// 常驻 Niagara 挂在技能 Actor 自身，随 Actor 销毁自动回收，无需手工销毁
	ActiveNiagaraComponent = nullptr;

	Super::EndPlay(EndPlayReason);
}

bool ABaseDefenseSkill::OnBeAttacked(AActor* Maker, int InDamage, int& OutDamage)
{
	OutDamage = InDamage;

	if (!bEffective) return false;

	// 受击表现（NS_OnEffect/SC_OnEffect）：旧 BP 的 OnBeAttacked 图负责播放，迁移到 C++ 时遗漏。
	// 此路径天然被 bEffective 节流（触发即进 CD，CD 中直接放行不播），无需再走 EffectSpan
	OnDefenseEffect(Maker);

	Super::OnBeAttacked(Maker, InDamage, OutDamage);

	ConsumeEffective();
	return true;
}

void ABaseDefenseSkill::SetEffective(bool bNewEffective)
{
	bEffective = bNewEffective;
	AActor* OwnerActor = GetOwner();

	// BuffOnWidget：可被攻击触发时显示，触发后移除
	// 表行 Tag 就是 AbilityTag 本身（如 Ability.MagicShield）；AbilityTag+".CD" 只作 ExtendData 键，不作图标
	if (OwnerActor)
	{
		if (UBuffComponent* BuffComponent = OwnerActor->GetComponentByClass<UBuffComponent>())
		{
			if (bEffective)
			{
				BuffComponent->AddBuffByTag(AbilityTag, false);
			}
			else
			{
				BuffComponent->RemoveBuff(AbilityTag, true);
			}
		}
	}

	// 常驻 Niagara：BeginPlay 已确定来源，这里只做显隐/激活（对应旧 BP 的 Set Visibility / Activate System）
	if (IsValid(ActiveNiagaraComponent))
	{
		if (bEffective)
		{
			// 对应旧 BP 的 Activate System（NS_MagicShield）：重新激活常驻护盾特效
			ActiveNiagaraComponent->SetVisibility(true, true);
			ActiveNiagaraComponent->Activate(true);
		}
		else
		{
			ActiveNiagaraComponent->DeactivateImmediate();
			ActiveNiagaraComponent->SetVisibility(false, true);
		}
	}
}

void ABaseDefenseSkill::ConsumeEffective()
{
	// CD Tag 硬规定 = AbilityTag + ".CD"（如 Ability.MagicShield.CD / Ability.Mobiliarbus.CD）。
	// 在触发时读取而非 BeginPlay：LoadAbilities 中 ExtendData 的填充晚于技能 Spawn，开局读不到。
	// FindExtendData 返回值区分「未配置 .CD」与「配置为 0」：两者都按无 CD 处理，但流程一致
	float CooldownSeconds = 0.f;
	bool bHasCD = false;
	if (AActor* OwnerActor = GetOwner())
	{
		if (UAbilityComponent* AbilityComponent = OwnerActor->GetComponentByClass<UAbilityComponent>())
		{
			const FName CDTagName(*FString::Printf(TEXT("%s.CD"), *AbilityTag.ToString()));
			// false = 未注册时静默返回空 Tag，避免漏注册 CD Tag 时 ensure 报错
			bHasCD = AbilityComponent->FindExtendData(FGameplayTag::RequestGameplayTag(CDTagName, false), CooldownSeconds);
		}
	}

	// 无论有无 CD 都走一遍完整流程：SetEffective(false) 移除 BuffOnWidget 图标 + 熄灭常驻
	// Niagara，保证触发表现与有 CD 的盾一致；区别只在重新点亮的时机
	SetEffective(false);

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(EffectiveTimer);
		if (bHasCD && CooldownSeconds > 0.f)
		{
			World->GetTimerManager().SetTimer(
				EffectiveTimer, this, &ABaseDefenseSkill::MakeEffective, CooldownSeconds, false);
		}
		else
		{
			// 未配置 .CD / CD=0：下一帧重新点亮（SetTimer 0 秒会被 FTimerManager 丢弃，见
			// GoldSubstitute 同款注释），盾只熄灭一帧、不会锁死
			World->GetTimerManager().SetTimerForNextTick(this, &ABaseDefenseSkill::MakeEffective);
		}
	}
}

void ABaseDefenseSkill::MakeEffective()
{
	SetEffective(true);
}
