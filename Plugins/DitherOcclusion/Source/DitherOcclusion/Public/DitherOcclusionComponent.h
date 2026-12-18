#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DitherOcclusionComponent.generated.h"

class UMaterialInstanceDynamic;
class UMaterialParameterCollection;
class UPrimitiveComponent;

/**
 * UDitherOcclusionComponent
 *
 * Sweeps from the active player camera to the owning character each frame,
 * driving MPC_DitherOcclusion (CameraPos, TargetPos, CutawayEnabled) and smoothly
 * fading WallFadeAlpha on intersecting architectural/prop primitives.
 */
UCLASS(ClassGroup=(Rendering), meta=(BlueprintSpawnableComponent))
class DITHEROCCLUSION_API UDitherOcclusionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDitherOcclusionComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DitherOcclusion")
	bool bOcclusionEnabled = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DitherOcclusion")
	float SweepRadiusCm = 42.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DitherOcclusion")
	float MinWallOpacity = 0.14f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DitherOcclusion")
	float FadeInterpSpeed = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DitherOcclusion")
	FVector TargetOffset = FVector(0.0f, 0.0f, 75.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DitherOcclusion")
	FName FadeScalarParamName = FName("WallFadeAlpha");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DitherOcclusion")
	TSoftObjectPtr<UMaterialParameterCollection> CutawayMPCAsset;

	UFUNCTION(BlueprintCallable, Category = "DitherOcclusion")
	void SetOcclusionEnabled(bool bEnabled);

protected:
	UPROPERTY(Transient)
	TObjectPtr<UMaterialParameterCollection> ResolvedMPC;

	TMap<TWeakObjectPtr<UPrimitiveComponent>, float> ActiveFadeMap;
	TMap<TWeakObjectPtr<UPrimitiveComponent>, TArray<TObjectPtr<UMaterialInstanceDynamic>>> ComponentDMIs;

	void UpdateMaterialParameterCollection(const FVector& CamPos, const FVector& TargetPos) const;
	void ApplyAlphaToComponent(UPrimitiveComponent* Comp, float Alpha);
};
