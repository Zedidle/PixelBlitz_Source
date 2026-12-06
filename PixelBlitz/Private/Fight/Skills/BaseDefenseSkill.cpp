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

void ABaseDefenseSkill::BeginPlay()
{
	Super::BeginPlay();

	if (DataAsset)
	{
		AbilityTag = DataAsset->AbilityTag;
		Priority = DataAsset->Priority;
		StopPropagation = DataAsset->StopPropagation;
	}
	
}
