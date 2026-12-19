#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

/**
 * SCrimsonPlayHUDWidget
 *
 * In-game Slate HUD displaying Hero + Zone + Shards/Defeated, Boss HP Bar,
 * Style Rank + Track, Player HP/Resonance bars, Awakening badge, Telegraph Sight
 * banner, Wave Announcement banner, Defeat overlay, End-of-Trial Summary overlay,
 * Hit Grade popup, [E] prompt, and controls bar.
 */
class CRIMSONZERO_API SCrimsonPlayHUDWidget : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SCrimsonPlayHUDWidget)
		: _HeroAndZoneText(FText::FromString(TEXT("ZERO — Lumeris Academy")))
		, _ProgressStatsText(FText::FromString(TEXT("Shards: 0/8  |  Defeated: 0")))
		, _BossNameText(FText::FromString(TEXT("RIFT WARDEN")))
		, _BossHealthPercent(1.0f)
		, _BossBarVisibility(EVisibility::Collapsed)
		, _StyleRankText(FText::FromString(TEXT("RANK D  |  0 PTS")))
		, _BeatIndicatorText(FText::FromString(TEXT("BPM: 96")))
		, _TrackNameText(FText::FromString(TEXT("Track: MUS_Exploration_96BPM_Am_Base")))
		, _HealthPercent(1.0f)
		, _HealthText(FText::FromString(TEXT("HP 100 / 100")))
		, _ResonancePercent(0.5f)
		, _ResonanceText(FText::FromString(TEXT("RES 50 / 100")))
		, _AwakeningBadgeVisibility(EVisibility::Collapsed)
		, _TelegraphBannerVisibility(EVisibility::Collapsed)
		, _WaveBannerText(FText::GetEmpty())
		, _WaveBannerVisibility(EVisibility::Collapsed)
		, _DefeatOverlayVisibility(EVisibility::Collapsed)
		, _VictoryTitleText(FText::GetEmpty())
		, _VictoryDetailsText(FText::GetEmpty())
		, _VictoryNewHighScoreVisibility(EVisibility::Collapsed)
		, _VictoryBannerVisibility(EVisibility::Collapsed)
		, _HitPopupText(FText::GetEmpty())
		, _HitPopupVisibility(EVisibility::Collapsed)
		, _DoorPromptText(FText::GetEmpty())
		, _DoorPromptVisibility(EVisibility::Collapsed)
	{}
		SLATE_ATTRIBUTE(FText, HeroAndZoneText)
		SLATE_ATTRIBUTE(FText, ProgressStatsText)
		SLATE_ATTRIBUTE(FText, BossNameText)
		SLATE_ATTRIBUTE(TOptional<float>, BossHealthPercent)
		SLATE_ATTRIBUTE(EVisibility, BossBarVisibility)
		SLATE_ATTRIBUTE(FText, StyleRankText)
		SLATE_ATTRIBUTE(FText, BeatIndicatorText)
		SLATE_ATTRIBUTE(FText, TrackNameText)
		SLATE_ATTRIBUTE(TOptional<float>, HealthPercent)
		SLATE_ATTRIBUTE(FText, HealthText)
		SLATE_ATTRIBUTE(TOptional<float>, ResonancePercent)
		SLATE_ATTRIBUTE(FText, ResonanceText)
		SLATE_ATTRIBUTE(EVisibility, AwakeningBadgeVisibility)
		SLATE_ATTRIBUTE(EVisibility, TelegraphBannerVisibility)
		SLATE_ATTRIBUTE(FText, WaveBannerText)
		SLATE_ATTRIBUTE(EVisibility, WaveBannerVisibility)
		SLATE_ATTRIBUTE(EVisibility, DefeatOverlayVisibility)
		SLATE_ATTRIBUTE(FText, VictoryTitleText)
		SLATE_ATTRIBUTE(FText, VictoryDetailsText)
		SLATE_ATTRIBUTE(EVisibility, VictoryNewHighScoreVisibility)
		SLATE_ATTRIBUTE(EVisibility, VictoryBannerVisibility)
		SLATE_ATTRIBUTE(FText, HitPopupText)
		SLATE_ATTRIBUTE(EVisibility, HitPopupVisibility)
		SLATE_ATTRIBUTE(FText, DoorPromptText)
		SLATE_ATTRIBUTE(EVisibility, DoorPromptVisibility)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	TAttribute<FText> HeroAndZoneTextAttr;
	TAttribute<FText> ProgressStatsTextAttr;
	TAttribute<FText> BossNameTextAttr;
	TAttribute<TOptional<float>> BossHealthPercentAttr;
	TAttribute<EVisibility> BossBarVisibilityAttr;
	TAttribute<FText> StyleRankTextAttr;
	TAttribute<FText> BeatIndicatorTextAttr;
	TAttribute<FText> TrackNameTextAttr;
	TAttribute<TOptional<float>> HealthPercentAttr;
	TAttribute<FText> HealthTextAttr;
	TAttribute<TOptional<float>> ResonancePercentAttr;
	TAttribute<FText> ResonanceTextAttr;
	TAttribute<EVisibility> AwakeningBadgeVisibilityAttr;
	TAttribute<EVisibility> TelegraphBannerVisibilityAttr;
	TAttribute<FText> WaveBannerTextAttr;
	TAttribute<EVisibility> WaveBannerVisibilityAttr;
	TAttribute<EVisibility> DefeatOverlayVisibilityAttr;
	TAttribute<FText> VictoryTitleTextAttr;
	TAttribute<FText> VictoryDetailsTextAttr;
	TAttribute<EVisibility> VictoryNewHighScoreVisibilityAttr;
	TAttribute<EVisibility> VictoryBannerVisibilityAttr;
	TAttribute<FText> HitPopupTextAttr;
	TAttribute<EVisibility> HitPopupVisibilityAttr;
	TAttribute<FText> DoorPromptTextAttr;
	TAttribute<EVisibility> DoorPromptVisibilityAttr;
};
