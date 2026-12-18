#include "AdaptiveMusicSubsystem.h"
#include "Components/AudioComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Quartz/AudioMixerClockHandle.h"
#include "Quartz/QuartzSubsystem.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Sound/SoundBase.h"

void UAdaptiveMusicSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LoadAudioManifest();
}

void UAdaptiveMusicSubsystem::Deinitialize()
{
	StopMusicSession();
	Super::Deinitialize();
}

EAdaptiveMusicState UAdaptiveMusicSubsystem::ParseStateName(const FString& StateStr)
{
	if (StateStr.Equals(TEXT("Exploration"), ESearchCase::IgnoreCase)) return EAdaptiveMusicState::Exploration;
	if (StateStr.Equals(TEXT("Tension"), ESearchCase::IgnoreCase)) return EAdaptiveMusicState::Tension;
	if (StateStr.Equals(TEXT("Combat"), ESearchCase::IgnoreCase)) return EAdaptiveMusicState::Combat;
	if (StateStr.Equals(TEXT("Boss"), ESearchCase::IgnoreCase)) return EAdaptiveMusicState::Boss;
	return EAdaptiveMusicState::Silent;
}

bool UAdaptiveMusicSubsystem::LoadAudioManifest(const FString& RelativeManifestPath)
{
	const FString FullPath = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / RelativeManifestPath);
	FString JsonStr;
	if (!FFileHelper::LoadFileToString(JsonStr, *FullPath))
	{
		UE_LOG(LogTemp, Warning, TEXT("[AdaptiveMusic] Could not read manifest at %s"), *FullPath);
		return false;
	}

	TSharedPtr<FJsonObject> RootObj;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonStr);
	if (!FJsonSerializer::Deserialize(Reader, RootObj) || !RootObj.IsValid())
	{
		UE_LOG(LogTemp, Error, TEXT("[AdaptiveMusic] Failed to parse JSON manifest: %s"), *FullPath);
		return false;
	}

	LoadedTracks.Reset();
	const TArray<TSharedPtr<FJsonValue>>* TracksArray = nullptr;
	if (!RootObj->TryGetArrayField(TEXT("tracks"), TracksArray))
	{
		return false;
	}

	for (const TSharedPtr<FJsonValue>& TrackVal : *TracksArray)
	{
		const TSharedPtr<FJsonObject> TrackObj = TrackVal->AsObject();
		if (!TrackObj.IsValid())
		{
			continue;
		}

		FMusicTrackEntry Entry;
		TrackObj->TryGetStringField(TEXT("track_id"), Entry.TrackId);
		FString StateName;
		TrackObj->TryGetStringField(TEXT("state"), StateName);
		Entry.State = ParseStateName(StateName);
		TrackObj->TryGetNumberField(TEXT("bpm"), Entry.BPM);
		TrackObj->TryGetNumberField(TEXT("time_sig_num"), Entry.TimeSignatureNumerator);
		TrackObj->TryGetNumberField(TEXT("time_sig_den"), Entry.TimeSignatureDenominator);
		TrackObj->TryGetStringField(TEXT("key"), Entry.MusicalKey);
		TrackObj->TryGetNumberField(TEXT("loop_start_bar"), Entry.LoopStartBar);
		TrackObj->TryGetNumberField(TEXT("loop_end_bar"), Entry.LoopEndBar);
		TrackObj->TryGetNumberField(TEXT("pickup_beats"), Entry.PickupBeats);
		TrackObj->TryGetStringField(TEXT("transition_quantization"), Entry.TransitionQuantization);
		TrackObj->TryGetStringField(TEXT("master_backup_ref"), Entry.MasterBackupRef);

		const TArray<TSharedPtr<FJsonValue>>* StemsArray = nullptr;
		if (TrackObj->TryGetArrayField(TEXT("stems"), StemsArray))
		{
			for (const TSharedPtr<FJsonValue>& StemVal : *StemsArray)
			{
				const TSharedPtr<FJsonObject> StemObj = StemVal->AsObject();
				if (!StemObj.IsValid())
				{
					continue;
				}
				FMusicStemLayer Layer;
				StemObj->TryGetStringField(TEXT("role"), Layer.StemRole);
				StemObj->TryGetStringField(TEXT("wav_path"), Layer.RelativeWavPath);
				StemObj->TryGetNumberField(TEXT("min_intensity"), Layer.MinIntensity);
				StemObj->TryGetNumberField(TEXT("max_intensity"), Layer.MaxIntensity);
				StemObj->TryGetNumberField(TEXT("fade_beats"), Layer.FadeBeats);
				Entry.Stems.Add(Layer);
			}
		}

		LoadedTracks.Add(Entry);
	}

	return LoadedTracks.Num() > 0;
}

