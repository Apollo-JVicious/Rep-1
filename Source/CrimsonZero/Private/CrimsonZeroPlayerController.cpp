#include "CrimsonZeroPlayerController.h"

#include "AdaptiveMusicSubsystem.h"
#include "Animation/AnimSequence.h"
#include "Animation/SkeletalMeshActor.h"
#include "Components/AudioComponent.h"
#include "Components/InputComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "CrimsonDoorPortalActor.h"
#include "CrimsonEnemyActor.h"
#include "CrimsonRhythmCombatComponent.h"
#include "CrimsonZeroCharacter.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "SCrimsonPlayHUDWidget.h"
#include "SCrimsonTitleScreenWidget.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundWave.h"
#include "TimerManager.h"
#include "Widgets/SWeakWidget.h"

void ACrimsonZeroPlayerController::BeginPlay()
{
	Super::BeginPlay();

	const FString CurrentMap = UGameplayStatics::GetCurrentLevelName(this, true);
	bIsTitleScreen = CurrentMap.Contains(TEXT("TitleScreen"), ESearchCase::IgnoreCase);

	if (bIsTitleScreen)
	{
		BlendToTitleCamera();

		UAnimSequence* ZeroWalkAnim = Cast<UAnimSequence>(StaticLoadObject(UAnimSequence::StaticClass(), nullptr, TEXT("/Game/Characters/Zero/Anim_Zero_Walk")));
		UAnimSequence* AriaWalkAnim = Cast<UAnimSequence>(StaticLoadObject(UAnimSequence::StaticClass(), nullptr, TEXT("/Game/Characters/Aria/Anim_Aria_Walk")));

		for (TActorIterator<ASkeletalMeshActor> It(GetWorld()); It; ++It)
		{
			ASkeletalMeshActor* HeroActor = *It;
			USkeletalMeshComponent* SkelComp = HeroActor->GetSkeletalMeshComponent();
			if (!SkelComp)
			{
				continue;
			}

			FString Identifier = HeroActor->GetName();
#if WITH_EDITOR
			Identifier += TEXT(" ") + HeroActor->GetActorLabel();
#endif
			UAnimSequence* TargetAnim = nullptr;
			if (Identifier.Contains(TEXT("TitleHero_Zero"), ESearchCase::IgnoreCase))
			{
				TargetAnim = ZeroWalkAnim;
			}
			else if (Identifier.Contains(TEXT("TitleHero_Aria"), ESearchCase::IgnoreCase))
			{
				TargetAnim = AriaWalkAnim;
			}

			if (TargetAnim)
			{
				SkelComp->SetAnimationMode(EAnimationMode::AnimationSingleNode);
				SkelComp->SetAnimation(TargetAnim);
				SkelComp->SetPosition(0.32f, false);
				SkelComp->SetPlayRate(0.0f);
				SkelComp->TickAnimation(0.01f, false);
				SkelComp->RefreshBoneTransforms();
			}
		}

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
		bIsAriaWorld = CurrentMap.Contains(TEXT("Aria"), ESearchCase::IgnoreCase);
		const ECrimsonHeroId HeroId = bIsAriaWorld ? ECrimsonHeroId::Aria : ECrimsonHeroId::Zero;

		if (ACrimsonZeroCharacter* Hero = Cast<ACrimsonZeroCharacter>(GetPawn()))
		{
			Hero->ApplyHeroProfile(HeroId);
		}

		CurrentHeroLabel = bIsAriaWorld ? TEXT("ARIA") : TEXT("ZERO");
		CurrentZoneLabel = bIsAriaWorld
			? TEXT("Crimson Forest — Woodland Cabin")
			: TEXT("Lumeris Academy — Room 9");

		TotalZoneEnemies = 0;
		for (TActorIterator<ACrimsonEnemyActor> It(GetWorld()); It; ++It)
		{
			++TotalZoneEnemies;
		}
		DefeatedEnemies = 0;

		FInputModeGameOnly InputMode;
		SetInputMode(InputMode);
		bShowMouseCursor = false;
		SetControlRotation(FRotator(-8.0f, 90.0f, 0.0f));

		const FString InitialMusic = bIsAriaWorld
			? TEXT("/Game/Audio/Music/Tension/MUS_Forest_104BPM_Em_Base")
			: TEXT("/Game/Audio/Music/Exploration/MUS_Exploration_96BPM_Am_Base");
		PlayMusicTrack(InitialMusic, true);
		MountPlayHUDWidget();

		GetWorldTimerManager().SetTimer(
			MusicEscalationTimerHandle,
			this,
			&ACrimsonZeroPlayerController::UpdateDynamicMusicEscalation,
			0.4f,
			true);
	}
}

void ACrimsonZeroPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		UGameplayStatics::SetGlobalTimeDilation(World, 1.0f);
	}
	GetWorldTimerManager().ClearTimer(MusicEscalationTimerHandle);
	UnmountViewportWidget();

	if (ActiveMusicComponent)
	{
		ActiveMusicComponent->Stop();
		ActiveMusicComponent = nullptr;
	}

	Super::EndPlay(EndPlayReason);
}

void ACrimsonZeroPlayerController::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	BeatPulseAccum += DeltaTime;
	if (HitPopupRemaining > 0.0f)
	{
		HitPopupRemaining = FMath::Max(0.0f, HitPopupRemaining - DeltaTime);
	}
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

void ACrimsonZeroPlayerController::NotifyShardCollected()
{
	++CollectedShards;
}

void ACrimsonZeroPlayerController::NotifyEnemyDefeated(const FString& EnemyName, bool bIsBoss)
{
	++DefeatedEnemies;
	ShowHitGradePopup(FString::Printf(TEXT("%s DEFEATED!"), *EnemyName.ToUpper()));
	if (bIsBoss)
	{
		EngagedBoss = nullptr;
	}
}

void ACrimsonZeroPlayerController::NotifyWaveReset()
{
	DefeatedEnemies = 0;
	EngagedBoss = nullptr;
}

void ACrimsonZeroPlayerController::ShowHitGradePopup(const FString& PopupText)
{
	HitPopupText = FText::FromString(PopupText);
	HitPopupRemaining = 1.4f;
}

void ACrimsonZeroPlayerController::CZ_PlayZero()
{
	UGameplayStatics::SetGlobalTimeDilation(GetWorld(), 1.0f);
	UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/Maps/L_Zero_Academy")));
}

void ACrimsonZeroPlayerController::CZ_PlayAria()
{
	UGameplayStatics::SetGlobalTimeDilation(GetWorld(), 1.0f);
	UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/Maps/L_Aria_Forest")));
}

