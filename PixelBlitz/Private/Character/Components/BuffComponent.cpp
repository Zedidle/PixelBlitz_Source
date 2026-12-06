// Fill out your copyright notice in the Description page of Project Settings.


#include "Character/Components/BuffComponent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystemInterface.h"
#include "GameplayTagsManager.h"
#include "NiagaraCommon.h"
#include "NiagaraComponent.h"
#include "NiagaraCullProxyComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "Blueprint/UserWidget.h"
#include "Core/PXGameInstance.h"
#include "GameFramework/Character.h"
#include "GAS/PXASComponent.h"
#include "GAS/AttributeSet/PXAttributeSet.h"
#include "Kismet/KismetSystemLibrary.h"
#include "PixelBlitz/PixelBlitz.h"
#include "Settings/Config/PXCustomSettings.h"
#include "Settings/Config/PXResourceDataAsset.h"
#include "Subsystems/DataTableSubsystem.h"
#include "Subsystems/TimerManagerFuncLib.h"
#include "Utilitys/CommonFuncLib.h"
#include "UI/Buff/BuffStateWidget.h"
#include "Utilitys/DebugFuncLab.h"
#include "Utilitys/PXGameplayStatics.h"

#define LOCTEXT_NAMESPACE "PX"


class UPXAttributeSet;
class UDataTableSubsystem;
// Sets default values for this component's properties
UBuffComponent::UBuffComponent()
{
	// Set this component to be initialized when the game starts, and to be ticked every frame.  You can turn these features
	// off to improve performance if you don't need them.
	PrimaryComponentTick.bCanEverTick = true;

	// ...
}

void UBuffComponent::DestroyComponent(bool bPromoteChildren)
{
	Super::DestroyComponent(bPromoteChildren);

}

void UBuffComponent::InitData()
{
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(Owner)

	UGameInstance* GameInstance = Owner->GetGameInstance();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(GameInstance);

	UDataTableSubsystem* DataTableSubsystem = GameInstance->GetSubsystem<UDataTableSubsystem>();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(DataTableSubsystem);
	
	

	// 其它 Data 
	
}


void UBuffComponent::CheckBuffExpire()
{
	float CurTime = UKismetSystemLibrary::GetGameTimeInSeconds(GetWorld());

	TMap<FGameplayTag, TArray<EPXAttribute>> RemovedTagsEffect;

	for (auto& ele : AttributeEffects)
	{
		FAttributeEffectData& EffectMap = ele.Value;

		for (auto& BuffEffect : EffectMap.Tag2BuffEffect)
		{
			if (CurTime > BuffEffect.Value.EffectedEndTime)
			{
				TArray<EPXAttribute>& Attributes = RemovedTagsEffect.FindOrAdd(BuffEffect.Key);
				Attributes.Add(ele.Key);
			}
		}
	}

	RemoveBuffEffects(RemovedTagsEffect);

	// 到期且已无任何属性效果的 BUFF：同步清注册表 + HUD 过期动画
	for (auto& ele : RemovedTagsEffect)
	{
		if (Tag2AttributeEnums.Contains(ele.Key)) continue;
		ActiveBuffInfos.Remove(ele.Key);
		if (BuffStateWidget)
		{
			BuffStateWidget->BuffExpire(ele.Key);
		}
	}
}

// Called when the game starts
void UBuffComponent::BeginPlay()
{
	Super::BeginPlay();
	Owner = Cast<ACharacter>(GetOwner());
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(Owner)
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(Owner->GetController())
	
	if (Owner->GetController()->IsLocalPlayerController())
	{
		InitData();
	
		if (BuffStateWidgetClass)
		{
			if (UWorld* World = GetWorld())
			{
				BuffStateWidget = Cast<UBuffStateWidget>(CreateWidget(World, BuffStateWidgetClass));
				BuffStateWidget->SetVisibility(ESlateVisibility::Hidden);
				BuffStateWidget->AddToViewport(1);
			}
		}
	}

	if (IAbilitySystemInterface* ASI = Cast<IAbilitySystemInterface>(Owner))
	{
		CachedASC = Cast<UPXASComponent>(ASI->GetAbilitySystemComponent());
		CachedASC->OnGameplayEffectAppliedDelegateToTarget.AddUObject(this, &UBuffComponent::OnGameplayEffectApplied);
		CachedASC->OnAnyGameplayEffectRemovedDelegate().AddUObject(this, &UBuffComponent::OnGameplayEffectRemoved);
	}

	TimerName_CheckBuffEnd = FName("BuffComponent" + FGuid::NewGuid().ToString());
	UTimerManagerFuncLib::SetDelayLoopSafe(GetWorld(), TimerName_CheckBuffEnd, this, &UBuffComponent::CheckBuffExpire, 0.1, -1);
}

void UBuffComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Super::EndPlay(EndPlayReason);
	UTimerManagerFuncLib::CancelDelay(GetWorld(), TimerName_CheckBuffEnd);
	if (BuffStateWidget)
	{
		BuffStateWidget->RemoveFromParent();
	}
}


// Called every frame
void UBuffComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// ...
}

bool UBuffComponent::BuffExist(FGameplayTag Tag) const
{
	return Tag2AttributeEnums.Contains(Tag);
}

FAttributeEffect UBuffComponent::GetAttributeEffectByTag(const FGameplayTag& Tag, EPXAttribute Attribute) const
{
	if (const FAttributeEffectData* Data = AttributeEffects.Find(Attribute))
	{
		if (const FAttributeEffect* Effect = Data->Tag2BuffEffect.Find(Tag))
		{
			return *Effect;
		}
	}
	FAttributeEffect Empty;
	Empty.EffectedPercent = 0.f;
	Empty.EffectedValue = 0.f;
	return Empty;
}


void UBuffComponent::SetBuffStateWidgetVisibility(ESlateVisibility InVisibility)
{
	if (BuffStateWidget)
	{
		BuffStateWidget->SetVisibility(InVisibility);
	}
}

void UBuffComponent::OnGameplayEffectApplied(UAbilitySystemComponent* AbilitySystemComponent,
                                             const FGameplayEffectSpec& GameplayEffectSpec, FActiveGameplayEffectHandle Handle)
{
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(Owner)
	UPXGameInstance* GameInstance = UPXGameplayStatics::GetGameInstance(Owner->GetWorld());
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(GameInstance)

	UDataTableSubsystem* DataTableSubsystem = GameInstance->GetSubsystem<UDataTableSubsystem>();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(DataTableSubsystem)

	const FGameplayTagContainer GameplayTagContainer = GameplayEffectSpec.GetDynamicAssetTags();
	TArray<FGameplayTag> Tags = GameplayTagContainer.GetGameplayTagArray();
	for (const FGameplayTag& Tag : Tags)
	{
		FString TagString = Tag.ToString();
		if (TagString.Contains(".CD"))
		{
			FString AbilityBuffTag, _;
			TagString.Split(".CD", &AbilityBuffTag, &_);
			if (!AbilityBuffTag.IsEmpty())
			{
				RemoveBuff(TAG(*AbilityBuffTag), true);
			}
		}
	}
}

void UBuffComponent::OnGameplayEffectRemoved(const FActiveGameplayEffect& GameplayEffect)
{
	const FGameplayTagContainer GameplayTagContainer = GameplayEffect.Spec.GetDynamicAssetTags();
	TArray<FGameplayTag> Tags = GameplayTagContainer.GetGameplayTagArray();
	for (const FGameplayTag& Tag : Tags)
	{
		FString TagString = Tag.ToString();
		if (TagString.Contains("Buff"))
		{
			AddBuffByTag(Tag);
		}
		else if (TagString.Contains(".CD"))
		{
			FString AbilityBuffTag, _;
			TagString.Split(".CD", &AbilityBuffTag, &_);
			if (!AbilityBuffTag.IsEmpty())
			{
				AddBuffByTag(TAG(*AbilityBuffTag));
			}
		}
	}
}

