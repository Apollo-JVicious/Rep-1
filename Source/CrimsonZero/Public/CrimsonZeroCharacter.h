#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "CrimsonZeroCharacter.generated.h"

class ACrimsonCollectibleActor;
class ACrimsonDoorPortalActor;
class ACrimsonEnemyActor;
class ACrimsonLoreActor;
class UAnimSequence;
class UCameraComponent;
class UCrimsonRhythmCombatComponent;
class UDitherOcclusionComponent;
class UHairPhysicsComponent;
class UPointLightComponent;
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
 * Playable third-person character supporting Zero (Telegraph Sight +
 * Mana-Cancellation Counter) and Aria (Crimson Awakening), DitherOcclusion,
 * StrandFluid HairPhysics, 3-move RhythmCombat with lunge/hit-stop/camera-punch,
 * Health/Resonance, and Sanctuary respawn.
 */
UCLASS()
class CRIMSONZERO_API ACrimsonZeroCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ACrimsonZeroCharacter();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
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

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Combat")
	void DrawWeaponForCombat();

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Combat")
	void ActivateCrimsonAwakening();

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Combat")
	void DeactivateCrimsonAwakening();

	UFUNCTION(BlueprintPure, Category = "CrimsonZero|Combat")
	bool IsCrimsonAwakeningActive() const { return bCrimsonAwakeningActive; }

	UFUNCTION(BlueprintPure, Category = "CrimsonZero|Combat")
	bool IsDefeated() const { return bIsDefeated; }

	UFUNCTION(BlueprintPure, Category = "CrimsonZero|Combat")
	bool IsTelegraphSightActive() const { return bTelegraphSightActive; }

	UFUNCTION(BlueprintPure, Category = "CrimsonZero|Combat")
	int32 GetPerfectHitPercentage() const;

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Interaction")
	void SetNearbyDoor(ACrimsonDoorPortalActor* Door);

	UFUNCTION(BlueprintPure, Category = "CrimsonZero|Interaction")
	ACrimsonDoorPortalActor* GetNearbyDoor() const { return NearbyDoor.Get(); }

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Interaction")
	void SetNearbyShrine(ACrimsonCollectibleActor* Shrine);

	UFUNCTION(BlueprintPure, Category = "CrimsonZero|Interaction")
	ACrimsonCollectibleActor* GetNearbyShrine() const { return NearbyShrine.Get(); }

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Interaction")
	void SetNearbyLore(ACrimsonLoreActor* Lore);

	UFUNCTION(BlueprintPure, Category = "CrimsonZero|Interaction")
	ACrimsonLoreActor* GetNearbyLore() const { return NearbyLore.Get(); }

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Movement")
	void StartAutoWalk(float DurationSeconds = 2.5f);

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

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Attachments")
	TObjectPtr<UPointLightComponent> WeaponGlowLight;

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
	TWeakObjectPtr<ACrimsonLoreActor> NearbyLore;
	ELocomotionAnimState CurrentAnimState = ELocomotionAnimState::Idle;
	float AutoWalkRemaining = 0.0f;

	float WeaponSwingTimer = 0.0f;
	float WeaponSwingDuration = 0.28f;
	bool bHeavySwing = false;

	float HeavyAttackCooldown = 0.0f;
	float DashCooldown = 0.0f;
	float DashRemaining = 0.0f;
	FVector DashDirection = FVector::ZeroVector;
	float TimeSinceLastCombat = 5.0f;
	bool bIsSprinting = false;

	// Combat feel: hit-stop, camera punch, weapon glow flare, accuracy
	float HitStopRemaining = 0.0f;
	TArray<TWeakObjectPtr<ACrimsonEnemyActor>> HitStopEnemies;
	float CameraPunchRemaining = 0.0f;
	float WeaponGlowFlareRemaining = 0.0f;
	int32 TotalStrikes = 0;
	int32 PerfectStrikes = 0;

	// Signature abilities & defeat/respawn
	bool bWeaponDrawn = false;
	FVector BaseWeaponDrawnLocation = FVector::ZeroVector;
	FRotator BaseWeaponDrawnRotation = FRotator::ZeroRotator;

	bool bTelegraphSightActive = false;
	bool bCrimsonAwakeningActive = false;
	bool bIsDefeated = false;
	float RespawnTimerRemaining = 0.0f;

	void UpdateWeaponSocketTransform(bool bDrawn);
	void TriggerHitStop(float DurationSeconds = 0.045f);
	void TriggerCameraPunch(float DurationSeconds = 0.18f);
	void FlareWeaponGlow(const FLinearColor& Color, float Lumens, float DurationSeconds);
	void UpdateMovementSpeed();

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
	void HandleAwaken();
	void HandleSwitchWorld();
	void HandleReturnTitle();

	void UpdateLocomotionAnimation();
};
