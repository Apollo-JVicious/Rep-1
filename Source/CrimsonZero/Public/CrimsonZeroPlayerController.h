#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "CrimsonZeroPlayerController.generated.h"

class SWidget;
class UAudioComponent;

/**
 * ACrimsonZeroPlayerController
 *
 * Manages TitleScreen vs. Playable World camera, input mode, Slate viewport
 * widgets, adaptive music playback, door prompts, and CZ_* Exec commands.
 */
UCLASS()
class CRIMSONZERO_API ACrimsonZeroPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupInputComponent() override;

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|UI")
	void SetActiveDoorPrompt(const FText& Prompt);

	UFUNCTION(BlueprintCallable, Category = "CrimsonZero|World")
	void NotifyExteriorZoneEntered(const FString& ZoneBanner, const FString& MusicTrackHint);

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

protected:
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> ActiveMusicComponent;

	TSharedPtr<SWidget> ActiveViewportWidget;

	bool bIsTitleScreen = false;
	bool bIsMuted = false;
	FString CurrentHeroLabel = TEXT("ZERO");
	FString CurrentZoneLabel = TEXT("Lumeris Academy — Room 9");
	FString CurrentTrackLabel = TEXT("MUS_Title_96BPM_Am_Main");
	FText ActiveDoorPrompt;

	void PlayMusicTrack(const FString& AssetPath, bool bLoop = true);
	void MountTitleScreenWidget();
	void MountPlayHUDWidget();
	void UnmountViewportWidget();
	void BlendToTitleCamera();

	void HandleQuickStartOne();
	void HandleQuickStartTwo();

	bool GetIsMuted() const { return bIsMuted; }
	FText GetTitleAudioStatusText() const;
	FText GetHeroAndZoneText() const;
	FText GetStyleRankText() const;
	FText GetBeatIndicatorText() const;
	FText GetTrackNameText() const;
	FText GetDoorPromptText() const { return ActiveDoorPrompt; }
	EVisibility GetDoorPromptVisibility() const;
};
