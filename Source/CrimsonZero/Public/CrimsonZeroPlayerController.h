#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "CrimsonZeroPlayerController.generated.h"

class ACrimsonEnemyActor;
class SWidget;
class UAudioComponent;
class UCrimsonZeroSaveGame;

/**
 * ACrimsonZeroPlayerController
 *
 * Manages TitleScreen vs. Playable World camera, input mode, Slate viewport
 * widgets (Title, PlayHUD, PauseMenu, LoreOverlay), SaveGame persistence,
 * 3-Wave Escalating Rhythm Arena Trials, smooth 1.2s dual-AudioComponent
 * crossfading with per-track BPM sync, and CZ_* Exec commands.
 */
UCLASS()
class CRIMSONZERO_API ACrimsonZeroPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaTime) override;
	virtual void SetupInputComponent() override;

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|UI")
	void SetActiveDoorPrompt(const FText& Prompt);

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|World")
	void NotifyExteriorZoneEntered(const FString& ZoneBanner, const FString& MusicTrackHint);

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Progression")
	void NotifyShardCollected();

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Progression")
	void NotifyEnemyDefeated(const FString& EnemyName, bool bIsBoss);

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Progression")
	void NotifyWaveReset();

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Trials")
	void StartThreeWaveTrial();

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|UI")
	void ShowHitGradePopup(const FString& PopupText);

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Lore")
	void OpenLoreOverlay(FName LoreId, const FText& Title, const FText& Body);

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|Lore")
	void CloseLoreOverlay();

	UFUNCTION(BlueprintPure, Category = "CrimsonZero|Lore")
	bool IsLoreOverlayOpen() const { return LoreOverlayWidget.IsValid(); }

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|UI")
	void TogglePauseMenu();

	UFUNCTION(Exec)
	void CZ_PlayZero();

	UFUNCTION(Exec)
	void CZ_PlayAria();

	UFUNCTION(Exec)
	void CZ_Title();

	UFUNCTION(Exec)
	void CZ_OpenDoor();

	UFUNCTION(Exec)
	void CZ_TeleportExterior();

	UFUNCTION(Exec)
	void CZ_TeleportInterior();

	UFUNCTION(Exec)
	void CZ_ToggleMute();

	UFUNCTION(Exec)
	void CZ_DrawWeapon();

	UFUNCTION(Exec)
	void CZ_TestCombat();

	UFUNCTION(Exec)
	void CZ_TestBoss();

	UFUNCTION(Exec)
	void CZ_TestAwakening();

	UFUNCTION(Exec)
	void CZ_TestCounter();

	UFUNCTION(Exec)
	void CZ_TestVictory();

	UFUNCTION(Exec)
	void CZ_TestRespawn();

	UFUNCTION(Exec)
	void CZ_TestPause();

	UFUNCTION(Exec)
	void CZ_TestLore();

	UFUNCTION(Exec)
	void CZ_TestWaveTrial();

	UFUNCTION(Exec)
	void CZ_TestWalkDoor();

