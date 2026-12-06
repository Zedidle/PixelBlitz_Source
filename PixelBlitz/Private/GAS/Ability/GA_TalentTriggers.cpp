#include "GAS/Ability/GA_TalentTriggers.h"

#include "Character/BasePXCharacter.h"
#include "Character/Components/AbilityComponent.h"
#include "Character/Components/BuffComponent.h"
#include "Core/PXSaveGameSubSystemFuncLib.h"
#include "Fight/Components/StateComponent.h"
#include "PixelBlitz/PixelBlitz.h"
#include "Subsystems/TimerManagerFuncLib.h"
#include "Utilitys/GoldEconomyFuncLib.h"

#define LOCTEXT_NAMESPACE "PX"

// ================= 踏风波 =================

UGA_StepWindWave::UGA_StepWindWave()
{
	SetAssetTags(FGameplayTagContainer(TAG("Ability.StepWindWave")));
}

void UGA_StepWindWave::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                       const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
                                       const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	ABasePXCharacter* PXCharacter = Cast<ABasePXCharacter>(GetPawn());
	if (!PXCharacter || !PXCharacter->AbilityComponent || !PXCharacter->BuffComponent)
	{
		K2_EndAbility();
		return;
	}

	// 与原 Skill_StepWindWave::OnCrossPlatformLanding 一致：
	// 施加 AttributeEffectOnActivated（CurSpeed 爆发移速，持续 0.5s）并显示 buff
	PXCharacter->AbilityComponent->ApplyAttributeEffects(TAG("Ability.StepWindWave"));
	PXCharacter->BuffComponent->AddBuffByTag(TAG("Ability.StepWindWave"));

	K2_EndAbility();
}

// ================= 闪避突袭 =================

UGA_EvadeStrike::UGA_EvadeStrike()
{
	SetAssetTags(FGameplayTagContainer(TAG("Ability.EvadeStrike")));
	ExtraTriggerTimings = { EAbilityTiming::AttackFinish };
}

void UGA_EvadeStrike::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                      const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
                                      const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	ABasePXCharacter* PXCharacter = Cast<ABasePXCharacter>(GetPawn());
	if (!PXCharacter || !PXCharacter->AbilityComponent || !PXCharacter->BuffComponent)
	{
		K2_EndAbility();
		return;
	}

	if (PXCharacter->AbilityComponent->GetLastActivatedTiming() == EAbilityTiming::SkillEnd)
	{
		// BuffExist 在此检查点恒为 true（Super 每次激活都施加并注册 Tag，且 AttackFinish 每次攻击
		// 结束都会触发本 GA），无法作为门控。改为刷新语义：先移除残留增益（可能未被消耗）再重新施加，
		// 既保证每次 SkillEnd 都获得完整增益，又避免 AddBuffEffect 同 Tag 叠层。
		PXCharacter->BuffComponent->RemoveBuff(TAG("Ability.EvadeStrike"));

		// 重新施加 AttributeEffectOnActivated（CurDamagePlusAfterDash +10，被上面的 RemoveBuff 一并清掉），
		// 再读取并转为攻击增益
		PXCharacter->AbilityComponent->ApplyAttributeEffects(TAG("Ability.EvadeStrike"));

		const float DamagePlusValue = PXCharacter->CachedASC
			? PXCharacter->CachedASC->GetAttributeValue(EPXAttribute::CurDamagePlusAfterDash)
			: 0.f;

		PXCharacter->BuffComponent->AddAttributeEffect(TAG("Ability.EvadeStrike"),
			FAttributeEffect(EPXAttribute::CurAttackValue, 0.0f, DamagePlusValue));
		PXCharacter->BuffComponent->AddBuffByTag(TAG("Ability.EvadeStrike"));
	}
	else
	{
		// 与原 OnAttackFinish 一致：消耗增益
		PXCharacter->BuffComponent->RemoveBuff(TAG("Ability.EvadeStrike"));
	}

	K2_EndAbility();
}

// ================= 醉拳 =================

UGA_SwingFist::UGA_SwingFist()
{
	SetAssetTags(FGameplayTagContainer(TAG("Ability.SwingFist")));
	ExtraTriggerTimings = { EAbilityTiming::AttackSkillEnd };
	// 摇摆相位需跨激活保留：InstancedPerActor 实例授予时创建，EndAbility 不销毁
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
}

void UGA_SwingFist::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                    const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
                                    const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	MakeSwingFistPower();

	K2_EndAbility();
}

