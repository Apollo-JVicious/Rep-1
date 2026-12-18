#include "CrimsonRhythmCombatComponent.h"

#include "AdaptiveMusicSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HairPhysicsComponent.h"

UCrimsonRhythmCombatComponent::UCrimsonRhythmCombatComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UCrimsonRhythmCombatComponent::BeginPlay()
{
	Super::BeginPlay();

	if (AActor* Owner = GetOwner())
	{
		CachedHairPhysics = Owner->FindComponentByClass<UHairPhysicsComponent>();
	}

	if (UWorld* World = GetWorld())
	{
		if (UGameInstance* GameInstance = World->GetGameInstance())
		{
			CachedMusicSubsystem = GameInstance->GetSubsystem<UAdaptiveMusicSubsystem>();
			if (CachedMusicSubsystem)
			{
				CachedMusicSubsystem->OnBeat.AddDynamic(this, &UCrimsonRhythmCombatComponent::HandleMusicBeat);
				UpdateStyleRankAndIntensity();
			}
		}
	}
}

void UCrimsonRhythmCombatComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (CachedMusicSubsystem)
	{
		CachedMusicSubsystem->OnBeat.RemoveDynamic(this, &UCrimsonRhythmCombatComponent::HandleMusicBeat);
		CachedMusicSubsystem = nullptr;
	}

	CachedHairPhysics = nullptr;
	ActiveTelegraphCues.Empty();

	Super::EndPlay(EndPlayReason);
}

void UCrimsonRhythmCombatComponent::TickComponent(
	float DeltaTime,
	ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (StylePoints > 0.0f && StyleDecayPerSecond > 0.0f)
	{
		StylePoints = FMath::Max(0.0f, StylePoints - StyleDecayPerSecond * DeltaTime);
		if (StylePoints <= KINDA_SMALL_NUMBER)
		{
			ComboCount = 0;
		}
		UpdateStyleRankAndIntensity();
	}

	if (ManaPulseRemaining > 0.0f)
	{
		ManaPulseRemaining = FMath::Max(0.0f, ManaPulseRemaining - DeltaTime);
		const float Alpha = (ManaPulseDuration > KINDA_SMALL_NUMBER)
			? (ManaPulseRemaining / ManaPulseDuration)
			: 0.0f;

		if (CachedHairPhysics)
		{
			CachedHairPhysics->SetManaCancellationDamping(ManaPulsePeakDamping * Alpha);
		}
	}

	for (int32 Index = ActiveTelegraphCues.Num() - 1; Index >= 0; --Index)
	{
		ActiveTelegraphCues[Index].LeadTimeSeconds -= DeltaTime;
		if (ActiveTelegraphCues[Index].LeadTimeSeconds <= 0.0f)
		{
			ActiveTelegraphCues.RemoveAtSwap(Index);
		}
	}
}

FBeatTimingResult UCrimsonRhythmCombatComponent::EvaluateBeatHit(
	ECrimsonCombatFrequency AttackFrequency,
	float PerfectWindowMs,
	float GoodWindowMs)
{
	FBeatTimingResult TimingResult;
	if (CachedMusicSubsystem)
	{
		TimingResult = CachedMusicSubsystem->EvaluateBeatHit(PerfectWindowMs, GoodWindowMs);
	}

	const float ComboBonusMultiplier = 1.0f + FMath::Min(0.5f, static_cast<float>(ComboCount) * 0.05f);

	switch (TimingResult.Grade)
	{
	case EMusicBeatGrade::Perfect:
		++ComboCount;
		AddStylePoints(PerfectBeatPoints * ComboBonusMultiplier);
		break;

	case EMusicBeatGrade::Good:
		++ComboCount;
		AddStylePoints(GoodBeatPoints * ComboBonusMultiplier);
		break;

	case EMusicBeatGrade::Miss:
	default:
		ComboCount = 0;
		AddStylePoints(-MissBeatPenalty);
		break;
	}

	OnBeatHitEvaluated.Broadcast(TimingResult, AttackFrequency);
	return TimingResult;
}

void UCrimsonRhythmCombatComponent::AddStylePoints(float DeltaPoints)
{
	StylePoints = FMath::Max(0.0f, StylePoints + DeltaPoints);
	UpdateStyleRankAndIntensity();
}

void UCrimsonRhythmCombatComponent::ResetStyle()
{
	StylePoints = 0.0f;
	ComboCount = 0;
	UpdateStyleRankAndIntensity();
}

float UCrimsonRhythmCombatComponent::GetNormalizedCombatIntensity() const
{
	if (MaxStylePointsForIntensity <= KINDA_SMALL_NUMBER)
	{
		return 0.0f;
	}
	return FMath::Clamp(StylePoints / MaxStylePointsForIntensity, 0.0f, 1.0f);
}

ECrimsonWeaponType UCrimsonRhythmCombatComponent::CycleWeapon(bool bForward)
{
	constexpr int32 NumWeapons = 4;
	const int32 CurrentIndex = static_cast<int32>(CurrentWeapon);
	const int32 Step = bForward ? 1 : -1;
	const int32 NextIndex = (CurrentIndex + Step + NumWeapons) % NumWeapons;

	const ECrimsonWeaponType NextWeapon = static_cast<ECrimsonWeaponType>(NextIndex);
	SetWeapon(NextWeapon);
	return CurrentWeapon;
}

