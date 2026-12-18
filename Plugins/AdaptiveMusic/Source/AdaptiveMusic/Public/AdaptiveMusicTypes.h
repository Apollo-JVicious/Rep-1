#pragma once

#include "CoreMinimal.h"
#include "AdaptiveMusicTypes.generated.h"

UENUM(BlueprintType)
enum class EAdaptiveMusicState : uint8
{
	Silent      = 0,
	Exploration = 1,
	Tension     = 2,
	Combat      = 3,
	Boss        = 4
};

UENUM(BlueprintType)
enum class EMusicBeatGrade : uint8
{
	Miss    = 0,
	Good    = 1,
	Perfect = 2
};

USTRUCT(BlueprintType)
struct ADAPTIVEMUSIC_API FMusicStemLayer
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AdaptiveMusic")
	FString StemRole;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AdaptiveMusic")
	FString RelativeWavPath;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AdaptiveMusic")
	float MinIntensity = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AdaptiveMusic")
	float MaxIntensity = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AdaptiveMusic")
	float FadeBeats = 2.0f;
};

USTRUCT(BlueprintType)
struct ADAPTIVEMUSIC_API FMusicTrackEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AdaptiveMusic")
	FString TrackId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AdaptiveMusic")
	EAdaptiveMusicState State = EAdaptiveMusicState::Exploration;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AdaptiveMusic")
	float BPM = 128.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AdaptiveMusic")
	int32 TimeSignatureNumerator = 4;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AdaptiveMusic")
	int32 TimeSignatureDenominator = 4;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AdaptiveMusic")
	FString MusicalKey = TEXT("Dm");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AdaptiveMusic")
	int32 LoopStartBar = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AdaptiveMusic")
	int32 LoopEndBar = 17;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AdaptiveMusic")
	float PickupBeats = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AdaptiveMusic")
	FString TransitionQuantization = TEXT("Bar");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AdaptiveMusic")
	FString MasterBackupRef;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AdaptiveMusic")
	TArray<FMusicStemLayer> Stems;
};

USTRUCT(BlueprintType)
struct ADAPTIVEMUSIC_API FBeatTimingResult
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AdaptiveMusic")
	EMusicBeatGrade Grade = EMusicBeatGrade::Miss;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AdaptiveMusic")
	float SignedOffsetMs = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AdaptiveMusic")
	int32 BeatIndex = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AdaptiveMusic")
	int32 BarIndex = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AdaptiveMusic")
	float NormalizedBeatPhase = 0.0f;
};