void UGA_SwingFist::MakeSwingFistPower()
{
	ABasePXCharacter* PXCharacter = Cast<ABasePXCharacter>(GetPawn());
	if (!PXCharacter || !PXCharacter->AbilityComponent || !PXCharacter->BuffComponent) return;

	FEffectGameplayTags& AbilityExtendData = PXCharacter->AbilityComponent->AbilityExtendData;

	// 与原 Skill_SwingFist::MakeSwingFistPower 一致：相位决定本次施加减伤还是增伤
	FGameplayTag CalTag = SwingFistPower
		? TAG("Ability.SwingFist.Set.AttackDamageMinusPercent")
		: TAG("Ability.SwingFist.Set.AttackDamagePlusPercent");
	if (!AbilityExtendData.Contains(CalTag)) return;

	PXCharacter->BuffComponent->RemoveBuff(TAG("Ability.SwingFist"));

	FText BuffNameFormat = LOCTEXT("Buff_SwingFist", "醉拳{0}");

	FAttributeEffect Effect = FAttributeEffect(EPXAttribute::CurAttackValue, AbilityExtendData[CalTag]);
	PXCharacter->BuffComponent->AddAttributeEffect(TAG("Ability.SwingFist"), Effect);

	if (SwingFistPower)
	{
		PXCharacter->BuffComponent->AddBuffOnWidget(TAG("Ability.SwingFist"),
			FText::Format(BuffNameFormat, FText::FromString(TEXT("↓"))).ToString(),
			FLinearColor(0.093059, 0.027321, 0.0, 1), false);
	}
	else
	{
		PXCharacter->BuffComponent->AddBuffOnWidget(TAG("Ability.SwingFist"),
			FText::Format(BuffNameFormat, FText::FromString(TEXT("↑"))).ToString(),
			FLinearColor(1.0, 0.296138, 0.0, 1), false);
	}

	SwingFistPower = !SwingFistPower;
}

// ================= 赏金猎人 =================

UGA_GoldHunter::UGA_GoldHunter()
{
	SetAssetTags(FGameplayTagContainer(TAG("Ability.GoldHunter")));
}

void UGA_GoldHunter::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                     const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
                                     const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	ABasePXCharacter* PXCharacter = Cast<ABasePXCharacter>(GetPawn());
	if (!PXCharacter || !PXCharacter->AbilityComponent)
	{
		K2_EndAbility();
		return;
	}

	// 与原 Skill_GoldHunter::OnPickGold（经 Super::OnPickGold）一致：
	// 施加 AttributeEffectOnActivated（CurSpeed/EP 短时增益，持续 2s）
	PXCharacter->AbilityComponent->ApplyAttributeEffects(TAG("Ability.GoldHunter"));

	K2_EndAbility();
}

// ================= 奇迹行者 =================

UGA_MiracleWalker::UGA_MiracleWalker()
{
	SetAssetTags(FGameplayTagContainer(TAG("Ability.MiracleWalker")));
	// 重触发定时器的生命周期长于单次激活：InstancedPerActor 实例持久
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
}

void UGA_MiracleWalker::OnGiveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	Super::OnGiveAbility(ActorInfo, Spec);

	// 对应原 BeginPlay：天赋授予即开始"未攻击计时"
	if (ActorInfo && ActorInfo->AvatarActor.IsValid())
	{
		if (ABasePXCharacter* PXCharacter = Cast<ABasePXCharacter>(ActorInfo->AvatarActor.Get()))
		{
			PrepareEffect(PXCharacter);
		}
	}
}

void UGA_MiracleWalker::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                        const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
                                        const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	if (ABasePXCharacter* PXCharacter = Cast<ABasePXCharacter>(GetPawn()))
	{
		// 与原 OnAttackEffect 一致：攻击即移除待命增益并重置计时
		PrepareEffect(PXCharacter);
	}

	K2_EndAbility();
}

void UGA_MiracleWalker::PrepareEffect(ABasePXCharacter* PXCharacter)
{
	if (!PXCharacter || !PXCharacter->AbilityComponent || !PXCharacter->BuffComponent) return;

	PXCharacter->BuffComponent->RemoveBuff(TAG("Ability.MiracleWalker"));

	FGameplayTag DamagePlusTag = TAG("Ability.MiracleWalker.Set.DamagePlus");
	FGameplayTag IntervalTag = TAG("Ability.MiracleWalker.CD");
	FEffectGameplayTags& ExtendData = PXCharacter->AbilityComponent->AbilityExtendData;
	if (!ExtendData.Contains(DamagePlusTag) || !ExtendData.Contains(IntervalTag)) return;

	const FName TimerName = FName(*(PXCharacter->GetName() + "_MakeMiracleWalker"));
	TWeakObjectPtr<ABasePXCharacter> WeakPX(PXCharacter);

	UTimerManagerFuncLib::SetRetriggerableDelay(PXCharacter->GetWorld(), TimerName,
		[WeakPX, DamagePlusTag]()
		{
			ABasePXCharacter* PXCharacter = WeakPX.Get();
			if (!PXCharacter || !PXCharacter->AbilityComponent || !PXCharacter->BuffComponent) return;

			FEffectGameplayTags& ExtendData = PXCharacter->AbilityComponent->AbilityExtendData;
			if (ExtendData.Contains(DamagePlusTag))
			{
				PXCharacter->BuffComponent->AddAttributeEffect(TAG("Ability.MiracleWalker"),
					FAttributeEffect(EPXAttribute::CurAttackValue, 0.0f, ExtendData[DamagePlusTag]));
				PXCharacter->BuffComponent->AddBuffByTag(TAG("Ability.MiracleWalker"));
			}
		}, ExtendData[IntervalTag]);
}