void UCrimsonRhythmCombatComponent::SetWeapon(ECrimsonWeaponType NewWeapon)
{
	if (CurrentWeapon == NewWeapon)
	{
		return;
	}

	const ECrimsonWeaponType OldWeapon = CurrentWeapon;
	CurrentWeapon = NewWeapon;
	OnWeaponChanged.Broadcast(OldWeapon, CurrentWeapon);
}

void UCrimsonRhythmCombatComponent::SetCombatFrequency(ECrimsonCombatFrequency NewFrequency)
{
	ActiveFrequency = NewFrequency;
}

void UCrimsonRhythmCombatComponent::FireTelegraphCue(const FCrimsonTelegraphCue& Cue)
{
	ActiveTelegraphCues.Add(Cue);
	OnTelegraphCueFired.Broadcast(Cue);
}

void UCrimsonRhythmCombatComponent::TriggerTelegraphCue(
	AActor* InstigatorActor,
	int32 TargetBeatIndex,
	ECrimsonCombatFrequency AttackFrequency,
	float LeadTimeSeconds)
{
	FCrimsonTelegraphCue Cue;
	Cue.Instigator = InstigatorActor;
	Cue.TargetBeatIndex = TargetBeatIndex;
	Cue.LeadTimeSeconds = FMath::Max(0.0f, LeadTimeSeconds);
	Cue.AttackFrequency = AttackFrequency;

	FireTelegraphCue(Cue);
}

void UCrimsonRhythmCombatComponent::TriggerManaCancellationPulse(float DampingStrength, float DurationSeconds)
{
	ManaPulsePeakDamping = FMath::Clamp(DampingStrength, 0.0f, 1.0f);
	ManaPulseDuration = FMath::Max(0.0f, DurationSeconds);
	ManaPulseRemaining = ManaPulseDuration;

	if (CachedHairPhysics)
	{
		CachedHairPhysics->SetManaCancellationDamping(ManaPulsePeakDamping);
	}

	OnManaCancellationPulse.Broadcast(ManaPulsePeakDamping);
}

void UCrimsonRhythmCombatComponent::SetRoomPhase(ECrimsonRoomPhase NewPhase, bool bQuantizeToBar)
{
	if (CurrentRoomPhase != NewPhase)
	{
		const ECrimsonRoomPhase OldPhase = CurrentRoomPhase;
		CurrentRoomPhase = NewPhase;
		OnRoomPhaseChanged.Broadcast(OldPhase, CurrentRoomPhase);
	}

	if (CachedMusicSubsystem)
	{
		CachedMusicSubsystem->RequestMusicState(MapRoomPhaseToMusicState(NewPhase), bQuantizeToBar);
	}
}

EAdaptiveMusicState UCrimsonRhythmCombatComponent::MapRoomPhaseToMusicState(ECrimsonRoomPhase Phase)
{
	switch (Phase)
	{
	case ECrimsonRoomPhase::Exploration:
		return EAdaptiveMusicState::Exploration;
	case ECrimsonRoomPhase::Tension:
		return EAdaptiveMusicState::Tension;
	case ECrimsonRoomPhase::Combat:
		return EAdaptiveMusicState::Combat;
	case ECrimsonRoomPhase::Boss:
		return EAdaptiveMusicState::Boss;
	default:
		return EAdaptiveMusicState::Exploration;
	}
}

void UCrimsonRhythmCombatComponent::HandleMusicBeat(int32 BarIndex, int32 BeatIndex)
{
	// Keep combat intensity synchronized on every beat even if no hit occurred this frame.
	if (CachedMusicSubsystem)
	{
		CachedMusicSubsystem->SetCombatIntensity(GetNormalizedCombatIntensity());
	}
}

void UCrimsonRhythmCombatComponent::UpdateStyleRankAndIntensity()
{
	const ECrimsonStyleRank NewRank = ComputeStyleRankForPoints(StylePoints);
	if (NewRank != CurrentStyleRank)
	{
		const ECrimsonStyleRank OldRank = CurrentStyleRank;
		CurrentStyleRank = NewRank;
		OnStyleRankChanged.Broadcast(OldRank, CurrentStyleRank);
	}

	if (CachedMusicSubsystem)
	{
		CachedMusicSubsystem->SetCombatIntensity(GetNormalizedCombatIntensity());
	}
}

ECrimsonStyleRank UCrimsonRhythmCombatComponent::ComputeStyleRankForPoints(float Points)
{
	if (Points >= 1400.0f)
	{
		return ECrimsonStyleRank::SSS;
	}
	if (Points >= 1000.0f)
	{
		return ECrimsonStyleRank::SS;
	}
	if (Points >= 700.0f)
	{
		return ECrimsonStyleRank::S;
	}
	if (Points >= 450.0f)
	{
		return ECrimsonStyleRank::A;
	}
	if (Points >= 250.0f)
	{
		return ECrimsonStyleRank::B;
	}
	if (Points >= 100.0f)
	{
		return ECrimsonStyleRank::C;
	}
	return ECrimsonStyleRank::D;
}
