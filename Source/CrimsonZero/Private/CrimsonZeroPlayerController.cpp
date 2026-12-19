#include "CrimsonZeroPlayerController.h"

#include "AdaptiveMusicSubsystem.h"
#include "Animation/AnimSequence.h"
#include "Animation/SkeletalMeshActor.h"
#include "Components/AudioComponent.h"
#include "Components/InputComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "CrimsonDoorPortalActor.h"
#include "CrimsonEnemyActor.h"
#include "CrimsonLoreActor.h"
#include "CrimsonRhythmCombatComponent.h"
#include "CrimsonZeroCharacter.h"
#include "CrimsonZeroSaveGame.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "GameFramework/GameUserSettings.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "SCrimsonLoreOverlayWidget.h"
#include "SCrimsonPauseMenuWidget.h"
#include "SCrimsonPlayHUDWidget.h"
#include "SCrimsonTitleScreenWidget.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundWave.h"
#include "TimerManager.h"
#include "Widgets/SWeakWidget.h"

void ACrimsonZeroPlayerController::BeginPlay()
{
	Super::BeginPlay();

	LoadOrCreateSaveGame();
	ApplyAudioAndGraphicsSettings();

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
		CollectedShards = CurrentSave
			? (bIsAriaWorld ? CurrentSave->ForestShardsCollected : CurrentSave->AcademyShardsCollected)
			: 0;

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

	if (MusicCompA)
	{
		MusicCompA->Stop();
		MusicCompA = nullptr;
	}
	if (MusicCompB)
	{
		MusicCompB->Stop();
		MusicCompB = nullptr;
	}

	Super::EndPlay(EndPlayReason);
}

void ACrimsonZeroPlayerController::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const float UnscaledDelta = GetWorld() ? GetWorld()->GetDeltaSeconds() : DeltaTime;
	BeatPulseAccum += UnscaledDelta;

	if (HitPopupRemaining > 0.0f)
	{
		HitPopupRemaining = FMath::Max(0.0f, HitPopupRemaining - UnscaledDelta);
	}
	if (WaveBannerRemaining > 0.0f)
	{
		WaveBannerRemaining = FMath::Max(0.0f, WaveBannerRemaining - UnscaledDelta);
	}

	if (bWaveTrialActive && !bTrialCompleted && !IsPaused())
	{
		TrialElapsedSeconds += UnscaledDelta;
		if (const ACrimsonZeroCharacter* Hero = Cast<ACrimsonZeroCharacter>(GetPawn()))
		{
			if (const UCrimsonRhythmCombatComponent* Combat = Hero->RhythmCombatComponent)
			{
				TrialBestCombo = FMath::Max(TrialBestCombo, Combat->GetComboCount());
			}
		}
	}

	// Smooth 1.2s dual-AudioComponent crossfade
	const float TargetMusicVol = bIsMuted ? 0.0f : (MasterVolume * MusicVolume);
	if (CrossfadeAlpha < 1.0f)
	{
		CrossfadeAlpha = FMath::Min(1.0f, CrossfadeAlpha + (UnscaledDelta / 1.2f));
	}

	UAudioComponent* ActiveComp = bUsingCompA ? MusicCompA.Get() : MusicCompB.Get();
	UAudioComponent* FadingComp = bUsingCompA ? MusicCompB.Get() : MusicCompA.Get();
	if (ActiveComp)
	{
		ActiveComp->SetVolumeMultiplier(TargetMusicVol * CrossfadeAlpha);
	}
	if (FadingComp)
	{
		FadingComp->SetVolumeMultiplier(TargetMusicVol * (1.0f - CrossfadeAlpha));
		if (CrossfadeAlpha >= 1.0f && FadingComp->IsPlaying())
		{
			FadingComp->Stop();
		}
	}
}

void ACrimsonZeroPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	if (InputComponent)
	{
		InputComponent->BindKey(EKeys::One, IE_Pressed, this, &ACrimsonZeroPlayerController::HandleQuickStartOne);
		InputComponent->BindKey(EKeys::Two, IE_Pressed, this, &ACrimsonZeroPlayerController::HandleQuickStartTwo);

		FInputActionBinding& PauseBinding = InputComponent->BindAction(TEXT("Pause"), IE_Pressed, this, &ACrimsonZeroPlayerController::HandlePauseAction);
		PauseBinding.bExecuteWhenPaused = true;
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
	if (CurrentSave)
	{
		if (bIsAriaWorld)
		{
			CurrentSave->ForestShardsCollected = FMath::Max(CurrentSave->ForestShardsCollected, CollectedShards);
		}
		else
		{
			CurrentSave->AcademyShardsCollected = FMath::Max(CurrentSave->AcademyShardsCollected, CollectedShards);
		}
		SaveCurrentGame();
	}
}

void ACrimsonZeroPlayerController::NotifyEnemyDefeated(const FString& EnemyName, bool bIsBoss)
{
	++DefeatedEnemies;
	ShowHitGradePopup(FString::Printf(TEXT("%s DEFEATED!"), *EnemyName.ToUpper()));
	if (bIsBoss)
	{
		EngagedBoss = nullptr;
	}

	if (bWaveTrialActive && !bTrialCompleted)
	{
		bool bWaveClear = true;
		for (TActorIterator<ACrimsonEnemyActor> It(GetWorld()); It; ++It)
		{
			ACrimsonEnemyActor* Enemy = *It;
			if (Enemy->IsWaveActive() && !Enemy->IsDefeated())
			{
				bWaveClear = false;
				break;
			}
		}

		if (bWaveClear)
		{
			if (CurrentWaveIndex < 3)
			{
				SpawnWave(CurrentWaveIndex + 1);
			}
			else
			{
				CompleteTrial();
			}
		}
	}
	else if (TotalZoneEnemies > 0 && DefeatedEnemies >= TotalZoneEnemies)
	{
		CompleteTrial();
	}
}

void ACrimsonZeroPlayerController::NotifyWaveReset()
{
	bWaveTrialActive = false;
	bTrialCompleted = false;
	bTrialNewHighScore = false;
	CurrentWaveIndex = 0;
	DefeatedEnemies = 0;
	EngagedBoss = nullptr;
}

void ACrimsonZeroPlayerController::StartThreeWaveTrial()
{
	bWaveTrialActive = true;
	bTrialCompleted = false;
	bTrialNewHighScore = false;
	TrialElapsedSeconds = 0.0f;
	TrialBestCombo = 0;
	DefeatedEnemies = 0;
	EngagedBoss = nullptr;

	TrialRegularPool.Empty();
	TrialBossActor = nullptr;

	for (TActorIterator<ACrimsonEnemyActor> It(GetWorld()); It; ++It)
	{
		ACrimsonEnemyActor* Enemy = *It;
		if (Enemy->bIsBoss)
		{
			TrialBossActor = Enemy;
		}
		else
		{
			TrialRegularPool.Add(Enemy);
		}
		Enemy->SetWaveActive(false);
	}

	SpawnWave(1);
}

void ACrimsonZeroPlayerController::SpawnWave(int32 WaveNumber)
{
	CurrentWaveIndex = WaveNumber;
	for (const TWeakObjectPtr<ACrimsonEnemyActor>& WeakEnemy : TrialRegularPool)
	{
		if (ACrimsonEnemyActor* Enemy = WeakEnemy.Get())
		{
			Enemy->SetWaveActive(false);
		}
	}
	if (ACrimsonEnemyActor* Boss = TrialBossActor.Get())
	{
		Boss->SetWaveActive(false);
	}

	if (WaveNumber == 1)
	{
		const int32 Count = FMath::Min(2, TrialRegularPool.Num());
		for (int32 i = 0; i < Count; ++i)
		{
			if (ACrimsonEnemyActor* Enemy = TrialRegularPool[i].Get())
			{
				Enemy->SetWaveActive(true, 1.0f);
			}
		}
		WaveBannerText = FText::FromString(TEXT("WAVE 1 / 3  —  SCOUTS INCOMING!"));
		WaveBannerRemaining = 3.0f;
	}
	else if (WaveNumber == 2)
	{
		const int32 Count = FMath::Min(4, TrialRegularPool.Num());
		for (int32 i = 0; i < Count; ++i)
		{
			if (ACrimsonEnemyActor* Enemy = TrialRegularPool[i].Get())
			{
				Enemy->SetWaveActive(true, 1.15f);
			}
		}
		WaveBannerText = FText::FromString(TEXT("WAVE 2 / 3  —  ASSAULT (+15% SPEED)!"));
		WaveBannerRemaining = 3.0f;
	}
	else
	{
		if (ACrimsonEnemyActor* Boss = TrialBossActor.Get())
		{
			Boss->SetWaveActive(true, 1.0f);
			EngagedBoss = Boss;
		}
		const int32 Escorts = FMath::Min(2, TrialRegularPool.Num());
		for (int32 i = 0; i < Escorts; ++i)
		{
			if (ACrimsonEnemyActor* Enemy = TrialRegularPool[i].Get())
			{
				Enemy->SetWaveActive(true, 1.0f);
			}
		}
		WaveBannerText = FText::FromString(TEXT("WAVE 3 / 3  —  BOSS & ESCORTS!"));
		WaveBannerRemaining = 3.5f;
		PlayMusicTrack(TEXT("/Game/Audio/Music/Boss/MUS_Boss_140BPM_Fsm_Base"), true);
	}
}

