#include "CrimsonZeroPlayerController.h"

#include "AdaptiveMusicSubsystem.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/InputComponent.h"
#include "CrimsonDoorPortalActor.h"
#include "CrimsonRhythmCombatComponent.h"
#include "CrimsonZeroCharacter.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "SCrimsonPlayHUDWidget.h"
#include "SCrimsonTitleScreenWidget.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundWave.h"
#include "Widgets/SWeakWidget.h"

void ACrimsonZeroPlayerController::BeginPlay()
{
	Super::BeginPlay();

	const FString CurrentMap = UGameplayStatics::GetCurrentLevelName(this, true);
	bIsTitleScreen = CurrentMap.Contains(TEXT("TitleScreen"), ESearchCase::IgnoreCase);

	if (bIsTitleScreen)
	{
		BlendToTitleCamera();

		FInputModeGameAndUI InputMode;
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		InputMode.SetHideCursorDuringCapture(false);
		SetInputMode(InputMode);
		bShowMouseCursor = true;

		PlayMusicTrack(TEXT("/Game/Audio/Music/Title/MUS_Title_96BPM_Am_Main"), true);
		MountTitleScreenWidget();
	}
	else
	{
		const bool bIsAriaMap = CurrentMap.Contains(TEXT("Aria"), ESearchCase::IgnoreCase);
		const ECrimsonHeroId HeroId = bIsAriaMap ? ECrimsonHeroId::Aria : ECrimsonHeroId::Zero;

		if (ACrimsonZeroCharacter* Hero = Cast<ACrimsonZeroCharacter>(GetPawn()))
		{
			Hero->ApplyHeroProfile(HeroId);
		}

		CurrentHeroLabel = bIsAriaMap ? TEXT("ARIA") : TEXT("ZERO");
		CurrentZoneLabel = bIsAriaMap
			? TEXT("Crimson Forest — Woodland Cabin")
			: TEXT("Lumeris Academy — Room 9");

		FInputModeGameOnly InputMode;
		SetInputMode(InputMode);
		bShowMouseCursor = false;
		SetControlRotation(FRotator(-8.0f, 90.0f, 0.0f));

		const FString InitialMusic = bIsAriaMap
			? TEXT("/Game/Audio/Music/Tension/MUS_Forest_104BPM_Em_Base")
			: TEXT("/Game/Audio/Music/Exploration/MUS_Exploration_96BPM_Am_Base");
		PlayMusicTrack(InitialMusic, true);
		MountPlayHUDWidget();
	}
}

void ACrimsonZeroPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnmountViewportWidget();

	if (ActiveMusicComponent)
	{
		ActiveMusicComponent->Stop();
		ActiveMusicComponent = nullptr;
	}

	Super::EndPlay(EndPlayReason);
}

void ACrimsonZeroPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	if (InputComponent)
	{
		InputComponent->BindKey(EKeys::One, IE_Pressed, this, &ACrimsonZeroPlayerController::HandleQuickStartOne);
		InputComponent->BindKey(EKeys::Two, IE_Pressed, this, &ACrimsonZeroPlayerController::HandleQuickStartTwo);
	}
}

void ACrimsonZeroPlayerController::SetActiveDoorPrompt(const FText& Prompt)
{
	ActiveDoorPrompt = Prompt;
}

void ACrimsonZeroPlayerController::NotifyExteriorZoneEntered(const FString& ZoneBanner, const FString& MusicTrackHint)
{
	if (!ZoneBanner.IsEmpty())
	{
		CurrentZoneLabel = ZoneBanner;
	}

	if (!MusicTrackHint.IsEmpty())
	{
		PlayMusicTrack(MusicTrackHint, true);
	}
}

void ACrimsonZeroPlayerController::CZ_PlayZero()
{
	UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/Maps/L_Zero_Academy")));
}

void ACrimsonZeroPlayerController::CZ_PlayAria()
{
	UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/Maps/L_Aria_Forest")));
}

void ACrimsonZeroPlayerController::CZ_Title()
{
	UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/Maps/L_TitleScreen")));
}