void ACrimsonZeroPlayerController::CZ_Title()
{
	UGameplayStatics::SetGlobalTimeDilation(GetWorld(), 1.0f);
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

	const FVector Dest = bIsAriaWorld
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

void ACrimsonZeroPlayerController::CZ_DrawWeapon()
{
	if (ACrimsonZeroCharacter* Hero = Cast<ACrimsonZeroCharacter>(GetPawn()))
	{
		Hero->DrawWeaponForCombat();
	}
}

void ACrimsonZeroPlayerController::CZ_TestCombat()
{
	ACrimsonZeroCharacter* Hero = Cast<ACrimsonZeroCharacter>(GetPawn());
	if (!Hero)
	{
		return;
	}

	for (TActorIterator<ACrimsonEnemyActor> It(GetWorld()); It; ++It)
	{
		ACrimsonEnemyActor* Enemy = *It;
		if (!Enemy->bIsBoss && !Enemy->IsDefeated())
		{
			const FVector EnemyLoc = Enemy->GetActorLocation();
			const FVector Dest = EnemyLoc - FVector(0.0f, 340.0f, 0.0f);
			Hero->SetActorLocation(Dest, false, nullptr, ETeleportType::TeleportPhysics);
			const FRotator FacingRot = (EnemyLoc - Dest).GetSafeNormal2D().Rotation();
			Hero->SetActorRotation(FacingRot);
			SetControlRotation(FRotator(-6.0f, FacingRot.Yaw, 0.0f));
			Hero->PerformLightStrike();
			UpdateDynamicMusicEscalation();
			return;
		}
	}
}

void ACrimsonZeroPlayerController::CZ_TestBoss()
{
	ACrimsonZeroCharacter* Hero = Cast<ACrimsonZeroCharacter>(GetPawn());
	if (!Hero)
	{
		return;
	}

	for (TActorIterator<ACrimsonEnemyActor> It(GetWorld()); It; ++It)
	{
		ACrimsonEnemyActor* Enemy = *It;
		if (Enemy->bIsBoss && !Enemy->IsDefeated())
		{
			const FVector BossLoc = Enemy->GetActorLocation();
			const FVector Dest = BossLoc - FVector(0.0f, 480.0f, 0.0f);
			Hero->SetActorLocation(Dest, false, nullptr, ETeleportType::TeleportPhysics);
			const FRotator FacingRot = (BossLoc - Dest).GetSafeNormal2D().Rotation();
			Hero->SetActorRotation(FacingRot);
			SetControlRotation(FRotator(-6.0f, FacingRot.Yaw, 0.0f));
			EngagedBoss = Enemy;
			PlayMusicTrack(TEXT("/Game/Audio/Music/Boss/MUS_Boss_140BPM_Fsm_Base"), true);
			return;
		}
	}
}

void ACrimsonZeroPlayerController::CZ_TestAwakening()
{
	ACrimsonZeroCharacter* Hero = Cast<ACrimsonZeroCharacter>(GetPawn());
	if (!Hero)
	{
		return;
	}

	if (Hero->GetCurrentHero() != ECrimsonHeroId::Aria)
	{
		Hero->ApplyHeroProfile(ECrimsonHeroId::Aria);
	}
	Hero->AddResources(0.0f, 100.0f);
	Hero->ActivateCrimsonAwakening();
}

void ACrimsonZeroPlayerController::CZ_TestCounter()
{
	ACrimsonZeroCharacter* Hero = Cast<ACrimsonZeroCharacter>(GetPawn());
	if (!Hero)
	{
		return;
	}

	for (TActorIterator<ACrimsonEnemyActor> It(GetWorld()); It; ++It)
	{
		ACrimsonEnemyActor* Enemy = *It;
		if (!Enemy->IsDefeated())
		{
			const FVector EnemyLoc = Enemy->GetActorLocation();
			const FVector Dest = EnemyLoc - FVector(0.0f, 320.0f, 0.0f);
			Hero->SetActorLocation(Dest, false, nullptr, ETeleportType::TeleportPhysics);
			const FRotator FacingRot = (EnemyLoc - Dest).GetSafeNormal2D().Rotation();
			Hero->SetActorRotation(FacingRot);
			SetControlRotation(FRotator(-6.0f, FacingRot.Yaw, 0.0f));

			Enemy->ForceTelegraph();
			Hero->PerformHeavyCleave();
			return;
		}
	}
}

void ACrimsonZeroPlayerController::CZ_TestVictory()
{
	for (TActorIterator<ACrimsonEnemyActor> It(GetWorld()); It; ++It)
	{
		ACrimsonEnemyActor* Enemy = *It;
		if (!Enemy->IsDefeated())
		{
			Enemy->ApplyHit(9999.0f, FVector::ForwardVector, true);
		}
	}
}

void ACrimsonZeroPlayerController::CZ_TestRespawn()
{
	if (ACrimsonZeroCharacter* Hero = Cast<ACrimsonZeroCharacter>(GetPawn()))
	{
		Hero->TakeCombatDamage(9999.0f);
	}
}

void ACrimsonZeroPlayerController::PlayMusicTrack(const FString& AssetPath, bool bLoop)
{
	if (CurrentTrackPath == AssetPath && ActiveMusicComponent && ActiveMusicComponent->IsPlaying())
	{
		return;
	}

	CurrentTrackPath = AssetPath;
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

void ACrimsonZeroPlayerController::UpdateDynamicMusicEscalation()
{
	if (bIsTitleScreen)
	{
		return;
	}

	bool bAnyBossEngaged = false;
	bool bAnyEnemyEngaged = false;
	ACrimsonEnemyActor* ActiveBoss = nullptr;

	for (TActorIterator<ACrimsonEnemyActor> It(GetWorld()); It; ++It)
	{
		ACrimsonEnemyActor* Enemy = *It;
		if (Enemy->IsDefeated() || !Enemy->IsEngaged())
		{
			continue;
		}
		if (Enemy->bIsBoss)
		{
			bAnyBossEngaged = true;
			ActiveBoss = Enemy;
		}
		else
		{
			bAnyEnemyEngaged = true;
		}
	}

	EngagedBoss = ActiveBoss;

	FString DesiredTrack;
	if (bAnyBossEngaged)
	{
		DesiredTrack = TEXT("/Game/Audio/Music/Boss/MUS_Boss_140BPM_Fsm_Base");
	}
	else if (bAnyEnemyEngaged)
	{
		DesiredTrack = TEXT("/Game/Audio/Music/Combat/MUS_Combat_128BPM_Dm_Base");
	}
	else
	{
		DesiredTrack = bIsAriaWorld
			? TEXT("/Game/Audio/Music/Tension/MUS_Forest_104BPM_Em_Base")
			: TEXT("/Game/Audio/Music/Exploration/MUS_Exploration_96BPM_Am_Base");
	}

	PlayMusicTrack(DesiredTrack, true);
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
			.ProgressStatsText(TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetProgressStatsText)))
			.BossNameText(TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetBossNameText)))
			.BossHealthPercent(TAttribute<TOptional<float>>::Create(TAttribute<TOptional<float>>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetBossHealthPercent)))
			.BossBarVisibility(TAttribute<EVisibility>::Create(TAttribute<EVisibility>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetBossBarVisibility)))
			.StyleRankText(TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetStyleRankText)))
			.BeatIndicatorText(TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetBeatIndicatorText)))
			.TrackNameText(TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetTrackNameText)))
			.HealthPercent(TAttribute<TOptional<float>>::Create(TAttribute<TOptional<float>>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetPlayerHealthPercent)))
			.HealthText(TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetPlayerHealthText)))
			.ResonancePercent(TAttribute<TOptional<float>>::Create(TAttribute<TOptional<float>>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetPlayerResonancePercent)))
			.ResonanceText(TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetPlayerResonanceText)))
			.AwakeningBadgeVisibility(TAttribute<EVisibility>::Create(TAttribute<EVisibility>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetAwakeningBadgeVisibility)))
			.TelegraphBannerVisibility(TAttribute<EVisibility>::Create(TAttribute<EVisibility>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetTelegraphBannerVisibility)))
			.DefeatOverlayVisibility(TAttribute<EVisibility>::Create(TAttribute<EVisibility>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetDefeatOverlayVisibility)))
			.VictoryTitleText(TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetVictoryTitleText)))
			.VictoryBannerVisibility(TAttribute<EVisibility>::Create(TAttribute<EVisibility>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetVictoryBannerVisibility)))
			.HitPopupText(TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetHitPopupText)))
			.HitPopupVisibility(TAttribute<EVisibility>::Create(TAttribute<EVisibility>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetHitPopupVisibility)))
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