void UBuffComponent::RemoveBuff(const FGameplayTag& Tag, bool OnlySelf)
{
	if (!Tag.IsValid()) return;

	RemoveBuffOnWidget(Tag, OnlySelf);
	
	if (OnlySelf)
	{
		RemoveAttributeEffectsByTag(Tag);
	}
	else
	{
		FGameplayTagContainer TagContainer = UGameplayTagsManager::Get().RequestGameplayTagChildren(Tag);
		TArray<FGameplayTag> Tags;
		TagContainer.GetGameplayTagArray(Tags);
	
		for (auto& T : Tags)
		{
			RemoveAttributeEffectsByTag(T);
		}
	}
}

void UBuffComponent::RemoveBuffEffects(const TMap<FGameplayTag, TArray<EPXAttribute>>& Effects)
{
	for (auto& Effect : Effects)
	{
		for (auto& AttributeName : Effect.Value)
		{
			RemoveAttributeEffect(AttributeName, Effect.Key);
		}
	}
}

void UBuffComponent::RemoveBuff(const FName& TagName)
{
	RemoveBuff(TAG(TagName));
}

void UBuffComponent::AddBuffOnWidget(FGameplayTag Tag, const FString& BuffName, FLinearColor TextColor, bool Permanent, const FText& BuffDesc, bool bShowInfinite)
{
	if (!Tag.IsValid()) return;

	// 描述兜底：未显式给时回查 BuffOnWidget 表（天气/时辰等直接调用路径，表里填了就能显示）
	FText Desc = BuffDesc;
	if (Desc.IsEmpty() && Owner)
	{
		if (UPXGameInstance* GameInstance = UPXGameplayStatics::GetGameInstance(Owner->GetWorld()))
		{
			if (UDataTableSubsystem* DataTableSubsystem = GameInstance->GetSubsystem<UDataTableSubsystem>())
			{
				const FBuffOnWidget Data = DataTableSubsystem->GetBuffOnWidgetDataByTag(Tag);
				if (Data.Tag.IsValid())
				{
					Desc = Data.BuffDesc;
				}
			}
		}
	}

	// 登记激活表（不依赖 BuffStateWidget 是否存在，供暂停界面等查询）
	ActiveBuffInfos.Add(Tag, FBuffDisplayInfo(Tag, BuffName, TextColor, Permanent, Desc, bShowInfinite));

	// 显示到界面
	if (IsValid(BuffStateWidget))
	{
		if (Permanent)
		{
			BuffStateWidget->BuffPermanent(Tag, BuffName, TextColor);
		}
		else
		{
			if (UBuffFloatingTextWidget* Widget = BuffStateWidget->Tag2Widget_In.FindRef(Tag))
			{
				if (Widget->BuffName != BuffName)
				{
					RemoveBuffOnWidget(Tag, Permanent);
				}
			}

			BuffStateWidget->BuffIn(Tag, BuffName, TextColor);
		}
	}
}

void UBuffComponent::RemoveBuffOnWidget(FGameplayTag Tag, bool OnlySelf)
{
	if (OnlySelf)
	{
		ActiveBuffInfos.Remove(Tag);
		if (IsValid(BuffStateWidget))
		{
			BuffStateWidget->BuffOut(Tag);
		}
	}
	else
	{
		FGameplayTagContainer TagContainer = UGameplayTagsManager::Get().RequestGameplayTagChildren(Tag);
		TArray<FGameplayTag> Tags;
		TagContainer.GetGameplayTagArray(Tags);

		for (auto& T : Tags)
		{
			ActiveBuffInfos.Remove(T);
			if (IsValid(BuffStateWidget))
			{
				BuffStateWidget->BuffOut(T);
			}
		}
	}
}

void UBuffComponent::AddBuffByTagOverrideName(FGameplayTag Tag, bool bNeedPermanent, FString OverrideName)
{
	if (!Tag.IsValid()) return;

	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(Owner)
	UPXGameInstance* GameInstance = UPXGameplayStatics::GetGameInstance(Owner->GetWorld());
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(GameInstance)

	UDataTableSubsystem* DataTableSubsystem = GameInstance->GetSubsystem<UDataTableSubsystem>();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(DataTableSubsystem)

	const FBuffOnWidget Data = DataTableSubsystem->GetBuffOnWidgetDataByTag(Tag);
	if (!Data.Tag.IsValid()) return;

	if (bNeedPermanent && !Data.Permanent) return;

	AddBuffOnWidget(Tag, OverrideName, Data.Color, Data.Permanent, Data.BuffDesc, Data.ShowInfinite);
}

