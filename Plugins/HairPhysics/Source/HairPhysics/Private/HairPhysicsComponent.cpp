#include "HairPhysicsComponent.h"

#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Actor.h"

DEFINE_LOG_CATEGORY_STATIC(LogHairPhysics, Log, All);

UHairPhysicsComponent::UHairPhysicsComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UHairPhysicsComponent::BeginPlay()
{
	Super::BeginPlay();

	if (GroomAsset)
	{
		RuntimeParams = GroomAsset->DefaultSolverParams;
		ActiveBodyProfile = GroomAsset->BodyProfile;
		RefreshActiveCollidersFromAsset();

		if (!bHasLoadedGroom)
		{
			SetActiveLOD(ActiveLODIndex);
		}
	}

	if (AActor* Owner = GetOwner())
	{
		CachedSkeletalMesh = Owner->FindComponentByClass<USkeletalMeshComponent>();
		if (CachedSkeletalMesh)
		{
			CurrentHeadTransform = CachedSkeletalMesh->GetSocketTransform(HeadSocketName, RTS_World);
			PrevHeadTransform = CurrentHeadTransform;
		}
	}
}

void UHairPhysicsComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (DeltaTime <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	SimulationTimeSeconds += DeltaTime;

	if (CachedSkeletalMesh)
	{
		PrevHeadTransform = CurrentHeadTransform;
		CurrentHeadTransform = CachedSkeletalMesh->GetSocketTransform(HeadSocketName, RTS_World);
		CurrentHeadVelocityCmS = ((CurrentHeadTransform.GetLocation() - PrevHeadTransform.GetLocation()) / DeltaTime)
			.GetClampedToMaxSize(2500.0);
	}

	TransientWindImpulseCmS = FMath::VInterpTo(TransientWindImpulseCmS, FVector::ZeroVector, DeltaTime, 6.0f);
}

void UHairPhysicsComponent::SetElectrostaticCharge(float NewChargeQ)
{
	RuntimeParams.ElectrostaticChargeQ = NewChargeQ;
}

void UHairPhysicsComponent::SetManaCancellationDamping(float NewDamping)
{
	RuntimeParams.ManaCancellationDamping = FMath::Clamp(NewDamping, 0.0f, 1.0f);
}

void UHairPhysicsComponent::ApplyWindImpulse(const FVector& ImpulseCmS)
{
	TransientWindImpulseCmS += ImpulseCmS;
}

bool UHairPhysicsComponent::LoadStrandFluidGroomFromDisk(const FString& GroomFolderPath, EHairBodyProfile BodyProfile)
{
	FHairBinParsedData LoadedData;
	FString LoadError;
	if (!FHairBinLoader::LoadFromGroomDirectory(GroomFolderPath, BodyProfile, LoadedData, LoadError))
	{
		LastLoadError = LoadError;
		bHasLoadedGroom = false;
		ParsedGroomData = FHairBinParsedData();
		ActiveStrandCount = 0;
		UE_LOG(LogHairPhysics, Warning, TEXT("LoadStrandFluidGroomFromDisk failed for '%s': %s"), *GroomFolderPath, *LoadError);
		return false;
	}

	ParsedGroomData = MoveTemp(LoadedData);
	bHasLoadedGroom = true;
	LoadedGroomFolderPath = GroomFolderPath;
	LastLoadError.Empty();
	ActiveBodyProfile = BodyProfile;
	ActiveColliderSet = ParsedGroomData.ActiveColliders;

	SetActiveLOD(0);

	UE_LOG(
		LogHairPhysics,
		Log,
		TEXT("Loaded StrandFluid groom '%s' (Guides=%u, Strands=%u, Segments=%u, Colliders=%dE/%dC)"),
		*ParsedGroomData.GroomName,
		ParsedGroomData.Header.NumGuides,
		ParsedGroomData.Header.NumStrands,
		ParsedGroomData.Header.SegmentsPerStrand,
		ActiveColliderSet.Ellipsoids.Num(),
		ActiveColliderSet.Capsules.Num());

	return true;
}

