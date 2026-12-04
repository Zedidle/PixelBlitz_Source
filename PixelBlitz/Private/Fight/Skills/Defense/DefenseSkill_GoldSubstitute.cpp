// 金币替身（Ability.GoldSubstitute）实现。设计公式：缺口 = 伤害 - (当前HP - 1)，1金币=1点缺口。
// 足够 → 消耗恰好数目保 1 HP；不足 → 照样死、机会作废、金币不动（TrySpendGold 事务性）。
// 每条命一次（bGoldSubstituteUsedThisLife，Revive_Implementation 开头重置）；跌落死亡不抵扣（DieByFalling）。

#include "Fight/Skills/Defense/DefenseSkill_GoldSubstitute.h"

#include "Character/BasePXCharacter.h"
#include "Character/Components/BuffComponent.h"
#include "Fight/Components/StateComponent.h"
#include "Settings/Config/PXCustomSettings.h"
#include "Settings/Config/PXForceFeedbackEffectDataAsset.h"
#include "Utilitys/CommonFuncLib.h"
#include "Utilitys/GoldEconomyFuncLib.h"
#include "Utilitys/PXGameplayStatics.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TimerManager.h"

bool ADefenseSkill_GoldSubstitute::OnBeAttacked(AActor* Maker, int InDamage, int& OutDamage, bool& Stop)
{
	// 默认原样放行；仅抵扣成功时改写 OutDamage 并截断盾链
	OutDamage = InDamage;

	// 技能由 AbilityComponent::SpawnOwnedSkill 以角色为 Owner 生成并 Attach，GetOwner 即角色
	ABasePXCharacter* Character = Cast<ABasePXCharacter>(GetOwner());
	if (!Character) return false;

	UStateComponent* State = Character->StateComponent;
	if (!State) return false;

	// 跌落死亡不抵扣（与复活排除共用 DieByFalling 标志）；本命已用过则机会作废
	if (State->DieByFalling || Character->bGoldSubstituteUsedThisLife) return false;

	// 天赋判定与旧 OnHPChanged 方案一致：ChosenTalents 含天赋 Tag（游戏内天赋界面选中即生效）
	if (!UGoldEconomyFuncLib::HasGoldSubstituteTalent(Character)) return false;

	// 致命判定：链内 InDamage 已被更高优先级的盾削减过（替身优先级最低，只兜最后的底）。
	// 当前 HP 尚未被本次伤害触碰（盾链在 DecreaseHP 写属性之前），InDamage >= 当前HP 即致命。
	const int CurrentHP = State->GetHP();
	if (InDamage < CurrentHP) return false;

	const int Shortfall = FMath::Max(1, InDamage - (CurrentHP - 1));
	if (!UGoldEconomyFuncLib::TrySpendGold(Character, Shortfall)) return false;

	// 抵扣成功：缺口由本技能吃掉，伤害落地后 HP 恰好剩 1（链后 CalAcceptDamage/OnDefendingHit 只会再减不会加，
	// HP >= 1 → DecreaseHP 的 PendingLethalDamage 自动记 0，无需手工清理）。
	OutDamage = InDamage - Shortfall;
	Stop = true;
	Character->bGoldSubstituteUsedThisLife = true;

	// 向上弹射（保 1 HP 的喘息窗口）：延后一帧施加，躲开 KnockBack 的 StopMovementImmediately。
	// 必须用 SetTimerForNextTick：SetTimer(.., 0.0f, ..) 会被 FTimerManager 直接丢弃
	// （InternalSetTimer 只注册 InRate > 0 的 timer，0 秒 Invalidate），回调永不执行。
	GetWorldTimerManager().SetTimerForNextTick(this, &ADefenseSkill_GoldSubstitute::ApplyLaunchImpulse);

	// 【临时诊断】替身触发参数（配合 StateComponent 的 [GoldSubDiag] 定位「扣款成功但仍死亡」）；定位后删除。
	UE_LOG(LogTemp, Log, TEXT("[GoldSubDiag] 替身触发: InDamage=%d 当前HP=%d 缺口=%d OutDamage=%d"),
		InDamage, CurrentHP, Shortfall, OutDamage);

	// 消耗掉本命的替身 Buff 图标；复活时（Revive_Implementation）本局仍选中则恢复
	if (Character->BuffComponent)
	{
		Character->BuffComponent->RemoveBuff(FName("Ability.GoldSubstitute"));
	}

	// 刷新 HUD 随身钱包显示（TrySpendGold 只改 MainData，不触发捡金币的刷新链路；与金币拾取流程表现一致。
	// PlayerStatusWidget 是 private，走角色公开入口 RefreshWalletHUD，不直调 Widget、也不派发 PickGold Timing）
	Character->RefreshWalletHUD();

	UCommonFuncLib::SpawnFloatingText(
		FText::FromString(FString::Printf(TEXT("-%d"), Shortfall)),
		Character->GetActorLocation(), FLinearColor(1.0f, 0.8f, 0.0f, 1.0f));

	// HugeDamage 力反馈：天赋只发给玩家，IsLocalController 足以限定本地玩家
	if (Character->GetController() && Character->GetController()->IsLocalController())
	{
		const UPXCustomSettings* CustomSettings = GetDefault<UPXCustomSettings>();
		if (CustomSettings)
		{
			UPXForceFeedbackEffectDataAsset* ForceFeedbackEffectDataAsset = CustomSettings->ForceFeedbackEffectDataAsset.LoadSynchronous();
			if (ForceFeedbackEffectDataAsset)
			{
				UPXGameplayStatics::SpawnForceFeedbackAttached(Character, ForceFeedbackEffectDataAsset->HugeDamage.LoadSynchronous(), Character->GetRootComponent());
			}
		}
	}
	
	OnDefenseEffect(nullptr);

	return true;
}

void ADefenseSkill_GoldSubstitute::ApplyLaunchImpulse()
{
	ABasePXCharacter* Character = Cast<ABasePXCharacter>(GetOwner());
	UCharacterMovementComponent* MovementComponent = Character ? Character->GetCharacterMovement() : nullptr;
	if (!MovementComponent) return;

	// velocity-change 冲量只加 Z：水平保留击退结果，垂直补一记向上弹射
	MovementComponent->AddImpulse(FVector(0.f, 0.f, SubstituteLaunchZSpeed), true);
}
