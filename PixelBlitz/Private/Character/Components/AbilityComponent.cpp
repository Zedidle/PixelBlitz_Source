#include "Character/Components/AbilityComponent.h"
#include "AbilitySystemComponent.h"
#include "Character/BasePXCharacter.h"
#include "Character/PXCharacterDataAsset.h"
#include "Character/Components/BuffComponent.h"
#include "Core/PXSaveGameSubsystem.h"
#include "Core/PXSaveGameSubSystemFuncLib.h"
#include "Enemy/BaseEnemy.h"
#include "Fight/Components/StateComponent.h"
#include "Fight/Skills/BaseDefenseSkill.h"
#include "Fight/Skills/BaseSkill.h"
#include "GAS/PXGameplayAbility.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "PixelBlitz/PixelBlitz.h"
#include "Settings/Config/PXCustomSettings.h"
#include "Subsystems/ComboSubsystem.h"
#include "Subsystems/DataTableSubsystem.h"
#include "Subsystems/TimerManagerFuncLib.h"
#include "PXCustomStruct.h"
#include "PXGameplayTags.h"


#define LOCTEXT_NAMESPACE "PX"




// Sets default values for this component's properties
UAbilityComponent::UAbilityComponent()
{
	// Set this component to be initialized when the game starts, and to be ticked every frame.  You can turn these features
	// off to improve performance if you don't need them.
	PrimaryComponentTick.bCanEverTick = true;

	// ...
}



FGameplayTagContainer UAbilityComponent::CreateGameplayTagContainer(FName TagName, bool WithChildren)
{
	if (WithChildren)
	{
		FGameplayTagContainer AbilityTagsChildren = UGameplayTagsManager::Get().
			RequestGameplayTagChildren(TAG(TagName));

		AbilityTagsChildren.AddTag(TAG(TagName));
		return AbilityTagsChildren;
	}

	return FGameplayTagContainer(TAG(TagName));
}

// Called when the game starts
void UAbilityComponent::BeginPlay()
{
	Super::BeginPlay();

	AActor* Owner = GetOwner();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(Owner);

	PXCharacter = Cast<ABasePXCharacter>(Owner);
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(PXCharacter);
	
	UGameInstance* GameInstance = PXCharacter->GetGameInstance();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(GameInstance)

	UPXSaveGameSubsystem* SaveGameSubsystem = GameInstance->GetSubsystem<UPXSaveGameSubsystem>();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(SaveGameSubsystem)

	UPXMainSaveGame* MainSave = SaveGameSubsystem->GetMainData();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(MainSave)

	MainSave->TakeEffectAbilities.Append(AbilitiesDefaultOwn);
	
	CachedASC = Cast<UPXASComponent>(PXCharacter->GetAbilitySystemComponent());
	
	// 对 OnPlayerAttack 的绑定，在玩家发起攻击时的事件
	PXCharacter->OnPlayerAttackStart.AddDynamic(this, &ThisClass::OnAttackStart);
}

void UAbilityComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Super::EndPlay(EndPlayReason);
	
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(PXCharacter);

	// 热身定时器已由 ASkill_Warmup::EndPlay 按实例键自行取消，此处不再跨对象按约定名取消（键不可靠）
	
	PXCharacter->OnPlayerAttackStart.RemoveDynamic(this, &ThisClass::OnAttackStart);
}


// Called every frame
void UAbilityComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// ...
}

void UAbilityComponent::RefreshAbilitiesCanChoice()
{
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(PXCharacter)
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(PXCharacter->DataAsset)

	UDataTableSubsystem* DataTableSubsystem = UDataTableSubsystem::GetInstance(this);
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(DataTableSubsystem);
	
	AbilitiesCanChoice.Empty();

	for (auto& Table: PXCharacter->DataAsset->AbilityDataTables)
	{
		UDataTable* AbilityTable = Table.LoadSynchronous();
		if (!AbilityTable) continue;

		TArray<FAbility> Abilities = DataTableSubsystem->GetRowMap<FAbility>(AbilityTable);

		for (auto& Ability: Abilities)
		{
			if (CanLearnAbility(Ability))
			{
				AbilitiesCanChoice.Add(Ability.AbilityTag, Ability);
			}
		}
	}
}