// ================= 不灭 =================

UGA_Immortal::UGA_Immortal()
{
	SetAssetTags(FGameplayTagContainer(TAG("Ability.Immortal")));
	// bReady 与准备定时器跨激活保留
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
}

void UGA_Immortal::OnGiveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	Super::OnGiveAbility(ActorInfo, Spec);

	// 对应原 BeginPlay：授予即进入准备期
	if (ActorInfo && ActorInfo->AvatarActor.IsValid())
	{
		if (ABasePXCharacter* PXCharacter = Cast<ABasePXCharacter>(ActorInfo->AvatarActor.Get()))
		{
			BeginPrepare(PXCharacter);
		}
	}
}

void UGA_Immortal::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                   const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
                                   const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	if (ABasePXCharacter* PXCharacter = Cast<ABasePXCharacter>(GetPawn()))
	{
		// 与原 OnAttackEffect → MakeEffect 一致：就绪则消耗并重新进入准备期
		MakeEffect(PXCharacter);
	}

	K2_EndAbility();
}

void UGA_Immortal::BeginPrepare(ABasePXCharacter* PXCharacter)
{
	bReady = false;
	if (!PXCharacter || !PXCharacter->AbilityComponent || !PXCharacter->BuffComponent || !PXCharacter->StateComponent) return;

	PXCharacter->BuffComponent->RemoveBuffOnWidget(TAG("Ability.Immortal"), true);

	float CooldownSeconds = 0.f;
	if (!PXCharacter->AbilityComponent->FindExtendData(TAG("Ability.Immortal.CD"), CooldownSeconds) || CooldownSeconds <= 0.f) return;

	FGameplayTag DamageTag = TAG("Ability.Immortal.Set.AttackDamagePlusOnMaxHPPercent");
	TWeakObjectPtr<UGA_Immortal> WeakSelf(this);
	TWeakObjectPtr<ABasePXCharacter> WeakPX(PXCharacter);

	UTimerManagerFuncLib::SetDelay(PXCharacter->GetWorld(),
		[WeakSelf, WeakPX, DamageTag]()
		{
			UGA_Immortal* Self = WeakSelf.Get();
			ABasePXCharacter* PXCharacter = WeakPX.Get();
			if (!Self || !PXCharacter || !PXCharacter->AbilityComponent || !PXCharacter->BuffComponent || !PXCharacter->StateComponent) return;

			float DamagePercent = 0.f;
			if (!PXCharacter->AbilityComponent->FindExtendData(DamageTag, DamagePercent)) return;

			// 与原 Skill_Immortal::BeginPrepare 定时器回调一致：按当前最大生命附加攻击增益并进入就绪
			PXCharacter->BuffComponent->AddAttributeEffect(TAG("Ability.Immortal"),
				FAttributeEffect(EPXAttribute::CurAttackValue, 0.0f,
					FMath::RoundToInt(PXCharacter->StateComponent->GetMaxHP() * DamagePercent)));
			PXCharacter->BuffComponent->AddBuffByTag(TAG("Ability.Immortal"));

			Self->bReady = true;
		}, CooldownSeconds);
}

void UGA_Immortal::MakeEffect(ABasePXCharacter* PXCharacter)
{
	if (!PXCharacter || !PXCharacter->AbilityComponent || !PXCharacter->BuffComponent || !PXCharacter->StateComponent) return;

	float HPEffect = 0.f;
	if (!PXCharacter->AbilityComponent->FindExtendData(TAG("Ability.Immortal.Set.MaxHPPlusAfterAttack"), HPEffect)) return;

	// 与原 Skill_Immortal::MakeEffect 一致：仅就绪时消耗
	if (!bReady) return;

	UPXMainSaveGame* MainSaveGame = UPXSaveGameSubSystemFuncLib::GetMainData(PXCharacter->GetWorld());
	if (!MainSaveGame) return;

	MainSaveGame->CharacterInheritAttribute.BasicMaxHP += HPEffect;

	PXCharacter->BuffComponent->RemoveBuff(TAG("Ability.Immortal"), true);
	PXCharacter->BuffComponent->AddAttributeEffect(TAG("Ability.Immortal"), EPXAttribute::BasicMaxHP, 0.0f, 0, HPEffect);
	PXCharacter->StateComponent->IncreaseHP(HPEffect, PXCharacter);

	BeginPrepare(PXCharacter);
}

