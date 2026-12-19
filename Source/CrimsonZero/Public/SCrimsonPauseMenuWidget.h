#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

DECLARE_DELEGATE_OneParam(FOnVolumeStepDelegate, float);
DECLARE_DELEGATE_OneParam(FOnQualitySelectedDelegate, int32);

/**
 * SCrimsonPauseMenuWidget
 *
 * Modal pause overlay for playable worlds with Resume, Switch Hero/World,
 * Master/Music/SFX Volume (-/+), Mute, Graphics Quality (Low/Med/High/Epic),
 * Restart Zone, Return to Title Screen, and Quit to Desktop.
 */
class CRIMSONZERO_API SCrimsonPauseMenuWidget : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SCrimsonPauseMenuWidget)
		: _VolumeSummaryText(FText::FromString(TEXT("Master: 100%  |  Music: 85%  |  SFX: 90%")))
		, _QualityLabelText(FText::FromString(TEXT("Quality: High")))
		, _IsMuted(false)
	{}
		SLATE_EVENT(FSimpleDelegate, OnResume)
		SLATE_EVENT(FSimpleDelegate, OnSwitchWorld)
		SLATE_EVENT(FSimpleDelegate, OnRestartZone)
		SLATE_EVENT(FSimpleDelegate, OnReturnTitle)
		SLATE_EVENT(FSimpleDelegate, OnQuitGame)
		SLATE_EVENT(FSimpleDelegate, OnToggleMute)
		SLATE_EVENT(FOnVolumeStepDelegate, OnStepMasterVolume)
		SLATE_EVENT(FOnVolumeStepDelegate, OnStepMusicVolume)
		SLATE_EVENT(FOnVolumeStepDelegate, OnStepSfxVolume)
		SLATE_EVENT(FOnQualitySelectedDelegate, OnSelectQuality)
		SLATE_ATTRIBUTE(FText, VolumeSummaryText)
		SLATE_ATTRIBUTE(FText, QualityLabelText)
		SLATE_ATTRIBUTE(bool, IsMuted)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	FSimpleDelegate OnResumeDelegate;
	FSimpleDelegate OnSwitchWorldDelegate;
	FSimpleDelegate OnRestartZoneDelegate;
	FSimpleDelegate OnReturnTitleDelegate;
	FSimpleDelegate OnQuitGameDelegate;
	FSimpleDelegate OnToggleMuteDelegate;
	FOnVolumeStepDelegate OnStepMasterVolumeDelegate;
	FOnVolumeStepDelegate OnStepMusicVolumeDelegate;
	FOnVolumeStepDelegate OnStepSfxVolumeDelegate;
	FOnQualitySelectedDelegate OnSelectQualityDelegate;

	TAttribute<FText> VolumeSummaryTextAttr;
	TAttribute<FText> QualityLabelTextAttr;
	TAttribute<bool> IsMutedAttr;

	FText GetMuteLabel() const;
};