void UAbilityComponent::InitTalents()
{
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(CachedASC)
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(PXCharacter)
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(PXCharacter->BuffComponent)
	UPXBasicBuildSaveGame* BasicBuildSaveGame = UPXSaveGameSubSystemFuncLib::GetBasicBuildData(GetWorld());
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(BasicBuildSaveGame)

	UDataTableSubsystem* DataTableSubsystem = UDataTableSubsystem::GetInstance(this);
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(DataTableSubsystem);
	
	for (const FGameplayTag& TalentTag: BasicBuildSaveGame->ChosenTalents)
	{
		// 获取对应的Talent结构
		const FTalent& TalentData = DataTableSubsystem->GetTalentDataByTag(TalentTag);
		if (!TalentData.TalentTag.IsValid()) continue;

		AbilityExtendData.SetData(TalentData.TalentTag, 1.0f);
		
		for (auto& D: TalentData.ExtendData)
		{
			AbilityExtendData.AddData(D.Key, D.Value);
		}

		// 连击之魂：不需要 GA，直接把「阶段内每层连击额外增幅」写入连击系统
		if (const float ComboSoulExtra = TalentData.ExtendData.FindRef(TAG("Ability.ComboSoul.Set.DamagePlusPercent")))
		{
			if (UComboSubsystem* ComboSubsystem = UComboSubsystem::GetInstance(this))
			{
				ComboSubsystem->SetWithinStageBonusExtra(ComboSoulExtra);
			}
		}

		// 事先把技能的属性影响记录下来，当触发技能时再激活
		FAttributeEffectArray& AttributeEffects = AbilityAttributeEffects.FindOrAdd(TalentData.TalentTag);
		for (auto& D: TalentData.AttributeEffectOnActivated)
		{
			AttributeEffects.AddEffect(D);
		}
		
		for (auto& AbilityClass: TalentData.AbilityClass)
		{
			if (UClass* LoadedClass = AbilityClass.LoadSynchronous())
			{
				FGameplayAbilitySpec Spec(LoadedClass);
				CachedASC->GiveAbility(Spec);

				// GA 声明的额外触发时机（ExtraTriggerTimings）：把 GA 的 AssetTag 注册进对应 Timing 触发表。
				// Talent.csv 的 Timing 列只负责主触发时机；同一天赋需要响应多个事件时由 GA 自行声明
				// （如踏击：落地加增益 / 攻击结束消耗增益）
				if (const UPXGameplayAbility* GACDO = Cast<UPXGameplayAbility>(LoadedClass->GetDefaultObject()))
				{
					for (const EAbilityTiming ExtraTiming : GACDO->ExtraTriggerTimings)
					{
						FGameplayTagArray& ExtraTagArray = AbilitiesTiming.FindOrAdd(ExtraTiming);
						for (const FGameplayTag& AssetTag : GACDO->GetAssetTags().GetGameplayTagArray())
						{
							ExtraTagArray.Tags.AddUnique(AssetTag);
						}
					}
				}
			}
		}

		if (ABaseSkill* Skill = SpawnOwnedSkill(TalentData.SkillClass))
		{
			Skill->SetActivateTiming(TalentData.Timing);
			Skill->AbilityTag = TalentData.TalentTag;
			SkillsHolding.Add(Skill);
		}
		
		if (TalentData.InitBuffOnWidget)
		{
			if (PXCharacter->BuffComponent)
			{
				PXCharacter->BuffComponent->AddBuffByTag(TalentData.TalentTag);
			}
		}

		
		if (TalentData.Timing != EAbilityTiming::None)
		{
			FGameplayTagArray& TagArray = AbilitiesTiming.FindOrAdd(TalentData.Timing);
			TagArray.Tags.Add(TalentData.TalentTag);
		}
		else
		{
			PXCharacter->BuffComponent->AddAttributeEffects(TalentData.TalentTag, TalentData.AttributeEffectOnActivated);
		}
	}
}

void UAbilityComponent::InitAbilities()
{
	InitTalents();
	
	// 天赋需要在此之前加载完成
	float GoldenBlessRadioPlus;
	if (FindExtendData(TAG("Ability.GoldenBless.Set.RatePlus"), GoldenBlessRadioPlus))
	{
		GoldenRadio += GoldenBlessRadioPlus;
	}

	float LegendBlessRadioPlus;
	if (FindExtendData(TAG("Ability.LegendBless.Set.RatePlus"), LegendBlessRadioPlus))
	{
		GoldenRadio += LegendBlessRadioPlus;
		LegendRadio += LegendBlessRadioPlus;
	}
}

ABaseSkill* UAbilityComponent::SpawnOwnedSkill(TSubclassOf<ABaseSkill> SkillClass, const FTransform& SpawnTransform)
{
	UWorld* World = GetWorld();
	if (!World) return nullptr;
	if (!SkillClass) return nullptr;

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = PXCharacter;
	SpawnParams.Instigator = PXCharacter;
	
	if (ABaseSkill* Skill = World->SpawnActor<ABaseSkill>(SkillClass, SpawnTransform, SpawnParams))
	{
		// Character-owned skills stay attached to the character and participate in
		// AbilityComponent event dispatch through SkillsHolding.
		FAttachmentTransformRules AttachmentRules(EAttachmentRule::KeepRelative, true);
		Skill->AttachToActor(PXCharacter, AttachmentRules);
		
		if (ABaseDefenseSkill* DefenseSkill = Cast<ABaseDefenseSkill>(Skill))
		{
			RegisterDefenseSkill(DefenseSkill);
		}
		
		return Skill;
	}
	return nullptr;
}