bool UAdaptiveMusicSubsystem::StartMusicSession(USoundBase* MasterMetaSoundSource, EAdaptiveMusicState InitialState)
{
	UWorld* World = GetWorld();
	if (!World || !MasterMetaSoundSource)
	{
		return false;
	}

	StopMusicSession();

	UQuartzSubsystem* Quartz = UQuartzSubsystem::Get(World);
	if (!Quartz)
	{
		return false;
	}

	const FMusicTrackEntry* Track = FindTrackForState(InitialState);
	CurrentBPM = Track ? Track->BPM : 128.0f;

	FQuartzClockSettings ClockSettings;
	ClockSettings.TimeSignature.NumBeats = Track ? Track->TimeSignatureNumerator : 4;
	ClockSettings.TimeSignature.BeatType = EQuartzTimeSignatureQuantization::QuarterNote;

	MasterClock = Quartz->CreateNewClock(World, TEXT("CrimsonZeroMasterClock"), ClockSettings, true);
	if (!MasterClock)
	{
		return false;
	}

	UQuartzClockHandle* ClockHandlePtr = MasterClock.Get();
	MasterClock->SetBeatsPerMinute(World, FQuartzQuantizationBoundary(), FOnQuartzCommandEventBP(), ClockHandlePtr, CurrentBPM);

	FOnQuartzMetronomeEventBP MetronomeDelegate;
	MetronomeDelegate.BindUFunction(this, FName("HandleQuartzQuantization"));
	MasterClock->SubscribeToQuantizationEvent(World, EQuartzCommandQuantization::Beat, MetronomeDelegate, ClockHandlePtr);
	MasterClock->SubscribeToQuantizationEvent(World, EQuartzCommandQuantization::Bar, MetronomeDelegate, ClockHandlePtr);
	MasterClock->SubscribeToQuantizationEvent(World, EQuartzCommandQuantization::EighthNote, MetronomeDelegate, ClockHandlePtr);

	MusicAudioComponent = UGameplayStatics::SpawnSound2D(World, MasterMetaSoundSource, 1.0f, 1.0f, 0.0f, nullptr, true, false);
	if (MusicAudioComponent)
	{
		FQuartzQuantizationBoundary StartBoundary(EQuartzCommandQuantization::Bar, 1.0f, EQuarztQuantizationReference::BarRelative);
		MusicAudioComponent->PlayQuantized(World, ClockHandlePtr, StartBoundary, FOnQuartzCommandEventBP());
	}

	LastBeatWorldTimeSeconds = World->GetTimeSeconds();
	ApplyStateToMetaSound(InitialState);
	MasterClock->StartClock(World, ClockHandlePtr);
	return true;
}

void UAdaptiveMusicSubsystem::StopMusicSession()
{
	if (MusicAudioComponent)
	{
		MusicAudioComponent->Stop();
		MusicAudioComponent = nullptr;
	}
	if (UWorld* World = GetWorld())
	{
		if (MasterClock)
		{
			UQuartzClockHandle* ClockHandlePtr = MasterClock.Get();
			MasterClock->StopClock(World, true, ClockHandlePtr);
		}
	}
	MasterClock = nullptr;
	CurrentState = EAdaptiveMusicState::Silent;
	bHasPendingStateSwap = false;
}

void UAdaptiveMusicSubsystem::RequestMusicState(EAdaptiveMusicState NewState, bool bQuantizeToBar)
{
	if (NewState == CurrentState)
	{
		bHasPendingStateSwap = false;
		return;
	}

	if (bQuantizeToBar && MasterClock)
	{
		PendingState = NewState;
		bHasPendingStateSwap = true;
	}
	else
	{
		ApplyStateToMetaSound(NewState);
	}
}

void UAdaptiveMusicSubsystem::SetCombatIntensity(float NormalizedIntensity)
{
	CombatIntensity = FMath::Clamp(NormalizedIntensity, 0.0f, 1.0f);
	UpdateStemGainsOnMetaSound();
}

FBeatTimingResult UAdaptiveMusicSubsystem::EvaluateBeatHit(float PerfectWindowMs, float GoodWindowMs) const
{
	FBeatTimingResult Result;
	Result.BarIndex = CurrentBarIndex;
	Result.BeatIndex = CurrentBeatIndex;

	const UWorld* World = GetWorld();
	if (!World || CurrentBPM <= KINDA_SMALL_NUMBER)
	{
		return Result;
	}

	const double BeatDur = 60.0 / static_cast<double>(CurrentBPM);
	const double Elapsed = (World->GetTimeSeconds() - LastBeatWorldTimeSeconds) - (static_cast<double>(AudioLatencyOffsetMs) * 0.001);
	const double Phase = FMath::Fmod(FMath::Max(0.0, Elapsed), BeatDur) / BeatDur;
	Result.NormalizedBeatPhase = static_cast<float>(Phase);

	const double DistToPrevBeatMs = Phase * BeatDur * 1000.0;
	const double DistToNextBeatMs = (1.0 - Phase) * BeatDur * 1000.0;
	const double SignedMs = (DistToPrevBeatMs <= DistToNextBeatMs) ? DistToPrevBeatMs : -DistToNextBeatMs;
	Result.SignedOffsetMs = static_cast<float>(SignedMs);

	const float AbsMs = FMath::Abs(Result.SignedOffsetMs);
	if (AbsMs <= PerfectWindowMs)
	{
		Result.Grade = EMusicBeatGrade::Perfect;
	}
	else if (AbsMs <= GoodWindowMs)
	{
		Result.Grade = EMusicBeatGrade::Good;
	}
	else
	{
		Result.Grade = EMusicBeatGrade::Miss;
	}
	return Result;
}