void ACrimsonZeroPlayerController::CZ_OpenDoor()
{
	APawn* ControlledPawn = GetPawn();
	ACrimsonDoorPortalActor* BestDoor = nullptr;
	float BestDistSq = MAX_FLT;

	for (TActorIterator<ACrimsonDoorPortalActor> It(GetWorld()); It; ++It)
	{
		ACrimsonDoorPortalActor* Door = *It;
		if (!ControlledPawn)
		{
			BestDoor = Door;
			break;
		}
		const float DistSq = FVector::DistSquared(ControlledPawn->GetActorLocation(), Door->GetActorLocation());
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			BestDoor = Door;
		}
	}

	if (BestDoor)
	{
		BestDoor->ToggleDoor();
	}
}

void ACrimsonZeroPlayerController::CZ_TeleportExterior()
{
	APawn* ControlledPawn = GetPawn();
	if (!ControlledPawn)
	{
		return;
	}

	const FString CurrentMap = UGameplayStatics::GetCurrentLevelName(this, true);
	const bool bIsAriaMap = CurrentMap.Contains(TEXT("Aria"), ESearchCase::IgnoreCase);
	const FVector Dest = bIsAriaMap
		? FVector(0.0f, 1550.0f, 105.0f)
		: FVector(0.0f, 2600.0f, -120.0f);

	ControlledPawn->SetActorLocation(Dest, false, nullptr, ETeleportType::TeleportPhysics);
	ControlledPawn->SetActorRotation(FRotator(0.0f, 90.0f, 0.0f));
	SetControlRotation(FRotator(-6.0f, 90.0f, 0.0f));
}

void ACrimsonZeroPlayerController::CZ_TeleportInterior()
{
	APawn* ControlledPawn = GetPawn();
	if (!ControlledPawn)
	{
		return;
	}

	const FVector Dest(0.0f, -30.0f, 95.0f);
	ControlledPawn->SetActorLocation(Dest, false, nullptr, ETeleportType::TeleportPhysics);
	ControlledPawn->SetActorRotation(FRotator(0.0f, 90.0f, 0.0f));
	SetControlRotation(FRotator(-8.0f, 90.0f, 0.0f));
}

void ACrimsonZeroPlayerController::CZ_ToggleMute()
{
	bIsMuted = !bIsMuted;
	if (ActiveMusicComponent)
	{
		ActiveMusicComponent->SetVolumeMultiplier(bIsMuted ? 0.0f : 1.0f);
	}
}

void ACrimsonZeroPlayerController::PlayMusicTrack(const FString& AssetPath, bool bLoop)
{
	CurrentTrackLabel = FPaths::GetBaseFilename(AssetPath);

	if (ActiveMusicComponent)
	{
		ActiveMusicComponent->Stop();
		ActiveMusicComponent = nullptr;
	}

	if (USoundBase* MusicAsset = LoadObject<USoundBase>(nullptr, *AssetPath))
	{
		if (USoundWave* Wave = Cast<USoundWave>(MusicAsset))
		{
			Wave->bLooping = bLoop;
		}
		ActiveMusicComponent = UGameplayStatics::SpawnSound2D(this, MusicAsset, bIsMuted ? 0.0f : 1.0f);
	}
}

void ACrimsonZeroPlayerController::MountTitleScreenWidget()
{
	UnmountViewportWidget();

	if (GEngine && GEngine->GameViewport)
	{
		TSharedRef<SCrimsonTitleScreenWidget> Widget = SNew(SCrimsonTitleScreenWidget)
			.OnStartZero(FSimpleDelegate::CreateUObject(this, &ACrimsonZeroPlayerController::CZ_PlayZero))
			.OnStartAria(FSimpleDelegate::CreateUObject(this, &ACrimsonZeroPlayerController::CZ_PlayAria))
			.OnToggleMute(FSimpleDelegate::CreateUObject(this, &ACrimsonZeroPlayerController::CZ_ToggleMute))
			.IsMuted(TAttribute<bool>::Create(TAttribute<bool>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetIsMuted)))
			.AudioStatusText(TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetTitleAudioStatusText)));

		ActiveViewportWidget = Widget;
		GEngine->GameViewport->AddViewportWidgetContent(SNew(SWeakWidget).PossiblyNullContent(Widget), 10);
	}
}