void ACrimsonZeroPlayerController::CompleteTrial()
{
	bTrialCompleted = true;
	bWaveTrialActive = false;

	int32 Score = 0;
	FString RankName = TEXT("D");
	if (const ACrimsonZeroCharacter* Hero = Cast<ACrimsonZeroCharacter>(GetPawn()))
	{
		if (const UCrimsonRhythmCombatComponent* Combat = Hero->RhythmCombatComponent)
		{
			Score = FMath::RoundToInt(Combat->GetStylePoints());
			TrialBestCombo = FMath::Max(TrialBestCombo, Combat->GetComboCount());
			if (const UEnum* RankEnum = StaticEnum<ECrimsonStyleRank>())
			{
				RankName = RankEnum->GetNameStringByValue(static_cast<int64>(Combat->GetStyleRank()));
			}
		}
	}

	if (CurrentSave)
	{
		int32& BestScoreRef = bIsAriaWorld ? CurrentSave->BestForestScore : CurrentSave->BestAcademyScore;
		FString& BestRankRef = bIsAriaWorld ? CurrentSave->BestForestRank : CurrentSave->BestAcademyRank;
		if (Score > BestScoreRef)
		{
			BestScoreRef = Score;
			BestRankRef = RankName;
			bTrialNewHighScore = true;
		}
		SaveCurrentGame();
	}

	PlayUISound(TEXT("/Game/Audio/SFX/UI/SFX_UI_VictoryFanfare_01"));
}

void ACrimsonZeroPlayerController::ShowHitGradePopup(const FString& PopupText)
{
	HitPopupText = FText::FromString(PopupText);
	HitPopupRemaining = 1.4f;
}

void ACrimsonZeroPlayerController::OpenLoreOverlay(FName LoreId, const FText& Title, const FText& Body)
{
	ActiveLoreTitle = Title;
	ActiveLoreBody = Body;

	if (CurrentSave && LoreId != NAME_None && !CurrentSave->DiscoveredLoreIds.Contains(LoreId))
	{
		CurrentSave->DiscoveredLoreIds.Add(LoreId);
		SaveCurrentGame();
	}

	PlayUISound(TEXT("/Game/Audio/SFX/UI/SFX_UI_LoreOpen_01"));

	if (!LoreOverlayWidget.IsValid() && GEngine && GEngine->GameViewport)
	{
		TSharedRef<SCrimsonLoreOverlayWidget> Widget = SNew(SCrimsonLoreOverlayWidget)
			.OnClose(FSimpleDelegate::CreateUObject(this, &ACrimsonZeroPlayerController::CloseLoreOverlay))
			.LoreTitle(TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetActiveLoreTitle)))
			.LoreBody(TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetActiveLoreBody)))
			.LoreCountText(TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetLoreCountText)));

		LoreOverlayWidget = Widget;
		GEngine->GameViewport->AddViewportWidgetContent(SNew(SWeakWidget).PossiblyNullContent(Widget), 30);
	}

	SetPause(true);
	FInputModeGameAndUI InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
	bShowMouseCursor = true;
}

