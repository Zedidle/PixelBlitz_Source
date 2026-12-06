// 金钱盾（Ability.GoldShield）实现。代扣比例走 ExtendData（Ability.GoldShield.Set.DamageDeductPercent，未配置回落 10%），
// RoundToInt 取整保底 1 金；金币与伤害 1:1，被代扣的部分从伤害中扣除（OutDamage = InDamage - ShieldCost）；
// 「若金币足够」= TrySpendGold 事务性整笔回滚，不足则本击不代扣、伤害照常生效。
// 散落总额=代扣额（守恒：散落=代扣=拾回）；拾取走 B_PickUpItem_Gold/APickupGoldCoin 的 JustPickedGolds 链路原样复用。

#include "Fight/Skills/Defense/DefenseSkill_GoldShield.h"

#include "Character/BasePXCharacter.h"
#include "Character/Components/AbilityComponent.h"
#include "Fight/Components/StateComponent.h"
#include "PXGameplayTags.h"
#include "Utilitys/CommonFuncLib.h"
#include "Utilitys/GoldEconomyFuncLib.h"

bool ADefenseSkill_GoldShield::OnBeAttacked(AActor* Maker, int InDamage, int& OutDamage)
{
	// 默认原样放行（金币不足/致命伤/无天赋等不代扣路径，OutDamage 恒 = InDamage）
	OutDamage = InDamage;

	// CD 中放行（与基类盾一致）：ExtendData 配置了 Ability.GoldShield.CD 后触发即进 CD，
	// 期间不再代扣、不播特效，伤害原样传递给下一盾
	if (!bEffective) return false;

	// 技能由 AbilityComponent::SpawnOwnedSkill 以角色为 Owner 生成并 Attach，GetOwner 即角色
	ABasePXCharacter* Character = Cast<ABasePXCharacter>(GetOwner());
	if (!Character) return false;

	UStateComponent* State = Character->StateComponent;
	if (!State) return false;

	// 天赋判定与旧 OnHPChanged 方案一致：ChosenTalents 含天赋 Tag（游戏内天赋界面选中即生效）
	if (!UGoldEconomyFuncLib::HasGoldShieldTalent(Character)) return false;

	// 致命伤不代扣（冻结设计「金钱盾只管非致命伤」）：交由更低优先级的金币替身兜底，链内天然互斥。
	// 当前 HP 尚未被本次伤害触碰（盾链在 DecreaseHP 写属性之前）。
	if (InDamage >= State->GetHP()) return false;

	// 伤害基准 = 盾链入伤（已被更高优先级盾削减后的值）；链后 Maker 的 DamagePlus 加伤部分不参与代扣。
	// 代扣比例走 ExtendData（Ability.GoldShield.Set.DamageDeductPercent，天赋表 ExtendData 列配置），
	// 未配置时回落默认 10%。
	float DeductPercent = 0.1f;
	if (UAbilityComponent* AbilityComponent = Character->GetComponentByClass<UAbilityComponent>())
	{
		float ConfiguredPercent = 0.f;
		if (AbilityComponent->FindExtendData(TAG("Ability.GoldShield.Set.DamageDeductPercent"), ConfiguredPercent))
		{
			DeductPercent = ConfiguredPercent;
		}
	}
	const int ShieldCost = FMath::Max(1, FMath::RoundToInt32(InDamage * DeductPercent));
	if (!UGoldEconomyFuncLib::TrySpendGold(Character, ShieldCost)) return false;

	// 代扣成功：金币与伤害 1:1，被代扣的部分从伤害中扣除（OutDamage 即代扣后的落地伤害；
	// GetDamageRemPercent 恒 1.0，框架不再二次折算）
	OutDamage = InDamage - ShieldCost;

	// 代扣的金币弹出散落地上可重新拾取；拾取入账 JustPickedGolds 链路原样复用
	UGoldEconomyFuncLib::ScatterGoldPickups(Character, ShieldCost, Character->GetActorLocation());

	// 刷新 HUD 随身钱包显示（TrySpendGold 只改 MainData；剑/风跌档刷新已由 TrySpendGold 尾部完成）
	Character->RefreshWalletHUD();

	UCommonFuncLib::SpawnFloatingText(
		FText::FromString(FString::Printf(TEXT("-%d"), ShieldCost)),
		Character->GetActorLocation(), FLinearColor(1.0f, 0.8f, 0.0f, 1.0f));

	// DataAsset 配了 NS_OnEffect/SC_OnEffect 则播盾触发特效音效（与金币替身同口径）
	OnDefenseEffect(nullptr);

	// 触发后消费：熄灭 BuffOnWidget 图标 + 常驻 Niagara，读 Ability.GoldShield.CD 起计时器；
	// 未配置 .CD / CD=0 时下一帧复亮（统一走基类 ConsumeEffective，本类不调 Super::OnBeAttacked
	// 避开 ActivateTiming 闸门，故必须在此手动消费）
	ConsumeEffective();

	return true;
}