void ACrimsonZeroPlayerController::MountPlayHUDWidget()
{
	UnmountViewportWidget();

	if (GEngine && GEngine->GameViewport)
	{
		TSharedRef<SCrimsonPlayHUDWidget> Widget = SNew(SCrimsonPlayHUDWidget)
			.HeroAndZoneText(TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetHeroAndZoneText)))
			.StyleRankText(TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetStyleRankText)))
			.BeatIndicatorText(TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetBeatIndicatorText)))
			.TrackNameText(TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetTrackNameText)))
			.DoorPromptText(TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetDoorPromptText)))
			.DoorPromptVisibility(TAttribute<EVisibility>::Create(TAttribute<EVisibility>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetDoorPromptVisibility)));

		ActiveViewportWidget = Widget;
		GEngine->GameViewport->AddViewportWidgetContent(SNew(SWeakWidget).PossiblyNullContent(Widget), 10);
	}
}

void ACrimsonZeroPlayerController::UnmountViewportWidget()
{
	if (ActiveViewportWidget.IsValid() && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(ActiveViewportWidget.ToSharedRef());
	}
	ActiveViewportWidget.Reset();
}

void ACrimsonZeroPlayerController::BlendToTitleCamera()
{
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* Candidate = *It;
		bool bMatches = Candidate->ActorHasTag(FName(TEXT("TitleCamera")))
			|| Candidate->GetName().Contains(TEXT("TitleCamera"), ESearchCase::IgnoreCase);
#if WITH_EDITOR
		bMatches = bMatches || Candidate->GetActorLabel().Contains(TEXT("TitleCamera"), ESearchCase::IgnoreCase);
#endif
		if (bMatches)
		{
			SetViewTargetWithBlend(Candidate, 0.0f);
			return;
		}
	}
}

void ACrimsonZeroPlayerController::HandleQuickStartOne()
{
	if (bIsTitleScreen)
	{
		CZ_PlayZero();
	}
}

void ACrimsonZeroPlayerController::HandleQuickStartTwo()
{
	if (bIsTitleScreen)
	{
		CZ_PlayAria();
	}
}

FText ACrimsonZeroPlayerController::GetTitleAudioStatusText() const
{
	if (bIsMuted)
	{
		return FText::FromString(TEXT("Audio: Muted"));
	}
	return FText::FromString(FString::Printf(TEXT("Audio: Active (%s)"), *CurrentTrackLabel));
}

FText ACrimsonZeroPlayerController::GetHeroAndZoneText() const
{
	return FText::FromString(FString::Printf(TEXT("%s  —  %s"), *CurrentHeroLabel, *CurrentZoneLabel));
}

FText ACrimsonZeroPlayerController::GetStyleRankText() const
{
	if (const ACrimsonZeroCharacter* Hero = Cast<ACrimsonZeroCharacter>(GetPawn()))
	{
		if (const UCrimsonRhythmCombatComponent* Combat = Hero->RhythmCombatComponent)
		{
			const UEnum* RankEnum = StaticEnum<ECrimsonStyleRank>();
			const FString RankName = RankEnum
				? RankEnum->GetNameStringByValue(static_cast<int64>(Combat->GetStyleRank()))
				: TEXT("D");
			return FText::FromString(FString::Printf(
				TEXT("RANK %s  |  %d PTS  |  %dx"),
				*RankName,
				FMath::RoundToInt(Combat->GetStylePoints()),
				Combat->GetComboCount()));
		}
	}
	return FText::FromString(TEXT("RANK D  |  0 PTS"));
}

FText ACrimsonZeroPlayerController::GetBeatIndicatorText() const
{
	if (const UWorld* World = GetWorld())
	{
		if (const UGameInstance* GI = World->GetGameInstance())
		{
			if (const UAdaptiveMusicSubsystem* Music = GI->GetSubsystem<UAdaptiveMusicSubsystem>())
			{
				return FText::FromString(FString::Printf(TEXT("BPM: %.0f  |  Intensity: %.0f%%"),
					Music->GetCurrentBPM(),
					Music->GetCombatIntensity() * 100.0f));
			}
		}
	}
	return FText::FromString(TEXT("BPM: 96"));
}

FText ACrimsonZeroPlayerController::GetTrackNameText() const
{
	return FText::FromString(FString::Printf(TEXT("Track: %s%s"),
		*CurrentTrackLabel,
		bIsMuted ? TEXT(" [MUTED]") : TEXT("")));
}

EVisibility ACrimsonZeroPlayerController::GetDoorPromptVisibility() const
{
	return ActiveDoorPrompt.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible;
}