void ACrimsonZeroPlayerController::CloseLoreOverlay()
{
	if (LoreOverlayWidget.IsValid() && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(LoreOverlayWidget.ToSharedRef());
	}
	LoreOverlayWidget.Reset();

	if (!PauseOverlayWidget.IsValid())
	{
		SetPause(false);
		FInputModeGameOnly InputMode;
		SetInputMode(InputMode);
		bShowMouseCursor = false;
	}
}

void ACrimsonZeroPlayerController::TogglePauseMenu()
{
	if (bIsTitleScreen)
	{
		return;
	}

	if (LoreOverlayWidget.IsValid())
	{
		CloseLoreOverlay();
		return;
	}

	if (PauseOverlayWidget.IsValid())
	{
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(PauseOverlayWidget.ToSharedRef());
		}
		PauseOverlayWidget.Reset();
		SetPause(false);
		FInputModeGameOnly InputMode;
		SetInputMode(InputMode);
		bShowMouseCursor = false;
		HandleClickSfx();
	}
	else if (GEngine && GEngine->GameViewport)
	{
		TSharedRef<SCrimsonPauseMenuWidget> Widget = SNew(SCrimsonPauseMenuWidget)
			.OnResume(FSimpleDelegate::CreateUObject(this, &ACrimsonZeroPlayerController::TogglePauseMenu))
			.OnSwitchWorld(FSimpleDelegate::CreateUObject(this, &ACrimsonZeroPlayerController::HandleSwitchWorldFromMenu))
			.OnRestartZone(FSimpleDelegate::CreateUObject(this, &ACrimsonZeroPlayerController::HandleRestartZone))
			.OnReturnTitle(FSimpleDelegate::CreateUObject(this, &ACrimsonZeroPlayerController::CZ_Title))
			.OnQuitGame(FSimpleDelegate::CreateUObject(this, &ACrimsonZeroPlayerController::HandleQuitGame))
			.OnToggleMute(FSimpleDelegate::CreateUObject(this, &ACrimsonZeroPlayerController::CZ_ToggleMute))
			.OnStepMasterVolume(FOnVolumeStepDelegate::CreateUObject(this, &ACrimsonZeroPlayerController::StepMasterVolume))
			.OnStepMusicVolume(FOnVolumeStepDelegate::CreateUObject(this, &ACrimsonZeroPlayerController::StepMusicVolume))
			.OnStepSfxVolume(FOnVolumeStepDelegate::CreateUObject(this, &ACrimsonZeroPlayerController::StepSfxVolume))
			.OnSelectQuality(FOnQualitySelectedDelegate::CreateUObject(this, &ACrimsonZeroPlayerController::SelectGraphicsQuality))
			.VolumeSummaryText(TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetVolumeSummaryText)))
			.QualityLabelText(TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetQualityLabelText)))
			.IsMuted(TAttribute<bool>::Create(TAttribute<bool>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetIsMuted)));

		PauseOverlayWidget = Widget;
		GEngine->GameViewport->AddViewportWidgetContent(SNew(SWeakWidget).PossiblyNullContent(Widget), 25);

		SetPause(true);
		FInputModeGameAndUI InputMode;
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(InputMode);
		bShowMouseCursor = true;
		HandleClickSfx();
	}
}

void ACrimsonZeroPlayerController::CZ_PlayZero()
{
	SetPause(false);
	UGameplayStatics::SetGlobalTimeDilation(GetWorld(), 1.0f);
	UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/Maps/L_Zero_Academy")));
}

void ACrimsonZeroPlayerController::CZ_PlayAria()
{
	SetPause(false);
	UGameplayStatics::SetGlobalTimeDilation(GetWorld(), 1.0f);
	UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/Maps/L_Aria_Forest")));
}

void ACrimsonZeroPlayerController::CZ_Title()
{
	SetPause(false);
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
	if (CurrentSave)
	{
		CurrentSave->bMuted = bIsMuted;
		SaveCurrentGame();
	}
	ApplyAudioAndGraphicsSettings();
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
	if (!bTrialCompleted)
	{
		CompleteTrial();
	}
}