TArray<FBuffDisplayInfo> UBuffComponent::GetActiveBuffInfos() const
{
	TArray<FBuffDisplayInfo> OutInfos;
	OutInfos.Reserve(ActiveBuffInfos.Num());

	for (const auto& Pair : ActiveBuffInfos)
	{
		FBuffDisplayInfo Info = Pair.Value;
		if (!Info.bPermanent && !Info.bDisplayInfinite)
		{
			// 限时 BUFF 的剩余秒数从属性效果动态取（同一 Tag 可对多属性生效，取任意一份）
			for (const auto& AttrPair : AttributeEffects)
			{
				if (const FAttributeEffect* Effect = AttrPair.Value.Tag2BuffEffect.Find(Pair.Key))
				{
					Info.InternalRemainingTime = Effect->GetRemainingTime();
					break;
				}
			}

			// 属性效果查不到（纯展示型）时回退查技能 CD：buff Tag(Ability.X) 的冷却标签 Ability.X.CD
			// 由 UPXGameplayAbility::ApplyCooldown 以 SetByCaller("AbilityCD") 注入时长挂到 ASC，读活跃 GE 剩余时间即可
			if (Info.InternalRemainingTime < 0 && CachedASC)
			{
				const FGameplayTag CooldownTag = FGameplayTag::RequestGameplayTag(FName(*(Pair.Key.ToString() + TEXT(".CD"))), false);
				if (CooldownTag.IsValid())
				{
					const FGameplayEffectQuery Query = FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(CooldownTag));
					const TArray<TPair<float, float>> DurationAndTimeRemaining = CachedASC->GetActiveEffectsTimeRemainingAndDuration(Query);
					if (DurationAndTimeRemaining.Num() > 0)
					{
						Info.InternalRemainingTime = DurationAndTimeRemaining[0].Key;
					}
				}
			}
		}

		// 显示口径：永久或表标 ShowInfinite / >900s → ∞；有剩余秒数 → 1 位小数；纯展示型(取不到时长) → 留空
		if (Info.bPermanent || Info.bDisplayInfinite || Info.InternalRemainingTime > 900)
		{
			Info.RemainText = FText::FromString(TEXT("∞"));
		}
		else if (Info.InternalRemainingTime >= 0)
		{
			Info.RemainText = FText::FromString(FString::Printf(TEXT("%.1fs"), Info.InternalRemainingTime));
		}
		else
		{
			Info.RemainText = FText::GetEmpty();
		}
		OutInfos.Add(MoveTemp(Info));
	}
	return OutInfos;
}

void UBuffComponent::AddBuffByTag(FGameplayTag Tag, bool bNeedPermanent)
{
	if (!Tag.IsValid()) return;

	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(Owner)
	UPXGameInstance* GameInstance = UPXGameplayStatics::GetGameInstance(Owner->GetWorld());
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(GameInstance)

	UDataTableSubsystem* DataTableSubsystem = GameInstance->GetSubsystem<UDataTableSubsystem>();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(DataTableSubsystem)

	const FBuffOnWidget Data = DataTableSubsystem->GetBuffOnWidgetDataByTag(Tag);
	if (!Data.Tag.IsValid()) return;

	if (bNeedPermanent && !Data.Permanent) return;

	AddBuffOnWidget(Tag, Data.BuffName.ToString(), Data.Color, Data.Permanent, Data.BuffDesc, Data.ShowInfinite);
}

void UBuffComponent::ExpireBuff(FGameplayTag Tag)
{
	if (!Tag.IsValid()) return;

	// 同步清注册表
	ActiveBuffInfos.Remove(Tag);

	if (IsValid(BuffStateWidget))
	{
		BuffStateWidget->BuffExpire(Tag);
	}
}

void UBuffComponent::AddAttributeEffect(const FGameplayTag& Tag, EPXAttribute Attribute, bool bSetDirectly, float Percent, float Value,
	float Duration)
{
	FAttributeEffect Effect = FAttributeEffect(Attribute, Percent, Value, Duration);
	AddAttributeEffect(Tag, Effect, bSetDirectly);
}

