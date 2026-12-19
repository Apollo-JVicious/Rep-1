#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CrimsonLoreActor.generated.h"

class ACrimsonZeroCharacter;
class UPointLightComponent;
class USceneComponent;
class USphereComponent;
class UStaticMeshComponent;

/**
 * ACrimsonLoreActor
 *
 * Interactive Lore Pedestal or Fast-Travel Waystone Portal.
 * Overlapping sets NearbyLore on ACrimsonZeroCharacter and shows InteractPrompt.
 */
UCLASS()
class CRIMSONZERO_API ACrimsonLoreActor : public AActor
{
	GENERATED_BODY()

public:
	ACrimsonLoreActor();

	virtual void BeginPlay() override;

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Lore")
	void Interact(ACrimsonZeroCharacter* Interactor);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Lore")
	TObjectPtr<USceneComponent> RootScene;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Lore")
	TObjectPtr<UStaticMeshComponent> PedestalMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Lore")
	TObjectPtr<USphereComponent> TriggerSphere;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Lore")
	TObjectPtr<UPointLightComponent> BeaconLight;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Lore")
	FName LoreId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Lore")
	FText LoreTitle = FText::FromString(TEXT("Academy Archive"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Lore")
	FText LoreBody = FText::FromString(TEXT("Resonance binds every blade to the rhythm of the world."));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Lore")
	bool bIsFastTravelPortal = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Lore")
	FString TargetMapPath;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Lore")
	FText InteractPrompt = FText::FromString(TEXT("[E] Read Lore"));

protected:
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