void UAbilityComponent::RegisterDefenseSkill(ABaseDefenseSkill* Skill)
{
	DefenseSkills.Add(Skill);
	int Index = DefenseSkills.Num() - 1;
	while (Index > 0)
	{
		if (IsValid(DefenseSkills[Index]) && IsValid(DefenseSkills[Index - 1]))
		{
			if (DefenseSkills[Index]->Priority > DefenseSkills[Index - 1]->Priority)
			{
				DefenseSkills.Swap(Index, Index - 1);
				Index --;
				continue;
			}
		}
		break;
	}
}

void UAbilityComponent::RemoveDefenseSkill(const FGameplayTag& Tag)
{
	DefenseSkills.RemoveAllSwap([&Tag](const ABaseDefenseSkill* Skill)
	{
		return Skill && Skill->AbilityTag == Tag;
	}, EAllowShrinking::No);
}

FAbility UAbilityComponent::GetAbilityToLearn()
{
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN_VAL(PXCharacter, FAbility())

	UDataTableSubsystem* DataTableSubsystem = UDataTableSubsystem::GetInstance(this);
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN_VAL(DataTableSubsystem, FAbility())
	
	UPXSaveGameSubsystem* SaveGameSubsystem = UPXSaveGameSubsystem::GetInstance(this);
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN_VAL(SaveGameSubsystem, FAbility())
	
	UPXMainSaveGame* MainSave = SaveGameSubsystem->GetMainData();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN_VAL(MainSave, FAbility())

	TArray<FGameplayTag> Tags;
	AbilitiesCanChoice.GetKeys(Tags);

	for (auto& TagShowing: AbilitiesShowing)
	{
		Tags.Remove(TagShowing);
	}
	
	if (Tags.Num() <= 0) return FAbility();

	int LoopTimes = 10;
	
	while (--LoopTimes > 0)
	{
		float RandRadio = FMath::RandRange(0.0f, 1.0f);
		EAbilityQuality Quality;
		if (RandRadio < LegendRadio)
		{
			Quality = EAbilityQuality::Level3;
		}
		else if (RandRadio < GoldenRadio)
		{
			Quality = EAbilityQuality::Level2;
		}
		else
		{
			Quality = EAbilityQuality::Level1;
		}

		const FGameplayTag& MaybeTag = Tags[FMath::RandRange(0, Tags.Num() - 1)];

		FAbility AbilityData = AbilitiesCanChoice.FindRef(MaybeTag);

		if (AbilityData.AbilityQuality == Quality)
		{
			return DataTableSubsystem->GetAbilityDataByTag(MaybeTag);
		}
	}

	FGameplayTag RandTag = Tags[FMath::RandRange(0, Tags.Num() - 1)];
	return DataTableSubsystem->GetAbilityDataByTag(RandTag);
}

void UAbilityComponent::LearnAbility(const FGameplayTag& AbilityTag)
{
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(CachedASC)
	UGameInstance* GameInstance = UGameplayStatics::GetGameInstance(this);
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(GameInstance);

	UDataTableSubsystem* DataTableSubsystem = GameInstance->GetSubsystem<UDataTableSubsystem>();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(DataTableSubsystem);

	UPXMainSaveGame* MainSave = GameInstance->GetSubsystem<UPXSaveGameSubsystem>()->GetMainData();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(MainSave);

	AbilitiesShowing.Remove(AbilityTag);
	AbilitiesCanChoice.Remove(AbilityTag);
	MainSave->ChosenAbilities.Add(AbilityTag);
	
	const FAbility& AbilityData = DataTableSubsystem->GetAbilityDataByTag(AbilityTag);
	if (!AbilityData.PreLevelAbility.IsValid())
	{
		MainSave->TakeEffectAbilities.AddUnique(AbilityTag);
	}
	else if (MainSave->TakeEffectAbilities.Contains(AbilityData.PreLevelAbility))
	{
		MainSave->TakeEffectAbilities.Remove(AbilityData.PreLevelAbility);
		MainSave->TakeEffectAbilities.AddUnique(AbilityTag);
	}
}