void UBuffComponent::AddAttributeEffect(const FGameplayTag& Tag, const FAttributeEffect& Effect, bool bSetDirectly)
{
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(CachedASC)
	EPXAttribute AttributeEnum = Effect.EffectedAttribute;
	FAttributeEffect DealEffect = DealEffectInternal(Effect);
	
	FString AttributeName = GetAttributeNameByEnum(AttributeEnum);
	if (AttributeName.IsEmpty()) return;
	
	if (AttributeName.StartsWith("Basic") || AttributeName.StartsWith("Cur"))
	{
		FAttributeEffectData& AttributeEffectData = AttributeEffects.FindOrAdd(AttributeEnum);
		if (bSetDirectly)
		{
			AttributeEffectData.SetBuffEffect(Tag, DealEffect);
		}
		else
		{
			AttributeEffectData.AddBuffEffect(Tag, DealEffect);
		}

		TArray<EPXAttribute>& AttributeEnums = Tag2AttributeEnums.FindOrAdd(Tag);
		AttributeEnums.AddUnique(AttributeEnum);
		
		UpdateAttribute(AttributeName);
	}
	else
	{
		float PreValue = CachedASC->GetAttributeValue(AttributeEnum);
		float CurValue = PreValue * (1 + DealEffect.EffectedPercent) + DealEffect.EffectedValue;
		
		CachedASC->SetAttributeValue(AttributeEnum, CurValue);
	}
}

void UBuffComponent::AddAttributeEffects(const FGameplayTag& Tag, const TArray<FAttributeEffect>& Effects, bool bSetDirectly)
{
	for (auto& Effect : Effects)
	{
		AddAttributeEffect(Tag, Effect, bSetDirectly);
	}
}

FAttributeEffect UBuffComponent::DealEffectInternal(const FAttributeEffect& Effect)
{
	FAttributeEffect NewEffect = Effect;
	if (NewEffect.EffectedAttribute == EPXAttribute::CurSpeed)
	{
		float CurSpeedDownResist = CachedASC->GetAttributeValue(EPXAttribute::CurSpeedDownResist);
		if (Effect.EffectedPercent < 0)
		{
			NewEffect.EffectedPercent = Effect.EffectedPercent * (1 - CurSpeedDownResist);
		}
		if (Effect.EffectedValue < 0)
		{
			NewEffect.EffectedValue = Effect.EffectedValue * (1 - CurSpeedDownResist);
		}
	}
	return NewEffect;
}

void UBuffComponent::RemoveAttributeEffect(EPXAttribute AttributeEnum, const FGameplayTag& Tag)
{
	FAttributeEffectData* AttributeEffectData = AttributeEffects.Find(AttributeEnum);
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(AttributeEffectData)
	
	AttributeEffectData->RemoveBuffEffect(Tag);
	if (auto Attributes = Tag2AttributeEnums.Find(Tag))
	{
		Attributes->Remove(AttributeEnum);
		if (Attributes->IsEmpty())
		{
			Tag2AttributeEnums.Remove(Tag);
		}
	}

	UpdateAttribute( AttributeEnum );
}

void UBuffComponent::RemoveAttributeEffectsByTag(const FGameplayTag& Tag)
{
	if (TArray<EPXAttribute>* AttributeEnumsPtr = Tag2AttributeEnums.Find(Tag))
	{
		TArray<EPXAttribute>& AttributeEnums = *AttributeEnumsPtr;
		for (int32 i = AttributeEnums.Num() - 1; i >= 0; --i)
		{
			if (AttributeEnums.IsValidIndex(i))
			{
				RemoveAttributeEffect(AttributeEnums[i], Tag);
			}
		}
	}
}

