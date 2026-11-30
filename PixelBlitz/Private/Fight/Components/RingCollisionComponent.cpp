// Fill out your copyright notice in the Description page of Project Settings.

#include "Fight/Components/RingCollisionComponent.h"

#include "Components/CapsuleComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/OverlapResult.h"
#include "Interfaces/Fight_Interface.h"
#include "PixelBlitz/PixelBlitz.h"

URingCollisionComponent::URingCollisionComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void URingCollisionComponent::BeginPlay()
{
	Super::BeginPlay();

	AActor* Owner = GetOwner();
	if (Owner && bUseCampFilter && Owner->Implements<UFight_Interface>())
	{
		EnemyTags = IFight_Interface::Execute_GetEnemyCamp(Owner);
	}

	// 仅调试绘制时启用 Tick
	SetComponentTickEnabled(bDrawDebug);
}

void URingCollisionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (bDrawDebug)
	{
		DrawRingDebug();
	}
}

void URingCollisionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	DisableRingCapsuleProxy();

	Super::EndPlay(EndPlayReason);
}

// ---- 查询模式 ----

FVector URingCollisionComponent::GetRingCenter() const
{
	// 组件自身世界变换为轴心（USceneComponent，可挂 Boss 根组件或任意 Socket）
	return GetComponentTransform().GetLocation();
}

float URingCollisionComponent::GetEffectiveInnerRadius() const
{
	return (InnerRadius >= OuterRadius) ? 0.f : InnerRadius;
}

bool URingCollisionComponent::IsLocationInRing(const FVector& WorldLocation) const
{
	const FVector Center = GetRingCenter();

	// XY 平面环判定（DistXY 自动忽略 Z）
	const float DistXY = FVector::DistXY(Center, WorldLocation);
	const float Inner = GetEffectiveInnerRadius();
	if (DistXY <= Inner || DistXY > OuterRadius)
	{
		return false;
	}

	// 高度判定
	if (!bIgnoreHeight && FMath::Abs(WorldLocation.Z - Center.Z) > HalfHeight)
	{
		return false;
	}

	return true;
}

bool URingCollisionComponent::IsActorInRing(AActor* Actor) const
{
	if (!Actor)
	{
		return false;
	}

	if (!IsLocationInRing(Actor->GetActorLocation()))
	{
		return false;
	}

	return PassesCampFilter(Actor);
}

TArray<AActor*> URingCollisionComponent::GetActorsInRing(const TArray<AActor*>& ActorsToIgnore)
{
	TArray<AActor*> OutActors;
	UWorld* World = GetWorld();
	AActor* Owner = GetOwner();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN_VAL(World, OutActors)
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN_VAL(Owner, OutActors)

	// 粗筛：外半径球体 Overlap（性能上远小于遍历全部 Pawn）
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams QueryParams(TEXT("RingCollision"), false);
	QueryParams.AddIgnoredActor(Owner);
	QueryParams.AddIgnoredActors(ActorsToIgnore);

	FCollisionObjectQueryParams ObjectQueryParams(DetectionChannel);
	World->OverlapMultiByObjectType(Overlaps, GetRingCenter(), FQuat::Identity,
		ObjectQueryParams, FCollisionShape::MakeSphere(OuterRadius), QueryParams);

	TSet<AActor*> UniqueActors;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* HitActor = Overlap.GetActor();
		if (!HitActor || UniqueActors.Contains(HitActor))
		{
			continue;
		}

		// 精筛：环剔除（内半径 + 高度）+ 阵营
		if (IsActorInRing(HitActor))
		{
			UniqueActors.Add(HitActor);
			OutActors.Add(HitActor);
		}
	}

	if (bDrawDebug)
	{
		DrawRingDebug();
	}

	return OutActors;
}

// ---- 事件模式（胶囊代理）----

UCapsuleComponent* URingCollisionComponent::EnableRingCapsuleProxy(USceneComponent* NewAttachParent, FName NewSocketName)
{
	// 已有代理直接复用（外形参数按当前环参数刷新）
	if (RingCapsuleProxy)
	{
		RingCapsuleProxy->SetCapsuleSize(OuterRadius, FMath::Max(HalfHeight, 1.f), false);
		return RingCapsuleProxy;
	}

	AActor* Owner = GetOwner();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN_VAL(Owner, nullptr)
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN_VAL(NewAttachParent, nullptr)

	UCapsuleComponent* Capsule = NewObject<UCapsuleComponent>(Owner);
	Capsule->SetupAttachment(NewAttachParent, NewSocketName);
	Capsule->SetCapsuleSize(OuterRadius, FMath::Max(HalfHeight, 1.f), false);

	// QueryOnly：只做重叠检测，不产生物理响应
	Capsule->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Capsule->SetCollisionObjectType(DetectionChannel);
	Capsule->SetGenerateOverlapEvents(true);
	Capsule->SetCollisionResponseToAllChannels(ECR_Ignore);
	Capsule->SetCollisionResponseToChannel(DetectionChannel, ECR_Overlap);

	Capsule->OnComponentBeginOverlap.AddUniqueDynamic(this, &URingCollisionComponent::HandleProxyBeginOverlap);
	Capsule->OnComponentEndOverlap.AddUniqueDynamic(this, &URingCollisionComponent::HandleProxyEndOverlap);
	Capsule->RegisterComponent();

	RingCapsuleProxy = Capsule;
	return Capsule;
}

