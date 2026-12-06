// Fill out your copyright notice in the Description page of Project Settings.


#include "Fight/Skills/BaseDefenseSkill.h"

#include "NiagaraFunctionLibrary.h"
#include "Sound/SoundCue.h"
#include "Utilitys/SoundFuncLib.h"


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
	
}