void UAdaptiveMusicSubsystem::HandleQuartzQuantization(FName ClockName, EQuartzCommandQuantization QuantizationType, int32 NumBars, int32 Beat, float BeatFraction)
{
	UWorld* World = GetWorld();
	if (QuantizationType == EQuartzCommandQuantization::Bar)
	{
		CurrentBarIndex = NumBars;
		if (bHasPendingStateSwap)
		{
			bHasPendingStateSwap = false;
			ApplyStateToMetaSound(PendingState);
		}
		OnBar.Broadcast(CurrentBarIndex, Beat);
	}
	else if (QuantizationType == EQuartzCommandQuantization::Beat)
	{
		CurrentBarIndex = NumBars;
		CurrentBeatIndex = Beat;
		if (World)
		{
			LastBeatWorldTimeSeconds = World->GetTimeSeconds();
		}
		OnBeat.Broadcast(CurrentBarIndex, CurrentBeatIndex);
	}
	else if (QuantizationType == EQuartzCommandQuantization::EighthNote)
	{
		const int32 EighthIdx = (Beat * 2) + (BeatFraction >= 0.45f ? 1 : 0);
		OnEighthNote.Broadcast(NumBars, EighthIdx);
	}
}

const FMusicTrackEntry* UAdaptiveMusicSubsystem::FindTrackForState(EAdaptiveMusicState State) const
{
	for (const FMusicTrackEntry& Entry : LoadedTracks)
	{
		if (Entry.State == State)
		{
			return &Entry;
		}
	}
	return nullptr;
}

void UAdaptiveMusicSubsystem::ApplyStateToMetaSound(EAdaptiveMusicState State)
{
	const EAdaptiveMusicState OldState = CurrentState;
	CurrentState = State;

	if (const FMusicTrackEntry* Track = FindTrackForState(State))
	{
		CurrentBPM = Track->BPM;
		if (MasterClock && GetWorld())
		{
			UQuartzClockHandle* ClockHandlePtr = MasterClock.Get();
			MasterClock->SetBeatsPerMinute(GetWorld(), FQuartzQuantizationBoundary(), FOnQuartzCommandEventBP(), ClockHandlePtr, CurrentBPM);
		}
	}

	if (MusicAudioComponent)
	{
		MusicAudioComponent->SetIntParameter(FName("StateIndex"), static_cast<int32>(State));
		MusicAudioComponent->SetFloatParameter(FName("CombatIntensity"), CombatIntensity);
		MusicAudioComponent->SetTriggerParameter(FName("Trigger_StateSwap"));
	}

	UpdateStemGainsOnMetaSound();
	OnMusicStateChanged.Broadcast(OldState, CurrentState);
}

void UAdaptiveMusicSubsystem::UpdateStemGainsOnMetaSound()
{
	if (!MusicAudioComponent)
	{
		return;
	}

	const float BaseGain = 1.0f;
	const float DrumsGain = FMath::GetMappedRangeValueClamped(FVector2D(0.10f, 0.35f), FVector2D(0.0f, 1.0f), CombatIntensity);
	const float BassGain = FMath::GetMappedRangeValueClamped(FVector2D(0.25f, 0.60f), FVector2D(0.0f, 1.0f), CombatIntensity);
	const float LeadGain = FMath::GetMappedRangeValueClamped(FVector2D(0.60f, 0.90f), FVector2D(0.0f, 1.0f), CombatIntensity);

	MusicAudioComponent->SetFloatParameter(FName("CombatIntensity"), CombatIntensity);
	MusicAudioComponent->SetFloatParameter(FName("LayerGain_Base"), BaseGain);
	MusicAudioComponent->SetFloatParameter(FName("LayerGain_Drums"), DrumsGain);
	MusicAudioComponent->SetFloatParameter(FName("LayerGain_Bass"), BassGain);
	MusicAudioComponent->SetFloatParameter(FName("LayerGain_Lead"), LeadGain);
}