void URingCollisionComponent::DisableRingCapsuleProxy()
{
	if (!RingCapsuleProxy)
	{
		return;
	}

	RingCapsuleProxy->OnComponentBeginOverlap.RemoveAll(this);
	RingCapsuleProxy->OnComponentEndOverlap.RemoveAll(this);
	RingCapsuleProxy->DestroyComponent();
	RingCapsuleProxy = nullptr;

	CurrentRingActors.Empty();
}

void URingCollisionComponent::HandleProxyBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	// 胶囊代理是实心外圆，这里做环剔除：内圈（安全区）不算进入
	if (!OtherActor || CurrentRingActors.Contains(OtherActor) || !IsActorInRing(OtherActor))
	{
		return;
	}

	CurrentRingActors.AddUnique(OtherActor);
	OnRingActorEnter.Broadcast(OtherActor);
}

void URingCollisionComponent::HandleProxyEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (!OtherActor || !CurrentRingActors.Contains(OtherActor))
	{
		return;
	}

	CurrentRingActors.Remove(OtherActor);
	OnRingActorExit.Broadcast(OtherActor);
}

// ---- 内部 ----

bool URingCollisionComponent::PassesCampFilter(AActor* Actor) const
{
	if (!bUseCampFilter || EnemyTags.IsEmpty())
	{
		return true;
	}

	AActor* Owner = GetOwner();
	if (!Owner || !Actor->Implements<UFight_Interface>() || !Owner->Implements<UFight_Interface>())
	{
		return true;
	}

	return IFight_Interface::Execute_GetOwnCamp(Actor).HasAny(EnemyTags);
}

void URingCollisionComponent::DrawRingDebug()
{
	UWorld* World = GetWorld();
	CHECK_RAW_POINTER_IS_VALID_OR_RETURN(World)

	const FVector Center = GetRingCenter();
	const float Inner = GetEffectiveInnerRadius();
	const FVector Top = Center + FVector(0.f, 0.f, HalfHeight);
	const FVector Bottom = Center - FVector(0.f, 0.f, HalfHeight);

	// 外圈（红）：中心面 + 上下面
	DrawDebugCircle(World, Center, OuterRadius, DebugSegments, FColor::Red, false, DebugLifeTime, 0, DebugThickness, FVector(0, 1, 0), FVector(1, 0, 0), false);
	DrawDebugCircle(World, Top, OuterRadius, DebugSegments, FColor::Red, false, DebugLifeTime, 0, DebugThickness, FVector(0, 1, 0), FVector(1, 0, 0), false);
	DrawDebugCircle(World, Bottom, OuterRadius, DebugSegments, FColor::Red, false, DebugLifeTime, 0, DebugThickness, FVector(0, 1, 0), FVector(1, 0, 0), false);

	// 内圈（黄）：安全区边界
	if (Inner > 0.f)
	{
		DrawDebugCircle(World, Center, Inner, DebugSegments, FColor::Yellow, false, DebugLifeTime, 0, DebugThickness, FVector(0, 1, 0), FVector(1, 0, 0), false);
		DrawDebugCircle(World, Top, Inner, DebugSegments, FColor::Yellow, false, DebugLifeTime, 0, DebugThickness, FVector(0, 1, 0), FVector(1, 0, 0), false);
		DrawDebugCircle(World, Bottom, Inner, DebugSegments, FColor::Yellow, false, DebugLifeTime, 0, DebugThickness, FVector(0, 1, 0), FVector(1, 0, 0), false);
	}

	// 竖向连线（绿）：内外圆柱壁，每 45° 一根
	for (int32 i = 0; i < 8; ++i)
	{
		const float AngleRad = FMath::DegreesToRadians(45.f * i);
		const FVector DirXY(FMath::Cos(AngleRad), FMath::Sin(AngleRad), 0.f);
		DrawDebugLine(World, Bottom + DirXY * OuterRadius, Top + DirXY * OuterRadius, FColor::Green, false, DebugLifeTime, 0, DebugThickness);
		if (Inner > 0.f)
		{
			DrawDebugLine(World, Bottom + DirXY * Inner, Top + DirXY * Inner, FColor::Yellow, false, DebugLifeTime, 0, DebugThickness);
		}
	}
}