void UHairPhysicsComponent::SetActiveLOD(int32 LodIndex)
{
	const TArray<FHairLODTier>* TiersPtr = nullptr;
	if (bHasLoadedGroom && ParsedGroomData.LODTiers.Num() > 0)
	{
		TiersPtr = &ParsedGroomData.LODTiers;
	}
	else if (GroomAsset && GroomAsset->LODTiers.Num() > 0)
	{
		TiersPtr = &GroomAsset->LODTiers;
	}

	const int32 TotalStrands = bHasLoadedGroom
		? static_cast<int32>(ParsedGroomData.Header.NumStrands)
		: (GroomAsset ? GroomAsset->NumPassiveStrands : 0);

	if (TiersPtr != nullptr && TiersPtr->Num() > 0)
	{
		ActiveLODIndex = FMath::Clamp(LodIndex, 0, TiersPtr->Num() - 1);
		const FHairLODTier& Tier = (*TiersPtr)[ActiveLODIndex];
		ActiveLODWidthScale = FMath::Max(Tier.WidthScale, 0.1f);
		ActiveStrandCount = (TotalStrands > 0)
			? FMath::Clamp(FMath::FloorToInt(static_cast<float>(TotalStrands) * Tier.StrandRatio), 1, TotalStrands)
			: 0;
	}
	else
	{
		ActiveLODIndex = 0;
		ActiveLODWidthScale = 1.0f;
		ActiveStrandCount = FMath::Max(0, TotalStrands);
	}
}

void UHairPhysicsComponent::ApplyFluidPreset(EHairFluidPreset Preset)
{
	ActiveFluidPreset = Preset;

	switch (Preset)
	{
	case EHairFluidPreset::Water:
		RuntimeParams.GravityCmS2 = -980.0f;
		RuntimeParams.AddedMass = 4.8f;
		RuntimeParams.StrandWeight = 1.85f;
		RuntimeParams.Buoyancy = 0.84f;
		RuntimeParams.Viscosity = 0.92f;
		RuntimeParams.Turbulence = 0.62f;
		RuntimeParams.VortexStrength = 0.16f;
		RuntimeParams.ContactFriction = 0.08f;
		RuntimeParams.ElectrostaticChargeQ = 0.35f;
		RuntimeParams.RelativePermittivityEpsR = 80.0f;
		RuntimeParams.DebyeLengthCm = 9.0f;
		RuntimeParams.CapillaryCohesion = 0.68f;
		RuntimeParams.AeroDragNormal = 7.5f;
		RuntimeParams.AeroDragTangent = 0.85f;
		RuntimeParams.StiffnessFTL = 0.88f;
		RuntimeParams.BendingCompliance = 0.35f;
		RuntimeParams.RootShapeMemory = 1.8f;
		RuntimeParams.VelocityDamping = 2.8f;
		RuntimeParams.Clumping = 0.26f;
		RuntimeParams.Frizz = 0.06f;
		break;

	case EHairFluidPreset::ZeroG:
		RuntimeParams.GravityCmS2 = 0.0f;
		RuntimeParams.AddedMass = 1.0f;
		RuntimeParams.StrandWeight = 1.85f;
		RuntimeParams.Buoyancy = 0.0f;
		RuntimeParams.Viscosity = 0.32f;
		RuntimeParams.Turbulence = 0.44f;
		RuntimeParams.VortexStrength = 0.25f;
		RuntimeParams.ContactFriction = 0.18f;
		RuntimeParams.ElectrostaticChargeQ = 0.75f;
		RuntimeParams.RelativePermittivityEpsR = 1.0f;
		RuntimeParams.DebyeLengthCm = 16.0f;
		RuntimeParams.CapillaryCohesion = 0.0f;
		RuntimeParams.AeroDragNormal = 1.6f;
		RuntimeParams.AeroDragTangent = 0.20f;
		RuntimeParams.StiffnessFTL = 0.85f;
		RuntimeParams.BendingCompliance = 0.40f;
		RuntimeParams.RootShapeMemory = 1.6f;
		RuntimeParams.VelocityDamping = 1.1f;
		RuntimeParams.Clumping = 0.05f;
		RuntimeParams.Frizz = 0.24f;
		break;

	case EHairFluidPreset::CrimsonAwakening:
		RuntimeParams.GravityCmS2 = -680.0f;
		RuntimeParams.AddedMass = 1.0f;
		RuntimeParams.StrandWeight = 1.45f;
		RuntimeParams.Buoyancy = 0.22f;
		RuntimeParams.Viscosity = 0.38f;
		RuntimeParams.Turbulence = 1.05f;
		RuntimeParams.VortexStrength = 1.40f;
		RuntimeParams.ContactFriction = 0.15f;
		RuntimeParams.ElectrostaticChargeQ = 1.85f;
		RuntimeParams.RelativePermittivityEpsR = 1.0f;
		RuntimeParams.DebyeLengthCm = 18.0f;
		RuntimeParams.CapillaryCohesion = 0.0f;
		RuntimeParams.AeroDragNormal = 3.2f;
		RuntimeParams.AeroDragTangent = 0.42f;
		RuntimeParams.StiffnessFTL = 0.90f;
		RuntimeParams.BendingCompliance = 0.22f;
		RuntimeParams.RootShapeMemory = 2.2f;
		RuntimeParams.VelocityDamping = 1.4f;
		RuntimeParams.Clumping = 0.04f;
		RuntimeParams.Frizz = 0.32f;
		break;

	case EHairFluidPreset::Air:
	default:
		RuntimeParams.GravityCmS2 = -980.0f;
		RuntimeParams.AddedMass = 1.0f;
		RuntimeParams.StrandWeight = 1.85f;
		RuntimeParams.Buoyancy = 0.04f;
		RuntimeParams.Viscosity = 0.45f;
		RuntimeParams.Turbulence = 0.35f;
		RuntimeParams.VortexStrength = 0.0f;
		RuntimeParams.ContactFriction = 0.22f;
		RuntimeParams.ElectrostaticChargeQ = 0.35f;
		RuntimeParams.RelativePermittivityEpsR = 1.0f;
		RuntimeParams.DebyeLengthCm = 14.0f;
		RuntimeParams.CapillaryCohesion = 0.04f;
		RuntimeParams.AeroDragNormal = 1.35f;
		RuntimeParams.AeroDragTangent = 0.18f;
		RuntimeParams.StiffnessFTL = 0.92f;
		RuntimeParams.BendingCompliance = 0.25f;
		RuntimeParams.RootShapeMemory = 2.5f;
		RuntimeParams.VelocityDamping = 1.8f;
		RuntimeParams.Clumping = 0.12f;
		RuntimeParams.Frizz = 0.15f;
		break;
	}
}

