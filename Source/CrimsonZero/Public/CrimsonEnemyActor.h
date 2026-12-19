#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CrimsonEnemyActor.generated.h"

class UPointLightComponent;
class USceneComponent;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class ECrimsonEnemyState : uint8
{
	Idle      = 0,
	Chase     = 1,
	Telegraph = 2,
	Attack    = 3,
	Staggered = 4,
	Defeated  = 5
};

/**
 * ACrimsonEnemyActor
 *
 * Rhythm-combat enemy / mini-boss with Idle hover, Chase, 0.65s Telegraph
 * warning ring + aura glow, Attack, Staggered, and Defeated/Reset states.
 */
UCLASS()
class CRIMSONZERO_API ACrimsonEnemyActor : public AActor
{
	GENERATED_BODY()

public:
	ACrimsonEnemyActor();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Enemy")
	void ApplyHit(float Damage, const FVector& KnockbackDir, bool bStagger, float StaggerDuration = 0.7f);

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Enemy")
	void ForceTelegraph();

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Enemy")
	void ResetEnemy();

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Enemy")
	void SetWaveActive(bool bActive, float SpeedMultiplier = 1.0f);

	UFUNCTION(BlueprintPure, Category = "CrimsonZero|Enemy")
	bool IsWaveActive() const { return bWaveActive; }

	UFUNCTION(BlueprintPure, Category = "CrimsonZero|Enemy")
	bool IsTelegraphing() const { return CurrentState == ECrimsonEnemyState::Telegraph; }

	UFUNCTION(BlueprintPure, Category = "CrimsonZero|Enemy")
	bool IsDefeated() const { return CurrentState == ECrimsonEnemyState::Defeated; }

	UFUNCTION(BlueprintPure, Category = "CrimsonZero|Enemy")
	bool IsEngaged() const
	{
		return CurrentState == ECrimsonEnemyState::Chase
			|| CurrentState == ECrimsonEnemyState::Telegraph
			|| CurrentState == ECrimsonEnemyState::Attack
			|| CurrentState == ECrimsonEnemyState::Staggered;
	}

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Enemy")
	TObjectPtr<USceneComponent> RootScene;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Enemy")
	TObjectPtr<UStaticMeshComponent> BodyMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Enemy")
	TObjectPtr<UStaticMeshComponent> TelegraphRingMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Enemy")
	TObjectPtr<UPointLightComponent> AuraLight;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Enemy")
	FString EnemyName = TEXT("Rift Sentinel");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Enemy")
	bool bIsBoss = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Enemy")
	float MaxHealth = 100.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Enemy")
	float CurrentHealth = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Enemy")
	float AggroRadiusCm = 1350.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Enemy")
	float AttackRangeCm = 240.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Enemy")
	float MoveSpeedCmS = 260.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Enemy")
	float AttackDamage = 15.0f;

protected:
	ECrimsonEnemyState CurrentState = ECrimsonEnemyState::Idle;
	FVector SpawnLocation = FVector::ZeroVector;
	FRotator SpawnRotation = FRotator::ZeroRotator;
	FVector BaseBodyRelativeLocation = FVector::ZeroVector;
	FVector KnockbackVelocity = FVector::ZeroVector;
	float StateTimer = 0.0f;
	float StaggerDurationCurrent = 0.7f;
	float HoverTime = 0.0f;
	float AttackCooldown = 0.0f;
	float BaseMoveSpeedCmS = 260.0f;
	bool bWaveActive = true;

	void SetState(ECrimsonEnemyState NewState);
};