protected:
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> MusicCompA;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> MusicCompB;

	UPROPERTY(Transient)
	TObjectPtr<UCrimsonZeroSaveGame> CurrentSave;

	TSharedPtr<SWidget> ActiveViewportWidget;
	TSharedPtr<SWidget> PauseOverlayWidget;
	TSharedPtr<SWidget> LoreOverlayWidget;
	FTimerHandle MusicEscalationTimerHandle;

	bool bIsTitleScreen = false;
	bool bIsAriaWorld = false;
	bool bIsMuted = false;
	bool bUsingCompA = true;
	float CrossfadeAlpha = 1.0f;
	float MasterVolume = 1.0f;
	float MusicVolume = 0.85f;
	float SfxVolume = 0.90f;
	int32 GraphicsQualityLevel = 2;
	float CurrentTrackBPM = 96.0f;

	FString CurrentHeroLabel = TEXT("ZERO");
	FString CurrentZoneLabel = TEXT("Lumeris Academy — Room 9");
	FString CurrentTrackLabel = TEXT("MUS_Title_96BPM_Am_Main");
	FString CurrentTrackPath;
	FText ActiveDoorPrompt;

	int32 CollectedShards = 0;
	int32 DefeatedEnemies = 0;
	int32 TotalZoneEnemies = 0;
	FText HitPopupText;
	float HitPopupRemaining = 0.0f;
	float BeatPulseAccum = 0.0f;

	// 3-Wave Escalating Trial state
	bool bWaveTrialActive = false;
	int32 CurrentWaveIndex = 0;
	float TrialElapsedSeconds = 0.0f;
	int32 TrialBestCombo = 0;
	bool bTrialCompleted = false;
	bool bTrialNewHighScore = false;
	FText WaveBannerText;
	float WaveBannerRemaining = 0.0f;
	TArray<TWeakObjectPtr<ACrimsonEnemyActor>> TrialRegularPool;
	TWeakObjectPtr<ACrimsonEnemyActor> TrialBossActor;
	TWeakObjectPtr<ACrimsonEnemyActor> EngagedBoss;

	// Lore overlay state
	FText ActiveLoreTitle;
	FText ActiveLoreBody;

	void LoadOrCreateSaveGame();
	void SaveCurrentGame();
	void ApplyAudioAndGraphicsSettings();
	void PlayUISound(const TCHAR* AssetPath);
	void HandleClickSfx();

	void StepMasterVolume(float Delta);
	void StepMusicVolume(float Delta);
	void StepSfxVolume(float Delta);
	void SelectGraphicsQuality(int32 Level);
	void HandleRestartZone();
	void HandleSwitchWorldFromMenu();
	void HandleQuitGame();

	void PlayMusicTrack(const FString& AssetPath, bool bLoop = true);
	void UpdateDynamicMusicEscalation();
	void SpawnWave(int32 WaveNumber);
	void CompleteTrial();
	static float GetBPMForTrackPath(const FString& AssetPath);

	void MountTitleScreenWidget();
	void MountPlayHUDWidget();
	void UnmountViewportWidget();
	void BlendToTitleCamera();

	void HandleQuickStartOne();
	void HandleQuickStartTwo();
	void HandlePauseAction();

	bool GetIsMuted() const { return bIsMuted; }
	FText GetTitleAudioStatusText() const;
	FText GetSaveSummaryText() const;
	FText GetVolumeSummaryText() const;
	FText GetQualityLabelText() const;
	FText GetLoreCountText() const;
	FText GetActiveLoreTitle() const { return ActiveLoreTitle; }
	FText GetActiveLoreBody() const { return ActiveLoreBody; }

	FText GetHeroAndZoneText() const;
	FText GetProgressStatsText() const;
	FText GetBossNameText() const;
	TOptional<float> GetBossHealthPercent() const;
	EVisibility GetBossBarVisibility() const;
	FText GetStyleRankText() const;
	FText GetBeatIndicatorText() const;
	FText GetTrackNameText() const;
	TOptional<float> GetPlayerHealthPercent() const;
	FText GetPlayerHealthText() const;
	TOptional<float> GetPlayerResonancePercent() const;
	FText GetPlayerResonanceText() const;
	EVisibility GetAwakeningBadgeVisibility() const;
	EVisibility GetTelegraphBannerVisibility() const;
	FText GetWaveBannerText() const { return WaveBannerText; }
	EVisibility GetWaveBannerVisibility() const;
	EVisibility GetDefeatOverlayVisibility() const;
	FText GetVictoryTitleText() const;
	FText GetVictoryDetailsText() const;
	EVisibility GetVictoryNewHighScoreVisibility() const;
	EVisibility GetVictoryBannerVisibility() const;
	FText GetHitPopupText() const { return HitPopupText; }
	EVisibility GetHitPopupVisibility() const;
	FText GetDoorPromptText() const { return ActiveDoorPrompt; }
	EVisibility GetDoorPromptVisibility() const;
};