void ACrimsonZeroPlayerController::CZ_TestRespawn()
{
	if (ACrimsonZeroCharacter* Hero = Cast<ACrimsonZeroCharacter>(GetPawn()))
	{
		Hero->TakeCombatDamage(9999.0f);
	}
}

void ACrimsonZeroPlayerController::CZ_TestPause()
{
	TogglePauseMenu();
}

void ACrimsonZeroPlayerController::CZ_TestLore()
{
	for (TActorIterator<ACrimsonLoreActor> It(GetWorld()); It; ++It)
	{
		ACrimsonLoreActor* Lore = *It;
		if (!Lore->bIsFastTravelPortal)
		{
			OpenLoreOverlay(Lore->LoreId, Lore->LoreTitle, Lore->LoreBody);
			return;
		}
	}
	OpenLoreOverlay(
		FName(TEXT("Lore_Archive_01")),
		FText::FromString(TEXT("Lumeris Academy Chronicle")),
		FText::FromString(TEXT("When Zero's Telegraph Sight aligns with the beat, a single Mana-Cancellation strike shatters any arcane assault.")));
}

void ACrimsonZeroPlayerController::CZ_TestWaveTrial()
{
	StartThreeWaveTrial();
}

void ACrimsonZeroPlayerController::CZ_TestWalkDoor()
{
	ACrimsonZeroCharacter* Hero = Cast<ACrimsonZeroCharacter>(GetPawn());
	if (!Hero)
	{
		return;
	}

	for (TActorIterator<ACrimsonDoorPortalActor> It(GetWorld()); It; ++It)
	{
		ACrimsonDoorPortalActor* Door = *It;
		Door->SetDoorOpen(true);
		const FRotator FacingRot = (Door->GetActorLocation() - Hero->GetActorLocation()).GetSafeNormal2D().Rotation();
		Hero->SetActorRotation(FacingRot);
		SetControlRotation(FRotator(-6.0f, FacingRot.Yaw, 0.0f));
		Hero->StartAutoWalk(2.5f);
		return;
	}
}

void ACrimsonZeroPlayerController::LoadOrCreateSaveGame()
{
	if (UGameplayStatics::DoesSaveGameExist(UCrimsonZeroSaveGame::DefaultSlotName, UCrimsonZeroSaveGame::DefaultUserIndex))
	{
		CurrentSave = Cast<UCrimsonZeroSaveGame>(
			UGameplayStatics::LoadGameFromSlot(UCrimsonZeroSaveGame::DefaultSlotName, UCrimsonZeroSaveGame::DefaultUserIndex));
	}

	if (!CurrentSave)
	{
		CurrentSave = Cast<UCrimsonZeroSaveGame>(UGameplayStatics::CreateSaveGameObject(UCrimsonZeroSaveGame::StaticClass()));
	}

	if (CurrentSave)
	{
		MasterVolume = CurrentSave->MasterVolume;
		MusicVolume = CurrentSave->MusicVolume;
		SfxVolume = CurrentSave->SfxVolume;
		bIsMuted = CurrentSave->bMuted;
		GraphicsQualityLevel = CurrentSave->GraphicsQualityLevel;
	}
}

void ACrimsonZeroPlayerController::SaveCurrentGame()
{
	if (CurrentSave)
	{
		UGameplayStatics::SaveGameToSlot(CurrentSave, UCrimsonZeroSaveGame::DefaultSlotName, UCrimsonZeroSaveGame::DefaultUserIndex);
	}
}

void ACrimsonZeroPlayerController::ApplyAudioAndGraphicsSettings()
{
	const float TargetVol = bIsMuted ? 0.0f : (MasterVolume * MusicVolume);
	if (MusicCompA && MusicCompA->IsPlaying())
	{
		MusicCompA->SetVolumeMultiplier(bUsingCompA ? TargetVol * CrossfadeAlpha : TargetVol * (1.0f - CrossfadeAlpha));
	}
	if (MusicCompB && MusicCompB->IsPlaying())
	{
		MusicCompB->SetVolumeMultiplier(!bUsingCompA ? TargetVol * CrossfadeAlpha : TargetVol * (1.0f - CrossfadeAlpha));
	}

	if (UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings())
	{
		Settings->SetOverallScalabilityLevel(FMath::Clamp(GraphicsQualityLevel, 0, 3));
		Settings->ApplySettings(false);
	}
}