void UAbilityComponent::LoadAbilities()
{
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(CachedASC);
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(PXCharacter);
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(PXCharacter->BuffComponent);
	
	UGameInstance* GameInstance = PXCharacter->GetGameInstance();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(GameInstance)
	
	UDataTableSubsystem* DataTableSubsystem = GameInstance->GetSubsystem<UDataTableSubsystem>();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(DataTableSubsystem);

	UPXMainSaveGame* MainSave = GameInstance->GetSubsystem<UPXSaveGameSubsystem>()->GetMainData();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(MainSave);
	
	for (auto Tag : MainSave->TakeEffectAbilities)
	{
		FString Parent;
		FString Level;
		Tag.ToString().Split(".Level", &Parent, &Level);

		FGameplayTag AbilityTag = TAG(*Parent);
		if (AbilityExtendData.Contains(AbilityTag)) continue;
		
		const FAbility& AbilityData = DataTableSubsystem->GetAbilityDataByTag(Tag);
		
		AbilityExtendData.SetData(AbilityTag, 1);
		for (auto& AbilityClass: AbilityData.AbilityClass)
		{
			if (UClass* LoadedClass = AbilityClass.LoadSynchronous())
			{
				FGameplayAbilitySpec Spec(LoadedClass);
				CachedASC->GiveAbility(Spec);
			}
		}

		if (ABaseSkill* Skill = SpawnOwnedSkill(AbilityData.SkillClass))
		{
			Skill->SetActivateTiming(AbilityData.Timing);
			Skill->AbilityTag = AbilityTag;
			Skill->SetLevel(FCString::Atoi(*Level));
			SkillsHolding.Add(Skill);
		}
		
		for (auto& D : AbilityData.ExtendData)
		{
			AbilityExtendData.SetData(D.Key, D.Value);
		}
		
		FAttributeEffectArray& AttributeEffects = AbilityAttributeEffects.FindOrAdd(AbilityTag);
		for (auto& D: AbilityData.AttributeEffectsOnActivated)
		{
			AttributeEffects.AddEffect(D);
		}
		
		PXCharacter->BuffComponent->AddBuffByTag(TAG(*Parent));
		
		if (AbilityData.Timing != EAbilityTiming::None)
		{
			FGameplayTagArray& TagArray = AbilitiesTiming.FindOrAdd(AbilityData.Timing);
			TagArray.Tags.Add(TAG(*Parent));
		}
		else
		{
			PXCharacter->BuffComponent->AddAttributeEffects(AbilityTag, AbilityData.AttributeEffectsOnActivated);
		}
	}

	UStateComponent* StateComponent = PXCharacter->GetComponentByClass<UStateComponent>();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(StateComponent)
	UBuffComponent* BuffComponent = PXCharacter->GetComponentByClass<UBuffComponent>();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(BuffComponent)


# pragma region 通用技能加载部分，专属技能在 PXCharacter 子类中的LoadAbility自定义

	const auto& EffectTags = AbilityExtendData.GetAllKeys();
	for (auto& T : EffectTags)
	{
		FString _, AttributeName;
		T.ToString().Split("BasicAttributeSet.", &_, &AttributeName);
	
		if (AttributeName.IsEmpty()) continue;
	
		CachedASC->ModifyAttributeValue(AttributeName, AbilityExtendData[T]);
	}
	
	
#pragma endregion 
	
	
	if (PXCharacter)
	{
		PXCharacter->LoadAbility();
	}
	
	UPXSaveGameSubSystemFuncLib::SaveMainData(this);
}

bool UAbilityComponent::HasChosenAbility(const FGameplayTag& AbilityTag)
{
	if (UPXMainSaveGame* MainSave = UPXSaveGameSubSystemFuncLib::GetMainData(this))
	{
		return MainSave->ChosenAbilities.Contains(AbilityTag);
	}
	
	return false;
}

bool UAbilityComponent::CanLearnAbility(const FAbility& Ability)
{
	if (!Ability.Enable) return false;
	const FGameplayTag& AbilityTag = Ability.AbilityTag;
	if (!AbilityTag.IsValid()) return false;

	CHECK_RAW_POINTER_IS_VALID_OR_RETURN_VAL(PXCharacter, false)

	UGameInstance* GameInstance = PXCharacter->GetGameInstance();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN_VAL(GameInstance, false)

	UPXSaveGameSubsystem* SaveGameSubsystem = GameInstance->GetSubsystem<UPXSaveGameSubsystem>();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN_VAL(SaveGameSubsystem, false)

	UPXMainSaveGame* MainSave = SaveGameSubsystem->GetMainData();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN_VAL(MainSave, false)
	
	if (MainSave->TakeEffectAbilities.Contains(AbilityTag)) return false;

	UPXBasicBuildSaveGame* BasicBuildSave = SaveGameSubsystem->GetBasicBuildData();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN_VAL(BasicBuildSave, false)

	if (Ability.DefaultLock && !BasicBuildSave->UnlockedAbilities.Contains(AbilityTag)) return false;

	if (Ability.PreLevelAbility.IsValid() && !MainSave->TakeEffectAbilities.Contains(Ability.PreLevelAbility)) return false;
	
	if (!Ability.RequiredAbilities.IsEmpty())
	{
		for (auto& RequiredTag : Ability.RequiredAbilities)
		{
			if (!MainSave->ChosenAbilities.Contains(RequiredTag) && !BasicBuildSave->ChosenTalents.Contains(RequiredTag)) return false;
		}
	}

	return true;
}

