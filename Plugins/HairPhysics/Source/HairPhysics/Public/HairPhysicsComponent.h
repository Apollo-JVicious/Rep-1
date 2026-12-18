#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HairGroomAsset.h"
#include "HairBinLoader.h"
#include "HairPhysicsComponent.generated.h"

class USkeletalMeshComponent;

/**
 * UHairPhysicsComponent
 *
 * Attaches to a character's skeletal head socket, tracks head kinematics,
 * loads StrandFluid 3D (.hairbin v1 + groom.manifest.json) grooms from disk,
 * manages LOD tiers, fluid medium presets, and interactive 3D force vector points,
 * and exposes gameplay-driven electrostatic charge, mana-cancellation damping,
 * and wind impulses to the HLSL RDG compute solver (HairPBDSolver.usf).
 */
UCLASS(ClassGroup=(Physics), meta=(BlueprintSpawnableComponent))
class HAIRPHYSICS_API UHairPhysicsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHairPhysicsComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics")
	TObjectPtr<UHairGroomAsset> GroomAsset;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics")
	FName HeadSocketName = FName("head");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics")
	FHairPhysicsSolverParams RuntimeParams;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Environment")
	FVector GlobalWindVelocityCmS = FVector(45.0f, 0.0f, 0.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|StrandFluid")
	EHairBodyProfile ActiveBodyProfile = EHairBodyProfile::Female;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|StrandFluid")
	EHairFluidPreset ActiveFluidPreset = EHairFluidPreset::Air;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HairPhysics|Forces")
	TArray<FHairForceVectorPoint> ForceVectorPoints;

	UFUNCTION(BlueprintCallable, Category = "HairPhysics|Gameplay")
	void SetElectrostaticCharge(float NewChargeQ);

	UFUNCTION(BlueprintCallable, Category = "HairPhysics|Gameplay")
	void SetManaCancellationDamping(float NewDamping);

	UFUNCTION(BlueprintCallable, Category = "HairPhysics|Gameplay")
	void ApplyWindImpulse(const FVector& ImpulseCmS);

	UFUNCTION(BlueprintCallable, Category = "HairPhysics|StrandFluid")
	bool LoadStrandFluidGroomFromDisk(const FString& GroomFolderPath, EHairBodyProfile BodyProfile = EHairBodyProfile::Female);

	UFUNCTION(BlueprintCallable, Category = "HairPhysics|StrandFluid")
	void SetActiveLOD(int32 LodIndex);

	UFUNCTION(BlueprintCallable, Category = "HairPhysics|StrandFluid")
	void ApplyFluidPreset(EHairFluidPreset Preset);

	UFUNCTION(BlueprintCallable, Category = "HairPhysics|StrandFluid")
	void SetBodyProfile(EHairBodyProfile BodyProfile);

	UFUNCTION(BlueprintCallable, Category = "HairPhysics|Forces")
	void SetForceVectorPoints(const TArray<FHairForceVectorPoint>& Points);

	UFUNCTION(BlueprintCallable, Category = "HairPhysics|Forces")
	void ClearForceVectorPoints();

	UFUNCTION(BlueprintPure, Category = "HairPhysics|State")
	FVector GetCurrentHeadVelocityCmS() const { return CurrentHeadVelocityCmS; }

	UFUNCTION(BlueprintPure, Category = "HairPhysics|State")
	FTransform GetCurrentHeadWorldTransform() const { return CurrentHeadTransform; }

	UFUNCTION(BlueprintPure, Category = "HairPhysics|State")
	int32 GetParsedGuideCount() const;

	UFUNCTION(BlueprintPure, Category = "HairPhysics|State")
	int32 GetParsedStrandCount() const;

	UFUNCTION(BlueprintPure, Category = "HairPhysics|State")
	int32 GetParsedSegmentsPerStrand() const;

	UFUNCTION(BlueprintPure, Category = "HairPhysics|State")
	int32 GetActiveStrandCount() const { return ActiveStrandCount; }

	UFUNCTION(BlueprintPure, Category = "HairPhysics|State")
	int32 GetActiveLODIndex() const { return ActiveLODIndex; }

	UFUNCTION(BlueprintPure, Category = "HairPhysics|State")
	float GetActiveLODWidthScale() const { return ActiveLODWidthScale; }

	UFUNCTION(BlueprintPure, Category = "HairPhysics|State")
	bool HasLoadedStrandFluidGroom() const { return bHasLoadedGroom; }

	UFUNCTION(BlueprintPure, Category = "HairPhysics|State")
	FString GetLastLoadError() const { return LastLoadError; }

	UFUNCTION(BlueprintPure, Category = "HairPhysics|State")
	const FHairColliderSet& GetActiveColliderSet() const { return ActiveColliderSet; }

	UFUNCTION(BlueprintPure, Category = "HairPhysics|Forces")
	const TArray<FHairForceVectorPoint>& GetForceVectorPoints() const { return ForceVectorPoints; }

	const FHairBinParsedData& GetParsedGroomData() const { return ParsedGroomData; }

protected:
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> CachedSkeletalMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "HairPhysics|State")
	int32 ActiveLODIndex = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "HairPhysics|State")
	int32 ActiveStrandCount = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "HairPhysics|State")
	float ActiveLODWidthScale = 1.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "HairPhysics|Colliders")
	FHairColliderSet ActiveColliderSet;

	FHairBinParsedData ParsedGroomData;
	bool bHasLoadedGroom = false;
	FString LoadedGroomFolderPath;
	FString LastLoadError;

	FTransform CurrentHeadTransform = FTransform::Identity;
	FTransform PrevHeadTransform = FTransform::Identity;
	FVector CurrentHeadVelocityCmS = FVector::ZeroVector;
	FVector TransientWindImpulseCmS = FVector::ZeroVector;
	float SimulationTimeSeconds = 0.0f;

	void RefreshActiveCollidersFromAsset();
};
