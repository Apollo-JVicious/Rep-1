#pragma once

#include "CoreMinimal.h"
#include "CrimsonZeroTypes.generated.h"

class AActor;

UENUM(BlueprintType)
enum class ECrimsonCombatFrequency : uint8
{
	CrimsonBass = 0 UMETA(DisplayName = "Crimson Bass"),
	CyanSynth   = 1 UMETA(DisplayName = "Cyan Synth"),
	MagentaLead = 2 UMETA(DisplayName = "Magenta Lead"),
	YellowHighs = 3 UMETA(DisplayName = "Yellow Highs")
};

UENUM(BlueprintType)
enum class ECrimsonWeaponType : uint8
{
	CrimsonSwordStandard = 0 UMETA(DisplayName = "Crimson Sword (Standard)"),
	CrimsonSwordAwakened = 1 UMETA(DisplayName = "Crimson Sword (Awakened)"),
	ZeroBoStaff          = 2 UMETA(DisplayName = "Zero Bo Staff"),
	RhythmPistol         = 3 UMETA(DisplayName = "Rhythm Pistol")
};

UENUM(BlueprintType)
enum class ECrimsonStyleRank : uint8
{
	D   = 0 UMETA(DisplayName = "D"),
	C   = 1 UMETA(DisplayName = "C"),
	B   = 2 UMETA(DisplayName = "B"),
	A   = 3 UMETA(DisplayName = "A"),
	S   = 4 UMETA(DisplayName = "S"),
	SS  = 5 UMETA(DisplayName = "SS"),
	SSS = 6 UMETA(DisplayName = "SSS")
};

UENUM(BlueprintType)
enum class ECrimsonRoomPhase : uint8
{
	Exploration = 0 UMETA(DisplayName = "Exploration"),
	Tension     = 1 UMETA(DisplayName = "Tension"),
	Combat      = 2 UMETA(DisplayName = "Combat"),
	Boss        = 3 UMETA(DisplayName = "Boss")
};

USTRUCT(BlueprintType)
struct CRIMSONZEROCORE_API FCrimsonTelegraphCue
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Telegraph")
	TObjectPtr<AActor> Instigator = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Telegraph")
	int32 TargetBeatIndex = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Telegraph")
	float LeadTimeSeconds = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrimsonZero|Telegraph")
	ECrimsonCombatFrequency AttackFrequency = ECrimsonCombatFrequency::CrimsonBass;
};
