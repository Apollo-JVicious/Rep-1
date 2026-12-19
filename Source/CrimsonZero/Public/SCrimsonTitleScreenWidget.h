#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

DECLARE_DELEGATE_OneParam(FOnTitleVolumeStepDelegate, float);
DECLARE_DELEGATE_OneParam(FOnTitleQualitySelectedDelegate, int32);

/**
 * SCrimsonTitleScreenWidget
 *
 * Obsidian/crimson/gold left-aligned (~480px) title overlay leaving the right
 * ~65% of the viewport clear for the 3D L_TitleScreen diorama.
 * Includes Start Zero/Aria, Settings toggle, Controls toggle, SaveGame summary,
 * and Quit Game button.
 */
class CRIMSONZERO_API SCrimsonTitleScreenWidget : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SCrimsonTitleScreenWidget)
		: _IsMuted(false)
		, _AudioStatusText(FText::FromString(TEXT("Audio: Active (MUS_Title_96BPM_Am_Main)")))
		, _SaveSummaryText(FText::FromString(TEXT("Academy Best: D (0)  |  Forest Best: D (0)  |  Lore: 0/6")))
		, _VolumeSummaryText(FText::FromString(TEXT("Master: 100%  |  Music: 85%  |  SFX: 90%")))
		, _QualityLabelText(FText::FromString(TEXT("Quality: High")))
	{}
		SLATE_EVENT(FSimpleDelegate, OnStartZero)
		SLATE_EVENT(FSimpleDelegate, OnStartAria)
		SLATE_EVENT(FSimpleDelegate, OnToggleMute)
		SLATE_EVENT(FSimpleDelegate, OnQuitGame)
		SLATE_EVENT(FSimpleDelegate, OnClickSfx)
		SLATE_EVENT(FOnTitleVolumeStepDelegate, OnStepMasterVolume)
		SLATE_EVENT(FOnTitleVolumeStepDelegate, OnStepMusicVolume)
		SLATE_EVENT(FOnTitleVolumeStepDelegate, OnStepSfxVolume)
		SLATE_EVENT(FOnTitleQualitySelectedDelegate, OnSelectQuality)
		SLATE_ATTRIBUTE(bool, IsMuted)
		SLATE_ATTRIBUTE(FText, AudioStatusText)
		SLATE_ATTRIBUTE(FText, SaveSummaryText)
		SLATE_ATTRIBUTE(FText, VolumeSummaryText)
		SLATE_ATTRIBUTE(FText, QualityLabelText)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	FSimpleDelegate OnStartZeroDelegate;
	FSimpleDelegate OnStartAriaDelegate;
	FSimpleDelegate OnToggleMuteDelegate;
	FSimpleDelegate OnQuitGameDelegate;
	FSimpleDelegate OnClickSfxDelegate;
	FOnTitleVolumeStepDelegate OnStepMasterVolumeDelegate;
	FOnTitleVolumeStepDelegate OnStepMusicVolumeDelegate;
	FOnTitleVolumeStepDelegate OnStepSfxVolumeDelegate;
	FOnTitleQualitySelectedDelegate OnSelectQualityDelegate;

	TAttribute<bool> IsMutedAttr;
	TAttribute<FText> AudioStatusTextAttr;
	TAttribute<FText> SaveSummaryTextAttr;
	TAttribute<FText> VolumeSummaryTextAttr;
	TAttribute<FText> QualityLabelTextAttr;

	bool bShowSettings = false;
	bool bShowControls = true;

	FReply HandleStartZeroClicked();
	FReply HandleStartAriaClicked();
	FReply HandleToggleMuteClicked();
	FReply HandleToggleSettingsClicked();
	FReply HandleToggleControlsClicked();
	FReply HandleQuitClicked();
	FText GetMuteButtonText() const;
	EVisibility GetSettingsVisibility() const;
	EVisibility GetControlsVisibility() const;
};