void UAbilityComponent::OnItemRefresh(const FGameplayTag& NewTag, const FGameplayTag& PreShowingAbility, int& RemRefreshPoints)
{
	if (!NewTag.IsValid()) return;

	AbilitiesShowing.Add(NewTag);
	
	UPXMainSaveGame* MainSave = UPXSaveGameSubSystemFuncLib::GetMainData(GetWorld());
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(MainSave)

	if (PreShowingAbility.IsValid())
	{
		MainSave->RemRefreshPoints--;
		AbilitiesShowing.Remove(PreShowingAbility);
	}

	RemRefreshPoints = MainSave->RemRefreshPoints;
}

bool UAbilityComponent::ChoiceAbility(const FGameplayTag& Tag, int& RemSkillPoints)
{
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN_VAL(PXCharacter, false)
	UGameInstance* GameInstance = PXCharacter->GetGameInstance();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN_VAL(GameInstance, false)

	UDataTableSubsystem* DataTableSubsystem = GameInstance->GetSubsystem<UDataTableSubsystem>();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN_VAL(DataTableSubsystem, false)

	UPXMainSaveGame* MainSave = UPXSaveGameSubSystemFuncLib::GetMainData(this);
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN_VAL(MainSave, false)
	
	const FAbility& AbilityData = DataTableSubsystem->GetAbilityDataByTag(Tag);

	if (MainSave->RemSkillPoints < AbilityData.Price) return false;

	MainSave->RemSkillPoints -= AbilityData.Price;
	RemSkillPoints = MainSave->RemSkillPoints;

	LearnAbility(Tag);
		
	return true;
}



void UAbilityComponent::OnLanding()
{
	for (auto& Skill : SkillsHolding)
	{
		if (Skill.IsValid())
		{
			Skill->OnLanding();
		}
	}
	
	ActivateAbilityByTiming(EAbilityTiming::Landing);
}

void UAbilityComponent::OnCrossPlatformLanding()
{
	for (auto& Skill : SkillsHolding)
	{
		if (Skill.IsValid())
		{
			Skill->OnCrossPlatformLanding();
		}
	}

	ActivateAbilityByTiming(EAbilityTiming::CrossPlatformLanding);
}

void UAbilityComponent::OnSkillStart()
{
	UE_LOG(LogTemp, Warning, TEXT("UAbilityComponent::OnSkillStart"));

	ActivateAbilityByTiming(EAbilityTiming::SkillStart);
}

int UAbilityComponent::GetAttackDamagePlusRealtime()
{
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN_VAL(PXCharacter, 0)
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN_VAL(PXCharacter->StateComponent, 0)

	int LocalPlus = 0;
	float FoundR;
	if (FindExtendData(TAG("Ability.Wushu.Set.AttackDamagePlusOnCurHPPercent"), FoundR))
	{
		LocalPlus += FMath::RoundToInt(FoundR * PXCharacter->StateComponent->GetHP()) ;
	}

	// …… 其它技能
	return LocalPlus;
}

void UAbilityComponent::OnAttackStart(EAttackType Type, FVector Direction)
{
	for (auto& Skill : SkillsHolding)
	{
		if (Skill.IsValid())
		{
			Skill->OnAttackStart();
		}
	}
	
	ActivateAbilityByTiming(EAbilityTiming::AttackStart);
}


void UAbilityComponent::OnAttackSkillStart()
{
	for (auto& Skill : SkillsHolding)
	{
		if (Skill.IsValid())
		{
			Skill->OnAttackSkillStart();
		}
	}
	ActivateAbilityByTiming(EAbilityTiming::AttackSkillStart);
}

void UAbilityComponent::OnAttackSkillEnd()
{
	for (auto& Skill : SkillsHolding)
	{
		if (Skill.IsValid())
		{
			Skill->OnAttackSkillEnd();
		}
	}
	ActivateAbilityByTiming(EAbilityTiming::AttackSkillEnd);
}

void UAbilityComponent::OnSkillEndTrigger()
{
	if (!bSkillEndTriggerWindowOpen) return;

	for (auto& Skill : SkillsHolding)
	{
		if (Skill.IsValid())
		{
			Skill->OnSkillEndTrigger();
		}
	}

	ActivateAbilityByTiming(EAbilityTiming::SkillEndTrigger);
}

void UAbilityComponent::OnKillEnemy()
{
	for (auto& Skill : SkillsHolding)
	{
		if (Skill.IsValid())
		{
			Skill->OnKillEnemy();
		}
	}
	ActivateAbilityByTiming(EAbilityTiming::KillEnemy);
}