void ACrimsonZeroPlayerController::PlayUISound(const TCHAR* AssetPath)
{
	if (bIsMuted)
	{
		return;
	}
	if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, AssetPath))
	{
		UGameplayStatics::PlaySound2D(this, Sound, MasterVolume * SfxVolume);
	}
}

void ACrimsonZeroPlayerController::HandleClickSfx()
{
	PlayUISound(TEXT("/Game/Audio/SFX/UI/SFX_UI_Click_01"));
}

void ACrimsonZeroPlayerController::StepMasterVolume(float Delta)
{
	MasterVolume = FMath::Clamp(MasterVolume + Delta, 0.0f, 1.0f);
	if (CurrentSave)
	{
		CurrentSave->MasterVolume = MasterVolume;
		SaveCurrentGame();
	}
	ApplyAudioAndGraphicsSettings();
}

void ACrimsonZeroPlayerController::StepMusicVolume(float Delta)
{
	MusicVolume = FMath::Clamp(MusicVolume + Delta, 0.0f, 1.0f);
	if (CurrentSave)
	{
		CurrentSave->MusicVolume = MusicVolume;
		SaveCurrentGame();
	}
	ApplyAudioAndGraphicsSettings();
}

void ACrimsonZeroPlayerController::StepSfxVolume(float Delta)
{
	SfxVolume = FMath::Clamp(SfxVolume + Delta, 0.0f, 1.0f);
	if (CurrentSave)
	{
		CurrentSave->SfxVolume = SfxVolume;
		SaveCurrentGame();
	}
	ApplyAudioAndGraphicsSettings();
}

void ACrimsonZeroPlayerController::SelectGraphicsQuality(int32 Level)
{
	GraphicsQualityLevel = FMath::Clamp(Level, 0, 3);
	if (CurrentSave)
	{
		CurrentSave->GraphicsQualityLevel = GraphicsQualityLevel;
		SaveCurrentGame();
	}
	ApplyAudioAndGraphicsSettings();
}

void ACrimsonZeroPlayerController::HandleRestartZone()
{
	SetPause(false);
	UGameplayStatics::SetGlobalTimeDilation(GetWorld(), 1.0f);
	if (bIsAriaWorld)
	{
		CZ_PlayAria();
	}
	else
	{
		CZ_PlayZero();
	}
}

void ACrimsonZeroPlayerController::HandleSwitchWorldFromMenu()
{
	SetPause(false);
	UGameplayStatics::SetGlobalTimeDilation(GetWorld(), 1.0f);
	if (bIsAriaWorld)
	{
		CZ_PlayZero();
	}
	else
	{
		CZ_PlayAria();
	}
}

void ACrimsonZeroPlayerController::HandleQuitGame()
{
	SetPause(false);
	UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
}

void ACrimsonZeroPlayerController::PlayMusicTrack(const FString& AssetPath, bool bLoop)
{
	UAudioComponent* CurrentActive = bUsingCompA ? MusicCompA.Get() : MusicCompB.Get();
	if (CurrentTrackPath == AssetPath && CurrentActive && CurrentActive->IsPlaying())
	{
		return;
	}

	CurrentTrackPath = AssetPath;
	CurrentTrackLabel = FPaths::GetBaseFilename(AssetPath);
	CurrentTrackBPM = GetBPMForTrackPath(AssetPath);

	if (USoundBase* MusicAsset = LoadObject<USoundBase>(nullptr, *AssetPath))
	{
		if (USoundWave* Wave = Cast<USoundWave>(MusicAsset))
		{
			Wave->bLooping = bLoop;
		}

		bUsingCompA = !bUsingCompA;
		CrossfadeAlpha = 0.0f;

		UAudioComponent* NewComp = UGameplayStatics::SpawnSound2D(this, MusicAsset, 0.0f);
		if (bUsingCompA)
		{
			if (MusicCompA)
			{
				MusicCompA->Stop();
			}
			MusicCompA = NewComp;
		}
		else
		{
			if (MusicCompB)
			{
				MusicCompB->Stop();
			}
			MusicCompB = NewComp;
		}
	}
}

