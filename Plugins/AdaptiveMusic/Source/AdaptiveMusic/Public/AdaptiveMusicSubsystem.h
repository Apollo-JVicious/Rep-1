#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Sound/QuartzQuantizationUtilities.h"
#include "AdaptiveMusicTypes.h"
#include "AdaptiveMusicSubsystem.generated.h"

class UAudioComponent;
class UQuartzClockHandle;
class USoundBase;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMusicBeatEvent, int32, BarIndex, int32, BeatIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMusicEighthNoteEvent, int32, BarIndex, int32, EighthIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMusicStateChanged, EAdaptiveMusicState, OldState, EAdaptiveMusicState, NewState);

/**
 * UAdaptiveMusicSubsystem
 *
 * Owns the master Quartz clock (CrimsonZeroMasterClock), loads Flow Music
 * track metadata from Content/Audio/audio_manifest.json, drives MetaSound
 * stem/state parameters, and exposes beat-window hit grading to combat.
 */
UCLASS()
class ADAPTIVEMUSIC_API UAdaptiveMusicSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintCallable, Category = "AdaptiveMusic|Manifest")
	bool LoadAudioManifest(const FString& RelativeManifestPath = TEXT("Content/Audio/audio_manifest.json"));

	UFUNCTION(BlueprintCallable, Category = "AdaptiveMusic|Clock")
	bool StartMusicSession(USoundBase* MasterMetaSoundSource, EAdaptiveMusicState InitialState = EAdaptiveMusicState::Exploration);

	UFUNCTION(BlueprintCallable, Category = "AdaptiveMusic|Clock")
	void StopMusicSession();

	UFUNCTION(BlueprintCallable, Category = "AdaptiveMusic|State")
	void RequestMusicState(EAdaptiveMusicState NewState, bool bQuantizeToBar = true);

	UFUNCTION(BlueprintCallable, Category = "AdaptiveMusic|State")
	void SetCombatIntensity(float NormalizedIntensity);

	UFUNCTION(BlueprintCallable, Category = "AdaptiveMusic|Timing")
	FBeatTimingResult EvaluateBeatHit(float PerfectWindowMs = 65.0f, float GoodWindowMs = 135.0f) const;

	UFUNCTION(BlueprintPure, Category = "AdaptiveMusic|Timing")
	float GetCurrentBPM() const { return CurrentBPM; }

	UFUNCTION(BlueprintPure, Category = "AdaptiveMusic|Timing")
	float GetBeatDurationSeconds() const { return CurrentBPM > KINDA_SMALL_NUMBER ? 60.0f / CurrentBPM : 0.5f; }

	UFUNCTION(BlueprintPure, Category = "AdaptiveMusic|State")
	EAdaptiveMusicState GetCurrentState() const { return CurrentState; }

	UFUNCTION(BlueprintPure, Category = "AdaptiveMusic|State")
	float GetCombatIntensity() const { return CombatIntensity; }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AdaptiveMusic|Timing")
	float AudioLatencyOffsetMs = 0.0f;

	UPROPERTY(BlueprintAssignable, Category = "AdaptiveMusic|Events")
	FOnMusicBeatEvent OnBeat;

	UPROPERTY(BlueprintAssignable, Category = "AdaptiveMusic|Events")
	FOnMusicBeatEvent OnBar;

	UPROPERTY(BlueprintAssignable, Category = "AdaptiveMusic|Events")
	FOnMusicEighthNoteEvent OnEighthNote;

	UPROPERTY(BlueprintAssignable, Category = "AdaptiveMusic|Events")
	FOnMusicStateChanged OnMusicStateChanged;

protected:
	UPROPERTY(Transient)
	TObjectPtr<UQuartzClockHandle> MasterClock;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> MusicAudioComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AdaptiveMusic|Manifest")
	TArray<FMusicTrackEntry> LoadedTracks;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AdaptiveMusic|State")
	EAdaptiveMusicState CurrentState = EAdaptiveMusicState::Silent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AdaptiveMusic|State")
	EAdaptiveMusicState PendingState = EAdaptiveMusicState::Silent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AdaptiveMusic|State")
	float CombatIntensity = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AdaptiveMusic|Timing")
	float CurrentBPM = 128.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AdaptiveMusic|Timing")
	int32 CurrentBarIndex = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AdaptiveMusic|Timing")
	int32 CurrentBeatIndex = 0;

	double LastBeatWorldTimeSeconds = 0.0;
	bool bHasPendingStateSwap = false;

	UFUNCTION()
	void HandleQuartzQuantization(FName ClockName, EQuartzCommandQuantization QuantizationType, int32 NumBars, int32 Beat, float BeatFraction);

	const FMusicTrackEntry* FindTrackForState(EAdaptiveMusicState State) const;
	void ApplyStateToMetaSound(EAdaptiveMusicState State);
	void UpdateStemGainsOnMetaSound();
	static EAdaptiveMusicState ParseStateName(const FString& StateStr);
};