void UAbilityComponent::OnBuffCalDamage()
{
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(PXCharacter)
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(PXCharacter->BuffComponent)
	
	PXCharacter->BuffComponent->RemoveBuff("Ability.EvadeStrike");
	PXCharacter->BuffComponent->RemoveBuff("Ability.StaticPower");
}

void UAbilityComponent::OnDying(int& RemReviveTimes)
{
	int MaxReviveTimes = -1;
	for (auto& Skill : SkillsHolding)
	{
		int TmpReviveTimes = -1;
		Skill->OnDying(TmpReviveTimes);
		if (MaxReviveTimes < TmpReviveTimes)
		{
			MaxReviveTimes = TmpReviveTimes;
		}
	}
	RemReviveTimes = MaxReviveTimes;

	ActivateAbilityByTiming(EAbilityTiming::Dying);
}

void UAbilityComponent::ActivateAbilityByTiming(EAbilityTiming Timing)
{
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(CachedASC)

	// 同步派发：记录本次触发时机，GA 在 ActivateAbility 内据此区分触发事件
	LastActivatedTiming = Timing;

	FGameplayTagArray TagArray = AbilitiesTiming.FindRef(Timing);
	for (auto& Tag : TagArray.Tags)
	{
		CachedASC->TryActivateAbilityByTag(Tag);
	}
}

void UAbilityComponent::CreateQTE(float _SustainTime, float _Scale)
{
	RemoveQTE();
	
	if (!HurtMaker || !HurtMaker->Implements<UFight_Interface>()
		|| !Execute_IsAlive(HurtMaker)) return;
	
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(KeyPressCountdownWidgetClass)
	KeyPressCountDownWidget = CreateWidget<UKeyPressCountDownWidget>(GetWorld(), KeyPressCountdownWidgetClass);
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(KeyPressCountDownWidget)
	KeyPressCountDownWidget->InitializeData(_SustainTime, _Scale);
	KeyPressCountDownWidget->AddToViewport(100);

	
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(ArrowLineWidgetClass)
	ArrowLineWidget = CreateWidget<UArrowLineWidget>(GetWorld(), ArrowLineWidgetClass);
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(ArrowLineWidget)
	ArrowLineWidget->InitializeData(PXCharacter, HurtMaker, true, 10,
		600, FLinearColor::White, _SustainTime, FVector2D(36, 54),
		FVector2D(64, 64), FVector::Zero());
	ArrowLineWidget->SetRenderScale(FVector2D(_Scale));
	ArrowLineWidget->AddToViewport(100);
}

void UAbilityComponent::RemoveQTE()
{
	if (KeyPressCountDownWidget)
	{
		KeyPressCountDownWidget->RemoveFromParent();	
	}
	if (ArrowLineWidget)
	{
		ArrowLineWidget->RemoveArrowLine();
	}
}

void UAbilityComponent::OnInteract(bool& Keep)
{
	Keep = true;
	
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(PXCharacter)
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(PXCharacter->DataAsset)
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(PXCharacter->DataAsset->InputConfig)

	for (auto& Skill : SkillsHolding)
	{
		if (Skill.IsValid())
		{
			Skill->OnInteract();
		}
	}
	ActivateAbilityByTiming(EAbilityTiming::Interact);
	
	const auto& ActionMap = PXCharacter->DataAsset->InputConfig->ActionMap;
	FGameplayTag Tag = TAG("InputAction.Interact");
	if (!ActionMap.Contains(Tag))
	{
		return;
	}
	
	if (!IsValid(KeyPressCountDownWidget))
	{
		return;
	}

	bool Effect;
	KeyPressCountDownWidget->OnPressed(Effect);

	if (!Effect)
	{
		return;
	}

	if (ArrowLineWidget)
	{
		ArrowLineWidget->RemoveArrowLine();
	}
	
	if (CachedASC)
	{
		if (CachedASC->TryActivateAbilityByTagName("Ability.SkyHandPower"))
		{
			Keep = false;
		}
	}
}

void UAbilityComponent::OnHurtInstigatorDead(FGameplayTag Channel, const FEnemyMessage& Message)
{
	RemoveQTE();
}


void UAbilityComponent::ListenHurtInstigatorDead()
{
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(HurtMaker)
	ABaseEnemy* Enemy = Cast<ABaseEnemy>(HurtMaker);
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(Enemy)

	UGameplayMessageSubsystem& MessageSubsystem = UGameplayMessageSubsystem::Get(this);
	ListenerHandle_OnEnemyDie = MessageSubsystem.RegisterListener(
		PXGameplayTags::GameplayFlow_OnEnemyDie, this, &ThisClass::OnHurtInstigatorDead);
}

