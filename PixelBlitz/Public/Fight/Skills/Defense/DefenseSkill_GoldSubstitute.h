// 金币替身（Ability.GoldSubstitute）：盾类防御技能，致命伤时消耗金币抵缺口保 1 HP，每条命一次。
// 归属 UAbilityComponent::OnBeAttacked_Implementation 的 DefenseSkills 盾链（用户定稿），
// 取代旧 BasePXCharacter::OnHPChanged 拦截方案。

#pragma once

#include "CoreMinimal.h"
#include "Fight/Skills/BaseDefenseSkill.h"
#include "DefenseSkill_GoldSubstitute.generated.h"

UCLASS()
class PIXELBLITZ_API ADefenseSkill_GoldSubstitute : public ABaseDefenseSkill
{
	GENERATED_BODY()

public:
	/**
	 * 盾链入口。AbilityComponent::OnBeAttacked_Implementation 按 Priority 降序遍历 DefenseSkills，
	 * 本技能的 DataAsset.Priority 须配为全盾最低（前面的盾可能已把伤害降到不再致命，替身只兜底）。
	 *
	 * 有意不调用 Super::OnBeAttacked：基类实现有 ActivateTiming == EAbilityTiming::BeAttacked 闸门，
	 * 而替身触发点在盾链本身（Talent.csv Timing 列填 BeDamaged 仅作配表语义标注），
	 * 且 EAbilityTiming::BeDamaged 全工程无派发点，走基类闸门会被静默跳过。
	 *
	 * 返回值沿用基类语义：本次是否实际生效（消耗了金币）。
	 */
	virtual bool OnBeAttacked(AActor* Maker, int InDamage, int& OutDamage, bool& Stop) override;
};
