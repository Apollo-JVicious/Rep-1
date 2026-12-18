#include "DitherOcclusionComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"

UDitherOcclusionComponent::UDitherOcclusionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
	CutawayMPCAsset = TSoftObjectPtr<UMaterialParameterCollection>(FSoftObjectPath(TEXT("/Game/Materials/MPC_DitherOcclusion.MPC_DitherOcclusion")));
}

void UDitherOcclusionComponent::BeginPlay()
{
	Super::BeginPlay();
	if (!CutawayMPCAsset.IsNull())
	{
		ResolvedMPC = CutawayMPCAsset.LoadSynchronous();
	}
}

void UDitherOcclusionComponent::SetOcclusionEnabled(bool bEnabled)
{
	bOcclusionEnabled = bEnabled;
	if (!bOcclusionEnabled)
	{
		for (auto& Pair : ActiveFadeMap)
		{
			if (UPrimitiveComponent* Comp = Pair.Key.Get())
			{
				ApplyAlphaToComponent(Comp, 1.0f);
			}
		}
		ActiveFadeMap.Empty();
	}
}

void UDitherOcclusionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	UWorld* World = GetWorld();
	AActor* Owner = GetOwner();
	if (!World || !Owner || !bOcclusionEnabled)
	{
		return;
	}

	APlayerController* PC = UGameplayStatics::GetPlayerController(World, 0);
	if (!PC || !PC->PlayerCameraManager)
	{
		return;
	}

	const FVector CamPos = PC->PlayerCameraManager->GetCameraLocation();
	const FVector TargetPos = Owner->GetActorLocation() + TargetOffset;

	UpdateMaterialParameterCollection(CamPos, TargetPos);

	TSet<UPrimitiveComponent*> HitThisFrame;
	TArray<FHitResult> Hits;
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(DitherOcclusionSweep), false, Owner);
	QueryParams.AddIgnoredActor(Owner);

	const FCollisionShape Sphere = FCollisionShape::MakeSphere(SweepRadiusCm);
	if (World->SweepMultiByChannel(Hits, CamPos, TargetPos, FQuat::Identity, ECC_Visibility, Sphere, QueryParams))
	{
		for (const FHitResult& Hit : Hits)
		{
			if (UPrimitiveComponent* Comp = Hit.GetComponent())
			{
				HitThisFrame.Add(Comp);
				if (!ActiveFadeMap.Contains(Comp))
				{
					ActiveFadeMap.Add(Comp, 1.0f);
				}
			}
		}
	}

	TArray<TWeakObjectPtr<UPrimitiveComponent>> ToRemove;
	for (auto& Pair : ActiveFadeMap)
	{
		UPrimitiveComponent* Comp = Pair.Key.Get();
		if (!Comp)
		{
			ToRemove.Add(Pair.Key);
			continue;
		}

		const float TargetAlpha = HitThisFrame.Contains(Comp) ? MinWallOpacity : 1.0f;
		Pair.Value = FMath::FInterpTo(Pair.Value, TargetAlpha, DeltaTime, FadeInterpSpeed);
		ApplyAlphaToComponent(Comp, Pair.Value);

		if (!HitThisFrame.Contains(Comp) && FMath::IsNearlyEqual(Pair.Value, 1.0f, 0.01f))
		{
			ApplyAlphaToComponent(Comp, 1.0f);
			ToRemove.Add(Pair.Key);
		}
	}

	for (const auto& Key : ToRemove)
	{
		ActiveFadeMap.Remove(Key);
	}
}

void UDitherOcclusionComponent::UpdateMaterialParameterCollection(const FVector& CamPos, const FVector& TargetPos) const
{
	if (!ResolvedMPC || !GetWorld())
	{
		return;
	}
	UKismetMaterialLibrary::SetVectorParameterValue(GetWorld(), ResolvedMPC, FName("CameraPos"), FLinearColor(CamPos));
	UKismetMaterialLibrary::SetVectorParameterValue(GetWorld(), ResolvedMPC, FName("TargetPos"), FLinearColor(TargetPos));
	UKismetMaterialLibrary::SetScalarParameterValue(GetWorld(), ResolvedMPC, FName("CutawayEnabled"), bOcclusionEnabled ? 1.0f : 0.0f);
}

void UDitherOcclusionComponent::ApplyAlphaToComponent(UPrimitiveComponent* Comp, float Alpha)
{
	if (!Comp)
	{
		return;
	}

	TArray<TObjectPtr<UMaterialInstanceDynamic>>* DMIs = ComponentDMIs.Find(Comp);
	if (!DMIs)
	{
		TArray<TObjectPtr<UMaterialInstanceDynamic>> Created;
		const int32 NumMats = Comp->GetNumMaterials();
		Created.Reserve(NumMats);
		for (int32 Idx = 0; Idx < NumMats; ++Idx)
		{
			if (UMaterialInterface* Mat = Comp->GetMaterial(Idx))
			{
				UMaterialInstanceDynamic* DMI = Comp->CreateDynamicMaterialInstance(Idx, Mat);
				if (DMI)
				{
					Created.Add(DMI);
				}
			}
		}
		DMIs = &ComponentDMIs.Add(Comp, MoveTemp(Created));
	}

	for (UMaterialInstanceDynamic* DMI : *DMIs)
	{
		if (DMI)
		{
			DMI->SetScalarParameterValue(FadeScalarParamName, Alpha);
		}
	}
}