FGameplayAbilitySpecHandle UAbilityComponent::GetGameplayAbilityWithTag(const FGameplayTag& Tag)
{
	if (!CachedASC)
	{
		return FGameplayAbilitySpecHandle();
	}
	
	TArray<FGameplayAbilitySpecHandle> OutAbilityHandles;
	FGameplayTagContainer TagContainer(Tag);
	CachedASC->FindAllAbilitiesWithTags(OutAbilityHandles, TagContainer);

	if (OutAbilityHandles.IsEmpty())
	{
		return FGameplayAbilitySpecHandle();
	}
	
	return OutAbilityHandles[0];
}

bool UAbilityComponent::HasExtendData(FGameplayTag Tag)
{
	return AbilityExtendData.Contains(Tag);
}

bool UAbilityComponent::FindExtendData(FGameplayTag Tag, float& Result)
{
	if (AbilityExtendData.Contains(Tag))
	{
		Result = AbilityExtendData[Tag];
		return true;
	}
	Result = 0;
	return false;
}

bool UAbilityComponent::FindAttributeEffects(FGameplayTag Tag, FAttributeEffectArray& Result)
{
	if (AbilityAttributeEffects.Contains(Tag))
	{
		Result = AbilityAttributeEffects[Tag];
		return true;
	}
	Result = FAttributeEffectArray();
	return false;
}

void UAbilityComponent::ApplyAttributeEffects(FGameplayTag Tag)
{
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(PXCharacter);
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(PXCharacter->BuffComponent);
	
	FAttributeEffectArray Effects;
	if (FindAttributeEffects(Tag, Effects))
	{
		PXCharacter->BuffComponent->AddAttributeEffects(Tag, Effects.Data, true);
	}
}

bool UAbilityComponent::GetIsAttacking()
{
	return false;
}

bool UAbilityComponent::GetIsDefending()
{
	return false;
}

void UAbilityComponent::OnAttackHit_Implementation(AActor* Receiver)
{
	for (auto& Skill : SkillsHolding)
	{
		if (Skill.IsValid())
		{
			Skill->OnAttackHit(Receiver);
		}
	}
	ActivateAbilityByTiming(EAbilityTiming::AttackHit);
}

void UAbilityComponent::OnSkillHit_Implementation()
{
	for (auto& Skill : SkillsHolding)
	{
		if (Skill.IsValid())
		{
			Skill->OnSkillHit();
		}
	}
	ActivateAbilityByTiming(EAbilityTiming::SkillHit);
}

void UAbilityComponent::OnBeAttacked_Implementation(AActor* Maker, int InDamage, int& OutDamage, bool bForce)
{
	if (InDamage <= 0)
	{
		OutDamage = 0;
		return;
	}
	
	// Maker 不要求实现 Fight_Interface：盾是否生效只取决于受击者状态，
	// 环境伤害源（如 B_Bomb 等直接继承 Actor 的 BP）也应能被盾链（魔法护盾等）识别并抵消。
	// 后续依赖 Maker 接口的点已各自有保护：CalAcceptDamage/KnockBack/血特效判空或判接口，
	// BOSS 判定见下方显式 Implements 检查，ListenHurtInstigatorDead 内部自带接口闸门
	if (!CachedASC || !Maker)
	{
		OutDamage = InDamage;
		return;
	}

	AcceptDamage = InDamage;
	int RemDamage = InDamage;
	
	HurtMaker = Maker;
	
	ActivateAbilityByTiming(EAbilityTiming::BeAttacked);

	// 所有涉及到 RemDamage 的都需要判断 bForce
	if (!bForce)
	{
		// 不确定是否把受击触发的技能都归类的盾类
		// 移形换影
		if (CachedASC->TryActivateAbilityByTagName("Ability.Mobiliarbus"))
		{
			RemDamage = 0;
		}
	}
	
	if (RemDamage > 0)
	{
		for (auto& Skill : DefenseSkills)
		{
			if (!IsValid(Skill)) continue;

			// 出参必须预初始化：盾类技能（C++ 盾与 BP 盾）存在大量「提前 return 不写 OutDamage」
			// 的路径（ABaseSkill::OnBeAttacked 的 ActivateTiming 闸门、BP 盾未实现 BP_OnBeAttacked 等）。
			// 若留给未初始化栈值，会把前面盾（如魔法护盾 OutDamage=0）已削减的 RemDamage 用垃圾值
			// 冲回原伤，导致致命伤穿盾致死。
			int _OutDamage = RemDamage;
			// 返回值 = 本次是否实际触发（拦截了伤害）
			const bool bTriggered = Skill->OnBeAttacked(Maker, RemDamage, _OutDamage);

			// 某些防御性技能不只是削减伤害
			if (!bForce)
			{
				RemDamage = _OutDamage;

				// 盾实际触发时，把本盾输出按 DataAsset.DamageRemPercent 四舍五入折算后传给下一盾；
				// 未触发（护盾 CD 中、金币不足等）原样放行，比例不生效
				if (bTriggered)
				{
					RemDamage = FMath::RoundToInt32(RemDamage * Skill->GetDamageRemPercent());
				}
			}

			// 四舍五入后剩余伤害 <= 1 即无可再抵消，不再向后传递
			// （DamageRemPercent=0 的全额抵消即旧 StopPropagation=true 的等价语义）
			if (RemDamage <= 1) break;
		}
	}
	
	// Maker 可能不实现 Fight_Interface（环境伤害源，如 B_Bomb）：无接口视为非 BOSS，
	// 避免对非战斗单位直接 Execute_GetOwnCamp 打出脚本警告（行为与空容器返回一致）
	if (!Maker->Implements<UFight_Interface>() || !Execute_GetOwnCamp(Maker).HasTag(TAG("Enemy.BOSS")))
	{	
		if (CachedASC->TryActivateAbilityByTagName("Ability.SkyHandPower.QTE"))
		{
			ListenHurtInstigatorDead();
		}
	}
	
	OutDamage = RemDamage; 
}

