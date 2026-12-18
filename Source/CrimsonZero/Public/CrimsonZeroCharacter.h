#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "CrimsonZeroCharacter.generated.h"

class ACrimsonCollectibleActor;
class ACrimsonDoorPortalActor;
class UAnimSequence;
class UCameraComponent;
class UCrimsonRhythmCombatComponent;
class UDitherOcclusionComponent;
class UHairPhysicsComponent;
class USpringArmComponent;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class ECrimsonHeroId : uint8
{
	Zero = 0 UMETA(DisplayName = "Zero"),
	Aria = 1 UMETA(DisplayName = "Aria")
};

/**
 * ACrimsonZeroCharacter
 *
 * Playable third-person character supporting Zero and Aria profiles,
 * DitherOcclusion interior wall cutaway, StrandFluid HairPhysics,
 * 3-move RhythmCombat (Light Strike, Heavy Crimson Cleave, Rhythm Dash),
 * Health/Resonance resources, and speed-driven Walk/Run animation playback.
 */
UCLASS()
class CRIMSONZERO_API ACrimsonZeroCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ACrimsonZeroCharacter();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Hero")
	void ApplyHeroProfile(ECrimsonHeroId Hero);

	UFUNCTION(BlueprintPure, Category = "CrimsonZero|Hero")
	ECrimsonHeroId GetCurrentHero() const { return CurrentHero; }

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Combat")
	void TakeCombatDamage(float Amount);

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Combat")
	void AddResources(float HP, float Resonance);

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Combat")
	void PerformLightStrike();

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Combat")
	void PerformHeavyCleave();

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Combat")
	void PerformRhythmDash();

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Interaction")
	void SetNearbyDoor(ACrimsonDoorPortalActor* Door);

	UFUNCTION(BlueprintPure, Category = "CrimsonZero|Interaction")
	ACrimsonDoorPortalActor* GetNearbyDoor() const { return NearbyDoor.Get(); }

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Interaction")
	void SetNearbyShrine(ACrimsonCollectibleActor* Shrine);

	UFUNCTION(BlueprintPure, Category = "CrimsonZero|Interaction")
	ACrimsonCollectibleActor* GetNearbyShrine() const { return NearbyShrine.Get(); }

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Camera")
	TObjectPtr<UCameraComponent> FollowCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Rendering")
	TObjectPtr<UDitherOcclusionComponent> DitherOcclusionComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Combat")
	TObjectPtr<UCrimsonRhythmCombatComponent> RhythmCombatComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Physics")
	TObjectPtr<UHairPhysicsComponent> HairPhysicsComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Attachments")
	TObjectPtr<UStaticMeshComponent> HairAttachmentMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Attachments")
	TObjectPtr<UStaticMeshComponent> WeaponAttachmentMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Attachments")
	bool bUseExternalHairMesh = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Movement")
	float WalkMaxSpeed = 320.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Movement")
	float SprintMaxSpeed = 580.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Movement")
	float RunAnimThresholdCmS = 380.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Stats")
	float MaxHealth = 100.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Stats")
	float CurrentHealth = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Stats")
	float MaxResonance = 100.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Stats")
	float CurrentResonance = 50.0f;

protected:
	enum class ELocomotionAnimState : uint8
	{
		Idle,
		Walk,
		Run
	};

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Hero")
	ECrimsonHeroId CurrentHero = ECrimsonHeroId::Zero;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> WalkAnim;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> RunAnim;

	TWeakObjectPtr<ACrimsonDoorPortalActor> NearbyDoor;
	TWeakObjectPtr<ACrimsonCollectibleActor> NearbyShrine;
	ELocomotionAnimState CurrentAnimState = ELocomotionAnimState::Idle;

	float WeaponSwingTimer = 0.0f;
	float WeaponSwingDuration = 0.28f;
	bool bHeavySwing = false;

	float HeavyAttackCooldown = 0.0f;
	float DashCooldown = 0.0f;
	float DashRemaining = 0.0f;
	FVector DashDirection = FVector::ZeroVector;
	float TimeSinceLastCombat = 5.0f;

	void MoveForward(float Value);
	void MoveRight(float Value);
	void Turn(float Value);
	void LookUp(float Value);
	void StartSprint();
	void StopSprint();
	void HandleInteract();
	void HandleAttack();
	void HandleHeavyAttack();
	void HandleDash();
	void HandleSwitchWorld();
	void HandleReturnTitle();

	void UpdateLocomotionAnimation();
};
