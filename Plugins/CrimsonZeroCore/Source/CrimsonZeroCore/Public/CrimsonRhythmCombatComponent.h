#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AdaptiveMusicTypes.h"
#include "CrimsonZeroTypes.h"
#include "CrimsonRhythmCombatComponent.generated.h"

class UAdaptiveMusicSubsystem;
class UHairPhysicsComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCrimsonBeatHitEvaluated, const FBeatTimingResult&, TimingResult, ECrimsonCombatFrequency, Frequency);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCrimsonStyleRankChanged, ECrimsonStyleRank, OldRank, ECrimsonStyleRank, NewRank);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCrimsonWeaponChanged, ECrimsonWeaponType, OldWeapon, ECrimsonWeaponType, NewWeapon);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCrimsonTelegraphCueFired, const FCrimsonTelegraphCue&, Cue);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCrimsonManaCancellationPulse, float, DampingStrength);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCrimsonRoomPhaseChanged, ECrimsonRoomPhase, OldPhase, ECrimsonRoomPhase, NewPhase);

/**
 * UCrimsonRhythmCombatComponent
 *
 * Bridges player combat with UAdaptiveMusicSubsystem and UHairPhysicsComponent:
 * grades hits against the Quartz master clock, tracks Style Points and D->SSS
 * rank, cycles weapons and combat frequencies, dispatches Zero's 0.5s Telegraph
 * Sight cues, and drives Mana-Cancellation hair damping pulses.
 */
UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class CRIMSONZEROCORE_API UCrimsonRhythmCombatComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCrimsonRhythmCombatComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Evaluates a combat hit against UAdaptiveMusicSubsystem::EvaluateBeatHit and updates style/intensity. */
	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|RhythmCombat")
	FBeatTimingResult EvaluateBeatHit(
		ECrimsonCombatFrequency AttackFrequency,
		float PerfectWindowMs = 65.0f,
		float GoodWindowMs = 135.0f);

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Style")
	void AddStylePoints(float DeltaPoints);

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Style")
	void ResetStyle();

	UFUNCTION(BlueprintPure, Category = "CrimsonZero|Style")
	ECrimsonStyleRank GetStyleRank() const { return CurrentStyleRank; }

	UFUNCTION(BlueprintPure, Category = "CrimsonZero|Style")
	float GetStylePoints() const { return StylePoints; }

	UFUNCTION(BlueprintPure, Category = "CrimsonZero|Style")
	int32 GetComboCount() const { return ComboCount; }

	UFUNCTION(BlueprintPure, Category = "CrimsonZero|Style")
	float GetNormalizedCombatIntensity() const;

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Weapons")
	ECrimsonWeaponType CycleWeapon(bool bForward = true);

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Weapons")
	void SetWeapon(ECrimsonWeaponType NewWeapon);

	UFUNCTION(BlueprintPure, Category = "CrimsonZero|Weapons")
	ECrimsonWeaponType GetCurrentWeapon() const { return CurrentWeapon; }

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Weapons")
	void SetCombatFrequency(ECrimsonCombatFrequency NewFrequency);

	UFUNCTION(BlueprintPure, Category = "CrimsonZero|Weapons")
	ECrimsonCombatFrequency GetActiveFrequency() const { return ActiveFrequency; }

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Telegraph")
	void FireTelegraphCue(const FCrimsonTelegraphCue& Cue);

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Telegraph")
	void TriggerTelegraphCue(
		AActor* InstigatorActor,
		int32 TargetBeatIndex,
		ECrimsonCombatFrequency AttackFrequency,
		float LeadTimeSeconds = 0.5f);

	UFUNCTION(BlueprintPure, Category = "CrimsonZero|Telegraph")
	const TArray<FCrimsonTelegraphCue>& GetActiveTelegraphCues() const { return ActiveTelegraphCues; }

	/** Fires a Mana-Cancellation pulse that drives UHairPhysicsComponent::SetManaCancellationDamping and decays over DurationSeconds. */
	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|ManaCancellation")
	void TriggerManaCancellationPulse(float DampingStrength = 1.0f, float DurationSeconds = 0.65f);

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Music")
	void SetRoomPhase(ECrimsonRoomPhase NewPhase, bool bQuantizeToBar = true);

	UFUNCTION(BlueprintPure, Category = "CrimsonZero|Music")
	ECrimsonRoomPhase GetCurrentRoomPhase() const { return CurrentRoomPhase; }

	UFUNCTION(BlueprintPure, Category = "CrimsonZero|Music")
	static EAdaptiveMusicState MapRoomPhaseToMusicState(ECrimsonRoomPhase Phase);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Style", meta = (ClampMin = "0.0"))
	float PerfectBeatPoints = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Style", meta = (ClampMin = "0.0"))
	float GoodBeatPoints = 60.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Style", meta = (ClampMin = "0.0"))
	float MissBeatPenalty = 60.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Style", meta = (ClampMin = "0.0"))
	float StyleDecayPerSecond = 28.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Style", meta = (ClampMin = "1.0"))
	float MaxStylePointsForIntensity = 1400.0f;

	UPROPERTY(BlueprintAssignable, Category = "CrimsonZero|Events")
	FOnCrimsonBeatHitEvaluated OnBeatHitEvaluated;

	UPROPERTY(BlueprintAssignable, Category = "CrimsonZero|Events")
	FOnCrimsonStyleRankChanged OnStyleRankChanged;

	UPROPERTY(BlueprintAssignable, Category = "CrimsonZero|Events")
	FOnCrimsonWeaponChanged OnWeaponChanged;

	UPROPERTY(BlueprintAssignable, Category = "CrimsonZero|Events")
	FOnCrimsonTelegraphCueFired OnTelegraphCueFired;

	UPROPERTY(BlueprintAssignable, Category = "CrimsonZero|Events")
	FOnCrimsonManaCancellationPulse OnManaCancellationPulse;

	UPROPERTY(BlueprintAssignable, Category = "CrimsonZero|Events")
	FOnCrimsonRoomPhaseChanged OnRoomPhaseChanged;

protected:
	UPROPERTY(Transient)
	TObjectPtr<UAdaptiveMusicSubsystem> CachedMusicSubsystem;

	UPROPERTY(Transient)
	TObjectPtr<UHairPhysicsComponent> CachedHairPhysics;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Style")
	ECrimsonStyleRank CurrentStyleRank = ECrimsonStyleRank::D;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Style")
	float StylePoints = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Style")
	int32 ComboCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Weapons")
	ECrimsonWeaponType CurrentWeapon = ECrimsonWeaponType::CrimsonSwordStandard;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Weapons")
	ECrimsonCombatFrequency ActiveFrequency = ECrimsonCombatFrequency::CrimsonBass;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Music")
	ECrimsonRoomPhase CurrentRoomPhase = ECrimsonRoomPhase::Exploration;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrimsonZero|Telegraph")
	TArray<FCrimsonTelegraphCue> ActiveTelegraphCues;

	float ManaPulsePeakDamping = 0.0f;
	float ManaPulseDuration = 0.0f;
	float ManaPulseRemaining = 0.0f;

	UFUNCTION()
	void HandleMusicBeat(int32 BarIndex, int32 BeatIndex);

	void UpdateStyleRankAndIntensity();
	static ECrimsonStyleRank ComputeStyleRankForPoints(float Points);
};