void UBuffComponent::UpdateAttribute(const FString& AttributeName)
{
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(CachedASC)
	
	FString _, InitAttributeName;
	FString BasicAttributeName, CurAttributeName;
	if (AttributeName.Split("Basic", &_, &InitAttributeName) || AttributeName.Split("Cur", &_, &InitAttributeName))
	{
		BasicAttributeName = "Basic" + InitAttributeName;
		CurAttributeName = "Cur" + InitAttributeName;
	}

	EPXAttribute BasicAttributeEnum = AttributeNameToEnumMap.FindRef(BasicAttributeName);
	EPXAttribute CurAttributeEnum = AttributeNameToEnumMap.FindRef(CurAttributeName);
	const FAttributeEffectData& BasicAttributeEffectData = AttributeEffects.FindRef(BasicAttributeEnum);
	const FAttributeEffectData& CurAttributeEffectData = AttributeEffects.FindRef(CurAttributeEnum);
	
	float BasicAttributeValue = CachedASC->GetAttributeValue(BasicAttributeName);
	float BasicEffectedPercent = BasicAttributeEffectData.Percent;
	float BasicEffectedValue = BasicAttributeEffectData.Value;
	float CurEffectedPercent = CurAttributeEffectData.Percent;
	float CurEffectedValue = CurAttributeEffectData.Value;

	float CurAttributeValue = (BasicAttributeValue *  (1 + BasicEffectedPercent) + BasicEffectedValue) * (1 + CurEffectedPercent) + CurEffectedValue;
	CachedASC->SetAttributeValue(CurAttributeEnum, CurAttributeValue);

	if (CurAttributeValue < BasicAttributeValue * 1.05 && CurAttributeValue > BasicAttributeValue * 0.95)
	{
		RemoveBuffNS(CurAttributeEnum, true);
		RemoveBuffNS(CurAttributeEnum, false);
	}
	else if (CurAttributeValue > BasicAttributeValue * 1.05)
	{
		RemoveBuffNS(CurAttributeEnum, false);
		AddBuffNS(CurAttributeEnum);
	}
	else if (CurAttributeValue < BasicAttributeValue * 0.95)
	{
		RemoveBuffNS(CurAttributeEnum, true);
		AddBuffNS(CurAttributeEnum, false);
	}
}

void UBuffComponent::UpdateAttribute(EPXAttribute AttributeEnum)
{
	UpdateAttribute(GetAttributeNameByEnum(AttributeEnum));
}

FString UBuffComponent::GetAttributeNameByEnum(EPXAttribute AttributeName) const
{
	for (auto& V : AttributeNameToEnumMap)
	{
		if (V.Value == AttributeName) return V.Key;
	}
	return FString();
}

void UBuffComponent::AddBuffNS(EPXAttribute AttributeEnum, bool bPlus)
{
	if (bPlus)
	{
		if (AttributeEnum == EPXAttribute::CurSpeed)
		{
			const UPXCustomSettings* Settings = GetDefault<UPXCustomSettings>();
			CHECK_RAW_POINTER_IS_VALID_OR_RETURN(Settings)

			const UPXResourceDataAsset* ResourceDataAsset = Settings->ResourceDataAsset.LoadSynchronous();
			CHECK_RAW_POINTER_IS_VALID_OR_RETURN(ResourceDataAsset)

			if (ResourceDataAsset && ResourceDataAsset->NS_SpeedUP.LoadSynchronous())
			{
				UNiagaraComponent* NiagaraComponent = UNiagaraFunctionLibrary::SpawnSystemAttached(
					ResourceDataAsset->NS_SpeedUP.LoadSynchronous(),
					Owner->GetRootComponent(),
					FName(""),
					FVector::ZeroVector,
					FRotator::ZeroRotator,
					EAttachLocation::Type::KeepRelativeOffset,
					false,
					true,
					ENCPoolMethod::None,
					true
				);
				// 后续看如何补充管理
				AttributeEnum2Niagara.Add(AttributeEnum, NiagaraComponent);
			}
		}
	}
	else
	{
		
	}
}

void UBuffComponent::RemoveBuffNS(EPXAttribute AttributeEnum, bool bPlus)
{
	TObjectPtr<UNiagaraComponent> NiagaraPtr = AttributeEnum2Niagara.FindRef(AttributeEnum);
	if (UNiagaraComponent* Niagara = NiagaraPtr.Get())  // FindRef返回值，不是指针
	{
		Niagara->DestroyComponent();
		AttributeEnum2Niagara.Remove(AttributeEnum);
	}
}

#undef LOCTEXT_NAMESPACE
