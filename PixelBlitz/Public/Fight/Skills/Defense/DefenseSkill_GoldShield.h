// 金钱盾（Ability.GoldShield）：盾类防御技能，非致命伤害时按 ExtendData 配置比例由金币代扣
// （Ability.GoldShield.Set.DamageDeductPercent，未配置回落 10%），金币与伤害 1:1，
// 被代扣的部分从伤害中扣除（OutDamage = InDamage - ShieldCost），
// 被代扣的金币弹出散落地上可重新拾取（拾回=零净损，捡不回=真损，形成受伤时的拾取压力）。
// 归属 UAbilityComponent::OnBeAttacked_Implementation 的 DefenseSkills 盾链（用户定稿，与金币替身同流程），
// 取代旧 BasePXCharacter::OnHPChanged 拦截方案。

#pragma once

#include "CoreMinimal.h"
#include "Fight/Skills/BaseDefenseSkill.h"
#include "DefenseSkill_GoldShield.generated.h"

UCLASS()
class PIXELBLITZ_API ADefenseSkill_GoldShield : public ABaseDefenseSkill
{
	GENERATED_BODY()

public:
	/**
	 * 盾链入口。DataAsset.Priority 建议配得比金币替身高（先代扣再让替身兜底）；
	 * 但即使顺序颠倒逻辑也自洽——本技能与替身靠「致命伤判定」天然互斥，不依赖链序。
	 *
	 * 有意不调用 Super::OnBeAttacked：基类 ABaseSkill::OnBeAttacked 有 ActivateTiming==BeAttacked 闸门，
	 * 表填 BeDamaged 会被静默跳过（与金币替身同理，EAbilityTiming::BeDamaged 全工程无派发点）。
	 * 因此基类 OnBeAttacked 内的表现（OnDefenseEffect 播 NS_OnEffect/SC_OnEffect）与 CD 流程
	 * （ConsumeEffective：熄灭图标/常驻 Niagara + 读 Ability.GoldShield.CD 起计时器）无法自动执行，
	 * 在实现里代扣成功后手动补调；CD 闸门（!bEffective 放行）同样在本函数开头自管。
	 *
	 * 返回值沿用基类语义：本次是否实际生效（代扣了金币）。
	 */
	virtual bool OnBeAttacked(AActor* Maker, int InDamage, int& OutDamage) override;

	// OutDamage 已是代扣后的精确落地伤害（InDamage - ShieldCost），比例折算必须豁免，恒 1.0
	virtual float GetDamageRemPercent() const override { return 1.0f; }
};
