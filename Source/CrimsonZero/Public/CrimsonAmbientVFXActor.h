#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CrimsonAmbientVFXActor.generated.h"

class UNiagaraComponent;
class UPointLightComponent;
class USceneComponent;
class UStaticMeshComponent;

/**
 * ACrimsonAmbientVFXActor
 *
 * Ambient Niagara VFX + optional Movable PointLight + 3 subtle orbiting
 * fallback mote meshes for campfires, mana motes, and forest sun motes.
 */
UCLASS()
class CRIMSONZERO_API ACrimsonAmbientVFXActor : public AActor
{
	GENERATED_BODY()

public:
	ACrimsonAmbientVFXActor();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|VFX")
	TObjectPtr<USceneComponent> RootScene;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|VFX")
	TObjectPtr<UNiagaraComponent> NiagaraComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|VFX")
	TObjectPtr<UPointLightComponent> AmbientLight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|VFX")
	TArray<TObjectPtr<UStaticMeshComponent>> MoteMeshes;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|VFX")
	FString NiagaraAssetPath;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|VFX")
	FLinearColor MotesColor = FLinearColor(0.2f, 0.85f, 1.0f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|VFX")
	float LightIntensityLumens = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|VFX")
	float LightRadius = 700.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|VFX")
	float DriftRadiusCm = 140.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|VFX")
	float DriftSpeed = 1.1f;

protected:
	float DriftTime = 0.0f;
};