float ACrimsonZeroPlayerController::GetBPMForTrackPath(const FString& AssetPath)
{
	if (AssetPath.Contains(TEXT("140BPM"), ESearchCase::IgnoreCase))
	{
		return 140.0f;
	}
	if (AssetPath.Contains(TEXT("128BPM"), ESearchCase::IgnoreCase))
	{
		return 128.0f;
	}
	if (AssetPath.Contains(TEXT("104BPM"), ESearchCase::IgnoreCase))
	{
		return 104.0f;
	}
	return 96.0f;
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
		if (!Enemy->IsWaveActive() || Enemy->IsDefeated() || !Enemy->IsEngaged())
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
	if (bAnyBossEngaged || (bWaveTrialActive && CurrentWaveIndex >= 3))
	{
		DesiredTrack = TEXT("/Game/Audio/Music/Boss/MUS_Boss_140BPM_Fsm_Base");
	}
	else if (bAnyEnemyEngaged || bWaveTrialActive)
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
			.OnQuitGame(FSimpleDelegate::CreateUObject(this, &ACrimsonZeroPlayerController::HandleQuitGame))
			.OnClickSfx(FSimpleDelegate::CreateUObject(this, &ACrimsonZeroPlayerController::HandleClickSfx))
			.OnStepMasterVolume(FOnTitleVolumeStepDelegate::CreateUObject(this, &ACrimsonZeroPlayerController::StepMasterVolume))
			.OnStepMusicVolume(FOnTitleVolumeStepDelegate::CreateUObject(this, &ACrimsonZeroPlayerController::StepMusicVolume))
			.OnStepSfxVolume(FOnTitleVolumeStepDelegate::CreateUObject(this, &ACrimsonZeroPlayerController::StepSfxVolume))
			.OnSelectQuality(FOnTitleQualitySelectedDelegate::CreateUObject(this, &ACrimsonZeroPlayerController::SelectGraphicsQuality))
			.IsMuted(TAttribute<bool>::Create(TAttribute<bool>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetIsMuted)))
			.AudioStatusText(TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetTitleAudioStatusText)))
			.SaveSummaryText(TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetSaveSummaryText)))
			.VolumeSummaryText(TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetVolumeSummaryText)))
			.QualityLabelText(TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetQualityLabelText)));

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
			.WaveBannerText(TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetWaveBannerText)))
			.WaveBannerVisibility(TAttribute<EVisibility>::Create(TAttribute<EVisibility>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetWaveBannerVisibility)))
			.DefeatOverlayVisibility(TAttribute<EVisibility>::Create(TAttribute<EVisibility>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetDefeatOverlayVisibility)))
			.VictoryTitleText(TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetVictoryTitleText)))
			.VictoryDetailsText(TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetVictoryDetailsText)))
			.VictoryNewHighScoreVisibility(TAttribute<EVisibility>::Create(TAttribute<EVisibility>::FGetter::CreateUObject(this, &ACrimsonZeroPlayerController::GetVictoryNewHighScoreVisibility)))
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
	if (GEngine && GEngine->GameViewport)
	{
		if (ActiveViewportWidget.IsValid())
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(ActiveViewportWidget.ToSharedRef());
		}
		if (PauseOverlayWidget.IsValid())
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(PauseOverlayWidget.ToSharedRef());
		}
		if (LoreOverlayWidget.IsValid())
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(LoreOverlayWidget.ToSharedRef());
		}
	}
	ActiveViewportWidget.Reset();
	PauseOverlayWidget.Reset();
	LoreOverlayWidget.Reset();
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

void ACrimsonZeroPlayerController::HandlePauseAction()
{
	TogglePauseMenu();
}

FText ACrimsonZeroPlayerController::GetTitleAudioStatusText() const
{
	if (bIsMuted)
	{
		return FText::FromString(TEXT("Audio: Muted"));
	}
	return FText::FromString(FString::Printf(TEXT("Audio: Active (%s)"), *CurrentTrackLabel));
}

