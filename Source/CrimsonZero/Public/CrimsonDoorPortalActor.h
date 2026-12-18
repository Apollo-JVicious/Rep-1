#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CrimsonDoorPortalActor.generated.h"

class UBoxComponent;
class USceneComponent;
class UStaticMeshComponent;

/**
 * ACrimsonDoorPortalActor
 *
 * Interactive hinged door separating an interior sanctuary from an exterior
 * zone. Smoothly swings open on Interact/[E], plays a door SFX if loaded,
 * and triggers an exterior zone banner + music swell upon crossing the threshold.
 */
UCLASS()
class CRIMSONZERO_API ACrimsonDoorPortalActor : public AActor
{
	GENERATED_BODY()

public:
	ACrimsonDoorPortalActor();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Door")
	void ToggleDoor();

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Door")
	void SetDoorOpen(bool bOpen);

	UFUNCTION(BlueprintPure, Category = "CrimsonZero|Door")
	bool IsDoorOpen() const { return bIsOpen; }

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Door")
	TObjectPtr<USceneComponent> RootScene;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Door")
	TObjectPtr<UStaticMeshComponent> DoorFrameMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Door")
	TObjectPtr<USceneComponent> DoorHinge;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Door")
	TObjectPtr<UStaticMeshComponent> DoorLeafMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Door")
	TObjectPtr<UBoxComponent> InteractTrigger;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Door")
	TObjectPtr<UBoxComponent> ExteriorThresholdTrigger;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Door")
	FText PromptText = FText::FromString(TEXT("[E] Open Door"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Door")
	FString ExteriorZoneBanner = TEXT("Lumeris Academy Courtyard");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Door")
	FString ExteriorMusicTrackHint = TEXT("/Game/Audio/Music/Combat/MUS_Combat_128BPM_Dm_Base");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Door")
	float OpenAngleDeg = 98.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Door")
	float SwingInterpSpeed = 6.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Door")
	bool bIsOpen = false;

protected:
	float CurrentHingeAngle = 0.0f;
	bool bExteriorThresholdTriggered = false;

	UFUNCTION()
	void HandleInteractBeginOverlap(
		UPrimitiveComponent* OverlappedComp,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);

	UFUNCTION()
	void HandleInteractEndOverlap(
		UPrimitiveComponent* OverlappedComp,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex);

	UFUNCTION()
	void HandleExteriorThresholdBeginOverlap(
		UPrimitiveComponent* OverlappedComp,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);
};
