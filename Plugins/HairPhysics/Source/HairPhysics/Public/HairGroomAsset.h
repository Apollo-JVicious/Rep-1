#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "HairGroomAsset.generated.h"

UENUM(BlueprintType)
enum class EHairSimulationBackend : uint8
{
	HybridGuideCards      = 0 UMETA(DisplayName = "Hybrid Guide-Cards + Passive Strands"),
	StrandFluidIndividual = 1 UMETA(DisplayName = "StrandFluid Individual Strands (.hairbin)"),
	UnifiedDual           = 2 UMETA(DisplayName = "Unified Dual (Cards + Fluid Strands)")
};

UENUM(BlueprintType)
enum class EHairBodyProfile : uint8
{
	Female = 0 UMETA(DisplayName = "Female"),
	Male   = 1 UMETA(DisplayName = "Male")
};

UENUM(BlueprintType)
enum class EHairFluidPreset : uint8
{
	Air              = 0 UMETA(DisplayName = "Air (Studio Breeze)"),
	Water            = 1 UMETA(DisplayName = "Water (Submerged Silk)"),
	ZeroG            = 2 UMETA(DisplayName = "Zero-G (Void)"),
	CrimsonAwakening = 3 UMETA(DisplayName = "Crimson Awakening")
};

UENUM(BlueprintType)
enum class EHairForceVectorPointType : uint8
{
	Jet    = 0 UMETA(DisplayName = "Jet"),
	Vortex = 1 UMETA(DisplayName = "Vortex"),
	Charge = 2 UMETA(DisplayName = "Charge")
};

USTRUCT(BlueprintType)
struct HAIRPHYSICS_API FHairColliderEllipsoid
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Colliders")
	FVector LocalCenter = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Colliders")
	FVector RadiiCm = FVector(9.5f, 10.5f, 11.5f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Colliders")
	FName Name = NAME_None;
};

USTRUCT(BlueprintType)
struct HAIRPHYSICS_API FHairColliderCapsule
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Colliders")
	FName Name = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Colliders")
	FVector PointA = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Colliders")
	FVector PointB = FVector(0.0f, 0.0f, 10.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Colliders", meta = (ClampMin = "0.1"))
	float RadiusCm = 5.0f;
};

USTRUCT(BlueprintType)
struct HAIRPHYSICS_API FHairColliderSet
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Colliders")
	TArray<FHairColliderEllipsoid> Ellipsoids;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Colliders")
	TArray<FHairColliderCapsule> Capsules;
};

USTRUCT(BlueprintType)
struct HAIRPHYSICS_API FHairLODTier
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|LOD")
	FName Id = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|LOD")
	FString Label;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|LOD", meta = (ClampMin = "0.01", ClampMax = "1.0"))
	float StrandRatio = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|LOD", meta = (ClampMin = "0.1"))
	float WidthScale = 1.0f;
};

USTRUCT(BlueprintType)
struct HAIRPHYSICS_API FHairForceVectorPoint
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Forces")
	EHairForceVectorPointType Type = EHairForceVectorPointType::Jet;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Forces")
	FVector WorldPosition = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Forces")
	FVector Direction = FVector::ForwardVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Forces")
	float Strength = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Forces", meta = (ClampMin = "1.0"))
	float RadiusCm = 25.0f;
};

USTRUCT(BlueprintType)
struct HAIRPHYSICS_API FHairPhysicsSolverParams
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Solver", meta = (ClampMin = "1", ClampMax = "8"))
	int32 Substeps = 4;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Solver")
	float GravityCmS2 = -980.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Solver", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float StiffnessFTL = 0.92f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Solver", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BendingCompliance = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Electrostatics")
	float ElectrostaticChargeQ = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Electrostatics", meta = (ClampMin = "1.0"))
	float RelativePermittivityEpsR = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Electrostatics", meta = (ClampMin = "0.5"))
	float DebyeLengthCm = 12.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Fluid", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CapillaryCohesion = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Coupling", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float AsymmetricGuideToPassiveWeight = 0.85f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Cards", meta = (ClampMin = "0.1"))
	float SilhouetteAdaptiveCardWidthCm = 1.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Gameplay", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ManaCancellationDamping = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Aero")
	float AeroDragNormal = 1.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Aero")
	float AeroDragTangent = 0.18f;

	// StrandFluid 3D medium & hydrodynamic parameters
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Fluid", meta = (ClampMin = "1.0"))
	float AddedMass = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Fluid", meta = (ClampMin = "0.35"))
	float StrandWeight = 1.85f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Fluid", meta = (ClampMin = "0.0", ClampMax = "1.2"))
	float Buoyancy = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Fluid", meta = (ClampMin = "0.0"))
	float Viscosity = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Fluid", meta = (ClampMin = "0.0"))
	float Turbulence = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Fluid")
	float VortexStrength = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Fluid", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ContactFriction = 0.22f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Fluid", meta = (ClampMin = "0.0"))
	float RootShapeMemory = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Fluid", meta = (ClampMin = "0.0"))
	float VelocityDamping = 1.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Styling", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Clumping = 0.12f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Styling", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Frizz = 0.15f;
};

/**
 * UHairGroomAsset
 *
 * Engine-native descriptor for both Three.js hybrid guide-card rigs and
 * StrandFluid (.hairbin v1) individual-strand grooms.
 */
UCLASS(BlueprintType)
class HAIRPHYSICS_API UHairGroomAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics")
	EHairSimulationBackend SimulationBackend = EHairSimulationBackend::UnifiedDual;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics")
	EHairBodyProfile BodyProfile = EHairBodyProfile::Female;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics")
	FString SourceGroomRelativePath;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HairPhysics|Topology")
	int32 NumGuides = 320;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HairPhysics|Topology")
	int32 NumPassiveStrands = 12000;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HairPhysics|Topology")
	int32 SegmentsPerStrand = 16;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HairPhysics|Topology")
	float PartOffsetXCm = 1.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Colliders")
	TArray<FHairColliderEllipsoid> HeadAndShoulderColliders;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Colliders")
	FHairColliderSet FemaleColliders;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Colliders")
	FHairColliderSet MaleColliders;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|LOD")
	TArray<FHairLODTier> LODTiers;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Defaults")
	FHairPhysicsSolverParams DefaultSolverParams;
};