void UHairPhysicsComponent::SetBodyProfile(EHairBodyProfile BodyProfile)
{
	ActiveBodyProfile = BodyProfile;
	if (bHasLoadedGroom)
	{
		ParsedGroomData.ActiveColliders = (BodyProfile == EHairBodyProfile::Male)
			? ParsedGroomData.MaleColliders
			: ParsedGroomData.FemaleColliders;
		ActiveColliderSet = ParsedGroomData.ActiveColliders;
	}
	else
	{
		RefreshActiveCollidersFromAsset();
	}
}

void UHairPhysicsComponent::SetForceVectorPoints(const TArray<FHairForceVectorPoint>& Points)
{
	ForceVectorPoints = Points;
}

void UHairPhysicsComponent::ClearForceVectorPoints()
{
	ForceVectorPoints.Reset();
}

int32 UHairPhysicsComponent::GetParsedGuideCount() const
{
	return bHasLoadedGroom ? static_cast<int32>(ParsedGroomData.Header.NumGuides) : 0;
}

int32 UHairPhysicsComponent::GetParsedStrandCount() const
{
	return bHasLoadedGroom ? static_cast<int32>(ParsedGroomData.Header.NumStrands) : 0;
}

int32 UHairPhysicsComponent::GetParsedSegmentsPerStrand() const
{
	return bHasLoadedGroom ? static_cast<int32>(ParsedGroomData.Header.SegmentsPerStrand) : 0;
}

void UHairPhysicsComponent::RefreshActiveCollidersFromAsset()
{
	if (!GroomAsset)
	{
		ActiveColliderSet = FHairColliderSet();
		return;
	}

	const FHairColliderSet& SelectedSet = (ActiveBodyProfile == EHairBodyProfile::Male)
		? GroomAsset->MaleColliders
		: GroomAsset->FemaleColliders;

	if (SelectedSet.Ellipsoids.Num() > 0 || SelectedSet.Capsules.Num() > 0)
	{
		ActiveColliderSet = SelectedSet;
	}
	else
	{
		ActiveColliderSet.Ellipsoids = GroomAsset->HeadAndShoulderColliders;
		ActiveColliderSet.Capsules.Reset();
	}
}