FText ACrimsonZeroPlayerController::GetProgressStatsText() const
{
	return FText::FromString(FString::Printf(TEXT("Shards: %d/8  |  Defeated: %d/%d"), CollectedShards, DefeatedEnemies, TotalZoneEnemies));
}

FText ACrimsonZeroPlayerController::GetBossNameText() const
{
	if (const ACrimsonEnemyActor* Boss = EngagedBoss.Get())
	{
		return FText::FromString(Boss->EnemyName.ToUpper());
	}
	return FText::GetEmpty();
}

TOptional<float> ACrimsonZeroPlayerController::GetBossHealthPercent() const
{
	if (const ACrimsonEnemyActor* Boss = EngagedBoss.Get())
	{
		return Boss->MaxHealth > 0.0f ? FMath::Clamp(Boss->CurrentHealth / Boss->MaxHealth, 0.0f, 1.0f) : 0.0f;
	}
	return 0.0f;
}

EVisibility ACrimsonZeroPlayerController::GetBossBarVisibility() const
{
	const ACrimsonEnemyActor* Boss = EngagedBoss.Get();
	return (Boss && !Boss->IsDefeated()) ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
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
	float BPM = 96.0f;
	float Intensity = 0.0f;
	if (const UWorld* World = GetWorld())
	{
		if (const UGameInstance* GI = World->GetGameInstance())
		{
			if (const UAdaptiveMusicSubsystem* Music = GI->GetSubsystem<UAdaptiveMusicSubsystem>())
			{
				BPM = Music->GetCurrentBPM();
				Intensity = Music->GetCombatIntensity();
			}
		}
	}

	const float BeatPhase = FMath::Fmod(BeatPulseAccum * (BPM / 60.0f), 1.0f);
	const TCHAR* PulseGlyph = (BeatPhase < 0.25f) ? TEXT("[●] ON BEAT") : TEXT("[○] PULSE");
	return FText::FromString(FString::Printf(TEXT("%s  |  %.0f BPM  |  %.0f%%"), PulseGlyph, BPM, Intensity * 100.0f));
}

FText ACrimsonZeroPlayerController::GetTrackNameText() const
{
	return FText::FromString(FString::Printf(TEXT("Track: %s%s"),
		*CurrentTrackLabel,
		bIsMuted ? TEXT(" [MUTED]") : TEXT("")));
}

