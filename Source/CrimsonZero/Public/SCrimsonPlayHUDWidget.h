#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

/**
 * SCrimsonPlayHUDWidget
 *
 * In-game Slate HUD displaying Hero + Zone banner, Style Rank + beat indicator
 * + track name, interactive [E] door prompt, and a compact controls bar.
 */
class CRIMSONZERO_API SCrimsonPlayHUDWidget : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SCrimsonPlayHUDWidget)
		: _HeroAndZoneText(FText::FromString(TEXT("ZERO — Lumeris Academy")))
		, _StyleRankText(FText::FromString(TEXT("RANK D  |  0 PTS")))
		, _BeatIndicatorText(FText::FromString(TEXT("BEAT: --")))
		, _TrackNameText(FText::FromString(TEXT("Track: MUS_Exploration_96BPM_Am_Base")))
		, _DoorPromptText(FText::GetEmpty())
		, _DoorPromptVisibility(EVisibility::Collapsed)
	{}
		SLATE_ATTRIBUTE(FText, HeroAndZoneText)
		SLATE_ATTRIBUTE(FText, StyleRankText)
		SLATE_ATTRIBUTE(FText, BeatIndicatorText)
		SLATE_ATTRIBUTE(FText, TrackNameText)
		SLATE_ATTRIBUTE(FText, DoorPromptText)
		SLATE_ATTRIBUTE(EVisibility, DoorPromptVisibility)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	TAttribute<FText> HeroAndZoneTextAttr;
	TAttribute<FText> StyleRankTextAttr;
	TAttribute<FText> BeatIndicatorTextAttr;
	TAttribute<FText> TrackNameTextAttr;
	TAttribute<FText> DoorPromptTextAttr;
	TAttribute<EVisibility> DoorPromptVisibilityAttr;
};
