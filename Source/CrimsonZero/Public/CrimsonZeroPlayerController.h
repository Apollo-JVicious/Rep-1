#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "CrimsonZeroPlayerController.generated.h"

class ACrimsonEnemyActor;
class SWidget;
class UAudioComponent;

/**
 * ACrimsonZeroPlayerController
 *
 * Manages TitleScreen vs. Playable World camera, input mode, Slate viewport
 * widgets, dynamic music escalation, combat/shard/victory HUD stats,
 * and CZ_* Exec commands.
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

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|UI")
	void ShowHitGradePopup(const FString& PopupText);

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

protected:
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> ActiveMusicComponent;

	TSharedPtr<SWidget> ActiveViewportWidget;
	FTimerHandle MusicEscalationTimerHandle;

	bool bIsTitleScreen = false;
	bool bIsAriaWorld = false;
	bool bIsMuted = false;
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

	TWeakObjectPtr<ACrimsonEnemyActor> EngagedBoss;

	void PlayMusicTrack(const FString& AssetPath, bool bLoop = true);
	void UpdateDynamicMusicEscalation();
	void MountTitleScreenWidget();
	void MountPlayHUDWidget();
	void UnmountViewportWidget();
	void BlendToTitleCamera();

	void HandleQuickStartOne();
	void HandleQuickStartTwo();

	bool GetIsMuted() const { return bIsMuted; }
	FText GetTitleAudioStatusText() const;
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
	EVisibility GetDefeatOverlayVisibility() const;
	FText GetVictoryTitleText() const;
	EVisibility GetVictoryBannerVisibility() const;
	FText GetHitPopupText() const { return HitPopupText; }
	EVisibility GetHitPopupVisibility() const;
	FText GetDoorPromptText() const { return ActiveDoorPrompt; }
	EVisibility GetDoorPromptVisibility() const;
};