TOptional<float> ACrimsonZeroPlayerController::GetPlayerHealthPercent() const
{
	if (const ACrimsonZeroCharacter* Hero = Cast<ACrimsonZeroCharacter>(GetPawn()))
	{
		return Hero->MaxHealth > 0.0f ? FMath::Clamp(Hero->CurrentHealth / Hero->MaxHealth, 0.0f, 1.0f) : 0.0f;
	}
	return 1.0f;
}

FText ACrimsonZeroPlayerController::GetPlayerHealthText() const
{
	if (const ACrimsonZeroCharacter* Hero = Cast<ACrimsonZeroCharacter>(GetPawn()))
	{
		return FText::FromString(FString::Printf(TEXT("HP  %d / %d"), FMath::RoundToInt(Hero->CurrentHealth), FMath::RoundToInt(Hero->MaxHealth)));
	}
	return FText::FromString(TEXT("HP 100 / 100"));
}

TOptional<float> ACrimsonZeroPlayerController::GetPlayerResonancePercent() const
{
	if (const ACrimsonZeroCharacter* Hero = Cast<ACrimsonZeroCharacter>(GetPawn()))
	{
		return Hero->MaxResonance > 0.0f ? FMath::Clamp(Hero->CurrentResonance / Hero->MaxResonance, 0.0f, 1.0f) : 0.0f;
	}
	return 0.5f;
}

FText ACrimsonZeroPlayerController::GetPlayerResonanceText() const
{
	if (const ACrimsonZeroCharacter* Hero = Cast<ACrimsonZeroCharacter>(GetPawn()))
	{
		return FText::FromString(FString::Printf(TEXT("RESONANCE  %d / %d"), FMath::RoundToInt(Hero->CurrentResonance), FMath::RoundToInt(Hero->MaxResonance)));
	}
	return FText::FromString(TEXT("RESONANCE 50 / 100"));
}

EVisibility ACrimsonZeroPlayerController::GetAwakeningBadgeVisibility() const
{
	if (const ACrimsonZeroCharacter* Hero = Cast<ACrimsonZeroCharacter>(GetPawn()))
	{
		if (Hero->IsCrimsonAwakeningActive())
		{
			return EVisibility::HitTestInvisible;
		}
	}
	return EVisibility::Collapsed;
}

EVisibility ACrimsonZeroPlayerController::GetTelegraphBannerVisibility() const
{
	if (const ACrimsonZeroCharacter* Hero = Cast<ACrimsonZeroCharacter>(GetPawn()))
	{
		if (Hero->IsTelegraphSightActive())
		{
			return EVisibility::HitTestInvisible;
		}
	}
	return EVisibility::Collapsed;
}

EVisibility ACrimsonZeroPlayerController::GetDefeatOverlayVisibility() const
{
	if (const ACrimsonZeroCharacter* Hero = Cast<ACrimsonZeroCharacter>(GetPawn()))
	{
		if (Hero->IsDefeated())
		{
			return EVisibility::HitTestInvisible;
		}
	}
	return EVisibility::Collapsed;
}

FText ACrimsonZeroPlayerController::GetVictoryTitleText() const
{
	FString RankName = TEXT("D");
	int32 PerfectPct = 100;

	if (const ACrimsonZeroCharacter* Hero = Cast<ACrimsonZeroCharacter>(GetPawn()))
	{
		PerfectPct = Hero->GetPerfectHitPercentage();
		if (const UCrimsonRhythmCombatComponent* Combat = Hero->RhythmCombatComponent)
		{
			if (const UEnum* RankEnum = StaticEnum<ECrimsonStyleRank>())
			{
				RankName = RankEnum->GetNameStringByValue(static_cast<int64>(Combat->GetStyleRank()));
			}
		}
	}

	return FText::FromString(FString::Printf(
		TEXT("TRIAL COMPLETE — STYLE RANK %s · PERFECT HITS: %d%%"),
		*RankName,
		PerfectPct));
}

EVisibility ACrimsonZeroPlayerController::GetVictoryBannerVisibility() const
{
	return (TotalZoneEnemies > 0 && DefeatedEnemies >= TotalZoneEnemies)
		? EVisibility::HitTestInvisible
		: EVisibility::Collapsed;
}

EVisibility ACrimsonZeroPlayerController::GetHitPopupVisibility() const
{
	return (HitPopupRemaining > 0.0f && !HitPopupText.IsEmpty()) ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
}

EVisibility ACrimsonZeroPlayerController::GetDoorPromptVisibility() const
{
	return ActiveDoorPrompt.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible;
}