void UAbilityComponent::OnBeAttacked_Invulnerable_Implementation()
{
	for (auto& Skill : SkillsHolding)
	{
		if (Skill.IsValid())
		{
			Skill->OnBeAttackedInvulnerable();
		}
	}
	
	ActivateAbilityByTiming(EAbilityTiming::BeAttackedInvulnerable);
}

void UAbilityComponent::OnAttackEffect_Implementation()
{
	for (auto& Skill : SkillsHolding)
	{
		if (Skill.IsValid())
		{
			Skill->OnAttackEffect();
		}
	}
	
	ActivateAbilityByTiming(EAbilityTiming::AttackEffect);
}

void UAbilityComponent::OnAttackWeakPoint_Implementation(AActor* Receiver)
{
	for (auto& Skill : SkillsHolding)
	{
		if (Skill.IsValid())
		{
			Skill->OnHitWeakPoint(Receiver);
		}
	}
	ActivateAbilityByTiming(EAbilityTiming::AttackWeakPoint);
}

void UAbilityComponent::DispatchCharacterReadyToStart()
{
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(CachedASC)
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(PXCharacter)

	// 遍历已授予 GA，调用 OnCharacterReadyToStart（基类默认空实现）。
	// 需要「开局兜底」的天赋 GA 自行重写——触发点归组件、知识归 GA，角色类不感知任何具体天赋。
	for (const FGameplayAbilitySpec& Spec : CachedASC->GetActivatableAbilities())
	{
		if (UPXGameplayAbility* PXAbility = Cast<UPXGameplayAbility>(Spec.Ability))
		{
			PXAbility->OnCharacterReadyToStart(PXCharacter);
		}
	}
}

void UAbilityComponent::DispatchCarriedGoldChanged()
{
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(CachedASC)
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(PXCharacter)

	// 遍历已授予 GA，调用 OnCarriedGoldChanged（基类默认空实现）。
	// 需要「扣款/撒币即时重算」的天赋 GA 自行重写——触发点归组件、知识归 GA，经济函数库不感知任何具体天赋。
	for (const FGameplayAbilitySpec& Spec : CachedASC->GetActivatableAbilities())
	{
		if (UPXGameplayAbility* PXAbility = Cast<UPXGameplayAbility>(Spec.Ability))
		{
			PXAbility->OnCarriedGoldChanged(PXCharacter);
		}
	}
}

void UAbilityComponent::OnPickGold_Implementation()
{
	for (auto& Skill : SkillsHolding)
	{
		if (Skill.IsValid())
		{
			Skill->OnPickGold();
		}
	}

	ActivateAbilityByTiming(EAbilityTiming::PickGold);
}

void UAbilityComponent::OnSkillEffectEnd_Implementation()
{
	for (auto& Skill : SkillsHolding)
	{
		if (Skill.IsValid())
		{
			Skill->OnSkillFinish();
		}
	}
	
	ActivateAbilityByTiming(EAbilityTiming::SkillEnd);

	// 技能结束后的 0.3s 内允许触发 SkillEndTrigger（燕返等连段技）
	bSkillEndTriggerWindowOpen = true;
	// 按组件所属角色唯一化，避免多角色共用固定名导致彼此的窗口定时器被重触发取消
	const FName SkillEndWindowTimerName = FName(GetName() + TEXT("_SkillEndTriggerWindow"));
	UTimerManagerFuncLib::SetRetriggerableDelaySafe(this, SkillEndWindowTimerName, this,
		[this]()
		{
			bSkillEndTriggerWindowOpen = false;
		}, 0.3f);
}

void UAbilityComponent::OnAttackEffectEnd_Implementation()
{
	for (auto& Skill : SkillsHolding)
	{
		if (Skill.IsValid())
		{
			Skill->OnAttackFinish();
		}
	}
	
	ActivateAbilityByTiming(EAbilityTiming::AttackFinish);
}


#undef LOCTEXT_NAMESPACE