FText ACrimsonZeroPlayerController::GetSaveSummaryText() const
{
	if (!CurrentSave)
	{
		return FText::FromString(TEXT("Academy Best: D (0)  |  Forest Best: D (0)  |  Lore: 0/6"));
	}
	return FText::FromString(FString::Printf(
		TEXT("Academy Best: %s (%d)  |  Forest Best: %s (%d)  |  Lore: %d/6"),
		*CurrentSave->BestAcademyRank,
		CurrentSave->BestAcademyScore,
		*CurrentSave->BestForestRank,
		CurrentSave->BestForestScore,
		CurrentSave->DiscoveredLoreIds.Num()));
}

FText ACrimsonZeroPlayerController::GetVolumeSummaryText() const
{
	return FText::FromString(FString::Printf(
		TEXT("Master: %d%%  |  Music: %d%%  |  SFX: %d%%"),
		FMath::RoundToInt(MasterVolume * 100.0f),
		FMath::RoundToInt(MusicVolume * 100.0f),
		FMath::RoundToInt(SfxVolume * 100.0f)));
}

FText ACrimsonZeroPlayerController::GetQualityLabelText() const
{
	static const TCHAR* Labels[] = { TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Epic") };
	const int32 Clamped = FMath::Clamp(GraphicsQualityLevel, 0, 3);
	return FText::FromString(FString::Printf(TEXT("Graphics Quality: %s"), Labels[Clamped]));
}

FText ACrimsonZeroPlayerController::GetLoreCountText() const
{
	const int32 Count = CurrentSave ? CurrentSave->DiscoveredLoreIds.Num() : 0;
	return FText::FromString(FString::Printf(TEXT("Lore %d / 6"), Count));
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
	float Intensity = 0.0f;
	if (const UWorld* World = GetWorld())
	{
		if (const UGameInstance* GI = World->GetGameInstance())
		{
			if (const UAdaptiveMusicSubsystem* Music = GI->GetSubsystem<UAdaptiveMusicSubsystem>())
			{
				Intensity = Music->GetCombatIntensity();
			}
		}
	}

	const float BeatPhase = FMath::Fmod(BeatPulseAccum * (CurrentTrackBPM / 60.0f), 1.0f);
	const TCHAR* PulseGlyph = (BeatPhase < 0.25f) ? TEXT("[●] ON BEAT") : TEXT("[○] PULSE");
	return FText::FromString(FString::Printf(TEXT("%s  |  %.0f BPM  |  %.0f%%"), PulseGlyph, CurrentTrackBPM, Intensity * 100.0f));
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

EVisibility ACrimsonZeroPlayerController::GetWaveBannerVisibility() const
{
	return (WaveBannerRemaining > 0.0f && !WaveBannerText.IsEmpty()) ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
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

FText ACrimsonZeroPlayerController::GetVictoryDetailsText() const
{
	int32 Score = 0;
	if (const ACrimsonZeroCharacter* Hero = Cast<ACrimsonZeroCharacter>(GetPawn()))
	{
		if (const UCrimsonRhythmCombatComponent* Combat = Hero->RhythmCombatComponent)
		{
			Score = FMath::RoundToInt(Combat->GetStylePoints());
		}
	}
	return FText::FromString(FString::Printf(
		TEXT("Score: %d  |  Best Combo: %dx  |  Clear Time: %.1fs"),
		Score,
		TrialBestCombo,
		TrialElapsedSeconds));
}

EVisibility ACrimsonZeroPlayerController::GetVictoryNewHighScoreVisibility() const
{
	return bTrialNewHighScore ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
}

EVisibility ACrimsonZeroPlayerController::GetVictoryBannerVisibility() const
{
	return bTrialCompleted ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
}

EVisibility ACrimsonZeroPlayerController::GetHitPopupVisibility() const
{
	return (HitPopupRemaining > 0.0f && !HitPopupText.IsEmpty()) ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
}

EVisibility ACrimsonZeroPlayerController::GetDoorPromptVisibility() const
{
	return ActiveDoorPrompt.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible;
}