// ================= 金币为剑 / 金币为风（携带量阶梯，共用刷新） =================

namespace
{
	// 每档金币数与加成封顶：档宽 10 写在 Tag 名（Per10Gold）里；封顶 30% 即天赋描述「上限 +30%」。
	// 每档百分比 = CSV ExtendData（测试期想回 10%/档只改 CSV 数值，封顶不变仍为 30%=3 档）。
	constexpr int GoldCarryPerStep = 10;
	constexpr float GoldCarryMaxPercent = 0.30f;
}

void GoldCarryStair::RefreshStairBuff(ABasePXCharacter* Character, const FGameplayTag& TalentTag,
	EPXAttribute Attribute, const FGameplayTag& Per10GoldPercentTag)
{
	if (!Character || !Character->AbilityComponent || !Character->BuffComponent) return;

	UBuffComponent* BuffComponent = Character->BuffComponent;

	float Per10GoldPercent = 0.f;
	if (!Character->AbilityComponent->FindExtendData(Per10GoldPercentTag, Per10GoldPercent))
	{
		// 数值放 CSV：ExtendData 未配（天赋未选中→InitTalents 不汇入）= 无加成，清残留 Buff
		BuffComponent->RemoveBuff(TalentTag);
		return;
	}

	// 目标加成 = floor(携带金币 / 10) 档 × 每档百分比，封顶 30%
	const int Steps = UGoldEconomyFuncLib::GetCarriedGold(Character) / GoldCarryPerStep;
	const float TargetPercent = FMath::Min(Steps * Per10GoldPercent, GoldCarryMaxPercent);

	// 百分比未变化直接返回，防止每次拾币 RemoveBuff→Add 导致 Buff 图标闪烁
	if (FMath::IsNearlyEqual(BuffComponent->GetAttributeEffectByTag(TalentTag, Attribute).EffectedPercent,
		TargetPercent, KINDA_SMALL_NUMBER))
	{
		return;
	}

	// 全量重挂：RemoveBuff 同步清图标 + 属性注册表，再按新百分比施加（Value=0 纯百分比加成，
	// Percent 语义走 UpdateAttribute 重算 Cur = Basic×(1+Pct)+Val）
	BuffComponent->RemoveBuff(TalentTag);
	if (TargetPercent > 0.f)
	{
		BuffComponent->AddAttributeEffect(TalentTag, Attribute, false, TargetPercent, 0.f);
		BuffComponent->AddBuffByTag(TalentTag); // BuffOnWidget 表无该 Tag 行时静默无图标，不报错
	}
}

UGA_GoldSword::UGA_GoldSword()
{
	SetAssetTags(FGameplayTagContainer(TAG("Ability.GoldSword")));
}

void UGA_GoldSword::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                    const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
                                    const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	// 拾取金币 → 携带量可能升档，按新阶梯重挂攻击加成
	if (ABasePXCharacter* PXCharacter = Cast<ABasePXCharacter>(GetPawn()))
	{
		OnCarriedGoldChanged(PXCharacter);
	}

	K2_EndAbility();
}

void UGA_GoldSword::OnCharacterReadyToStart(ABasePXCharacter* Character)
{
	// 开局带入兜底与扣款/撒币即时重算共用同一重算入口
	OnCarriedGoldChanged(Character);
}

void UGA_GoldSword::OnCarriedGoldChanged(ABasePXCharacter* Character)
{
	GoldCarryStair::RefreshStairBuff(Character, TAG("Ability.GoldSword"),
		EPXAttribute::CurAttackValue, TAG("Ability.GoldShield.Set.AttackPlusPercentPer10Gold"));
}

UGA_GoldWind::UGA_GoldWind()
{
	SetAssetTags(FGameplayTagContainer(TAG("Ability.GoldWind")));
}

void UGA_GoldWind::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                   const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
                                   const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	// 拾取金币 → 携带量可能升档，按新阶梯重挂移速加成
	if (ABasePXCharacter* PXCharacter = Cast<ABasePXCharacter>(GetPawn()))
	{
		OnCarriedGoldChanged(PXCharacter);
	}

	K2_EndAbility();
}

void UGA_GoldWind::OnCharacterReadyToStart(ABasePXCharacter* Character)
{
	// 开局带入兜底与扣款/撒币即时重算共用同一重算入口
	OnCarriedGoldChanged(Character);
}

void UGA_GoldWind::OnCarriedGoldChanged(ABasePXCharacter* Character)
{
	GoldCarryStair::RefreshStairBuff(Character, TAG("Ability.GoldWind"),
		EPXAttribute::CurSpeed, TAG("Ability.GoldWind.Set.SpeedPlusPercentPer10Gold"));
}

#undef LOCTEXT_NAMESPACE
