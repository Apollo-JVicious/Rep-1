#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CrimsonCollectibleActor.generated.h"

class ACrimsonZeroCharacter;
class UPointLightComponent;
class USceneComponent;
class USphereComponent;
class UStaticMeshComponent;

/**
 * ACrimsonCollectibleActor
 *
 * Dual-purpose Resonance Shard (auto-pickup on overlap: +15 HP, +25 Resonance,
 * +100 Style) and Trial Shrine (interactable [E] heal + enemy wave reset).
 */
UCLASS()
class CRIMSONZERO_API ACrimsonCollectibleActor : public AActor
{
	GENERATED_BODY()

public:
	ACrimsonCollectibleActor();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Collectible")
	void ActivateShrine(ACrimsonZeroCharacter* Activator);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Collectible")
	TObjectPtr<USceneComponent> RootScene;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Collectible")
	TObjectPtr<UStaticMeshComponent> VisualMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Collectible")
	TObjectPtr<USphereComponent> PickupTrigger;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Collectible")
	TObjectPtr<UPointLightComponent> GlowLight;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Collectible")
	bool bIsTrialShrine = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Collectible")
	FText ShrinePrompt = FText::FromString(TEXT("[E] Activate Trial Shrine (Heal & Reset Wave)"));

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Collectible")
	bool bCollected = false;

protected:
	FVector BaseVisualLocation = FVector::ZeroVector;
	float BobTime = 0.0f;

	UFUNCTION()
	void HandleBeginOverlap(
		UPrimitiveComponent* OverlappedComp,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);

	UFUNCTION()
	void HandleEndOverlap(
		UPrimitiveComponent* OverlappedComp,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex);
};
